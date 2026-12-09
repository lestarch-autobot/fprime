"""Space Packet sequence counts of the link between Ref and the ground system, and the checks made on them.

`decode` turns the bytes the bench captured on the TCP link into one row per Space Packet. It follows the
standards and uses no ground system code: TM Transfer Frames of a fixed size on the downlink (CCSDS 132.0-B,
6 byte primary header, 2 byte error control field), TC Transfer Frames on the uplink (CCSDS 232.0-B, 5 byte
primary header, 2 byte error control field) and the 6 byte Space Packet primary header (CCSDS 133.0-B-2,
section 4.1.3). The bench action `link_counts` writes the rows into the record as evidence; the check
functions below read them from there and never from the capture.

A row is `{"n", "t", "dir", "conn", "apid", "name", "count", "len"}`: capture order, host time of the
capture, "up" or "down", the number of the TCP connection (one per start of Ref), the APID as a number and
as its `ComCfg.Apid` name, the 14 bit sequence count and the packet data length. An uplink row also has
"data", the first bytes of the packet data field as hexadecimal text. A row with "error" marks bytes that
could not be decoded.

The module computes modulo 16384 with its own literal, not with the code under test.
"""
import ast
import struct

MODULUS = 16384  # CCSDS 133.0-B-2 section 4.1.3.4.3: the count is 14 bits
TM_HEADER = 6
TM_TRAILER = 2
TC_HEADER = 5
TC_TRAILER = 2
TC_MAX = 1024  # the length field of a TC frame is 10 bits
PACKET_HEADER = 6
FHP_NO_START = 0x7FF  # no packet starts in the frame
FHP_IDLE_ONLY = 0x7FE  # the frame holds idle data only
UPLINK_DATA_BYTES = 48  # bytes of an uplink packet data field kept in its row
COMMAND = "FW_PACKET_COMMAND"
FILE = "FW_PACKET_FILE"
ACTION = "link_counts"
#: Idle packets fill the rest of a TM frame. Svc::ComAggregator writes them itself and asks no component for
#: their count, so their counts are not counts the generator issued and no downlink check reads them.
FILL = "SPP_IDLE_PACKET"


def crc16(data):
    """CRC-16 of the CCSDS frame error control field: polynomial 0x1021, initial value 0xFFFF."""
    crc = 0xFFFF
    for byte in data:
        crc ^= byte << 8
        for _ in range(8):
            crc = ((crc << 1) ^ 0x1021) & 0xFFFF if crc & 0x8000 else (crc << 1) & 0xFFFF
    return crc


def packet_header(data):
    """(apid, count, packet data length) of a Space Packet primary header."""
    word0, word1, length = struct.unpack_from(">HHH", data)
    return word0 & 0x7FF, word1 & 0x3FFF, length + 1


def split_packets(data):
    """Whole Space Packets at the start of `data`, and the bytes left over."""
    packets = []
    while len(data) >= PACKET_HEADER:
        size = PACKET_HEADER + packet_header(data)[2]
        if len(data) < size:
            break
        packets.append(data[:size])
        data = data[size:]
    return packets, data


class Decoder:
    """Decodes the two byte streams of one capture into rows."""

    def __init__(self, tm_frame_size, apid_names):
        self.tm_frame_size = tm_frame_size
        self.apid_names = apid_names
        self.rows = []
        self.conn = 0
        self.stream = {"up": b"", "down": b""}
        self.partial = b""  # start of a downlink packet that continues in the next frame

    def connect(self):
        """A new TCP connection: Ref was started; nothing of the old streams continues."""
        self.conn += 1
        self.stream = {"up": b"", "down": b""}
        self.partial = b""

    def feed(self, direction, when, data):
        """Bytes captured at host time `when` in one direction."""
        self.stream[direction] += data
        if direction == "down":
            self._down(when)
        else:
            self._up(when)

    def _row(self, direction, when, packet):
        apid, count, length = packet_header(packet)
        row = {"n": len(self.rows), "t": when, "dir": direction, "conn": self.conn, "apid": apid,
               "name": self.apid_names.get(apid, str(apid)), "count": count, "len": length}
        if direction == "up":
            row["data"] = packet[PACKET_HEADER:PACKET_HEADER + UPLINK_DATA_BYTES].hex()
        self.rows.append(row)

    def _error(self, direction, when, text):
        self.rows.append({"n": len(self.rows), "t": when, "dir": direction, "conn": self.conn, "error": text})

    def _down(self, when):
        size = self.tm_frame_size
        while len(self.stream["down"]) >= size:
            frame, self.stream["down"] = self.stream["down"][:size], self.stream["down"][size:]
            if crc16(frame[:-TM_TRAILER]) != struct.unpack_from(">H", frame, size - TM_TRAILER)[0]:
                self._error("down", when, "TM frame with a wrong error control field")
                self.partial = b""
                continue
            pointer = struct.unpack_from(">H", frame, 4)[0] & 0x7FF
            field = frame[TM_HEADER:size - TM_TRAILER]
            if pointer == FHP_IDLE_ONLY:
                self.partial = b""
                continue
            if pointer == FHP_NO_START:
                self.partial = self.partial + field if self.partial else b""
                continue
            if pointer > len(field):
                self._error("down", when, "TM frame with a first header pointer past its data field")
                self.partial = b""
                continue
            if self.partial:
                packets, rest = split_packets(self.partial + field[:pointer])
                if rest or len(packets) != 1:
                    self._error("down", when, "packet continued across TM frames does not end at the first header")
                for packet in packets:
                    self._row("down", when, packet)
            packets, self.partial = split_packets(field[pointer:])
            for packet in packets:
                self._row("down", when, packet)

    def _up(self, when):
        """Find TC frames in the uplink stream.

        The stream is not frames only: the ground system's IP adapter also writes a keep-alive text between
        them, which the flight software's frame detector discards. A frame is accepted at an offset when its
        length field fits the bytes present and its error control field is right; any other byte is skipped.
        A frame damaged on the link is therefore not a row, and shows as a gap in the counts."""
        data = self.stream["up"]
        offset, undecided = 0, None
        while len(data) - offset >= TC_HEADER:
            size = (struct.unpack_from(">H", data, offset + 2)[0] & 0x3FF) + 1
            if size >= TC_HEADER + TC_TRAILER and len(data) - offset < size:
                # May be a frame whose end has not arrived: keep the bytes from here for the next call
                undecided = offset if undecided is None else undecided
            elif size >= TC_HEADER + TC_TRAILER and \
                    crc16(data[offset:offset + size - TC_TRAILER]) == struct.unpack_from(">H", data, offset + size - TC_TRAILER)[0]:
                packets, rest = split_packets(data[offset + TC_HEADER:offset + size - TC_TRAILER])
                if rest:
                    self._error("up", when, "TC frame data field does not end with a whole packet")
                for packet in packets:
                    self._row("up", when, packet)
                data, offset, undecided = data[offset + size:], 0, None
                continue
            offset += 1
        keep = offset if undecided is None else undecided
        self.stream["up"] = data[max(keep, len(data) - TC_MAX):]


def decode(capture, tm_frame_size, apid_names):
    """Rows of a capture: an iterable of `{"t", "dir", "hex"}` with `dir` "up", "down" or "connect"."""
    decoder = Decoder(tm_frame_size, apid_names)
    for chunk in capture:
        if chunk["dir"] == "connect":
            decoder.connect()
        elif chunk["dir"] in ("up", "down"):
            decoder.feed(chunk["dir"], chunk["t"], bytes.fromhex(chunk["hex"]))
    return decoder.rows


# ----------------------------------------------------------------------
# Reading the rows from the record
# ----------------------------------------------------------------------


def command_of(row):
    """(opcode, argument bytes) of an uplink command packet, or None for any other row.

    The packet data field is the 2 byte packet descriptor, the 4 byte opcode and the arguments."""
    if row.get("dir") != "up" or row.get("name") != COMMAND or len(row.get("data", "")) < 12:
        return None
    data = bytes.fromhex(row["data"])
    return struct.unpack_from(">I", data, 2)[0], data[6:]


def command_args(cmd):
    """Arguments of a recorded command row, as the list the test sent."""
    return ast.literal_eval(cmd.raw.strip())


def marker_opcode(h):
    """Opcode of the marker command, from the command rows of the record."""
    short = h.plan.raw["markers"]["command"].split(".", 1)[1]
    for row in h.record.commands:
        if row.short == short:
            return row.opcode
    return None


def marker_of(row, opcode):
    """The marker id an uplink row carries, or None.

    The marker command has one text argument: a length field, whose width is a configuration of the
    deployment, then the text. The id is the digits that end the argument, when the bytes before them are
    their number as a big-endian integer."""
    command = command_of(row)
    if command is None or command[0] != opcode:
        return None
    digits = len(command[1]) - len(command[1].rstrip(b"0123456789"))
    prefix = command[1][:len(command[1]) - digits]
    if digits == 0 or not prefix or int.from_bytes(prefix, "big") != digits:
        return None
    return int(command[1][len(prefix):].decode("ascii"))


def test_rows(h):
    """Every link row the bench recorded in this test, in capture order."""
    return [row for row in h.evidence(ACTION) if row]


LINK_SAMPLE = "comQueue.comQueueDepth"  # the channel of the plans' telemetry packet `link`: written every second


def bracket(bench, n):
    """The plans' "bracket (n link samples)": wait for `n` more samples of a channel Ref writes every second
    whatever the unit under test does."""
    bench.wait_samples(LINK_SAMPLE, n)


def link_rows(bench):
    """Put the link rows of the test so far into the record, for the checks over the link capture."""
    bench.action(ACTION)


def window_rows(h):
    """Link rows of the window: from its opening marker on the uplink up to its closing marker, or up to the
    last row recorded in the test when the closing marker was sent after the rows were recorded. None when the
    opening marker is not among the rows."""
    rows, opcode = test_rows(h), marker_opcode(h)
    start = [i for i, row in enumerate(rows) if marker_of(row, opcode) == h.window.start_id]
    if opcode is None or not start:
        return None
    rows = rows[start[-1]:]
    end = [i for i, row in enumerate(rows) if i > 0 and marker_of(row, opcode) == h.window.end_id]
    return rows[:end[0]] if end else rows


def is_fill(row):
    """True for a downlinked idle packet (see `FILL`)."""
    return row.get("dir") == "down" and row.get("name") == FILL


def breaks_of(rows):
    """Per (connection, direction, APID name), the counts that are not the count before them plus one."""
    last, found = {}, {}
    for row in rows:
        if "error" in row:
            continue
        key = (row["conn"], row["dir"], row["name"])
        found.setdefault(key, [])
        if key in last and row["count"] != (last[key] + 1) % MODULUS:
            found[key].append((last[key], row["count"]))
        last[key] = row["count"]
    return found


def consecutive(direction, apid=None, least=2):
    """Check function: the counts of `apid` (of every APID when None) in one direction are consecutive modulo
    16384 over the window. It fails on a window without rows, with a row that could not be decoded, or with
    fewer than `least` packets on the APID (on the APID with the most packets, when none is named)."""
    def judge(h):
        rows = window_rows(h)
        if rows is None:
            return (False, "the window's opening marker is not in the link rows of the test")
        errors = [row["error"] for row in rows if "error" in row]
        rows = [row for row in rows if "error" not in row and row["dir"] == direction
                and (apid is None or row["name"] == apid) and not is_fill(row)]
        per_apid = {}
        for row in rows:
            per_apid[row["name"]] = per_apid.get(row["name"], 0) + 1
        broken = {f"{key[2]} (connection {key[0]})": pairs for key, pairs in breaks_of(rows).items() if pairs}
        enough = max(per_apid.values(), default=0) >= least
        return (not errors and not broken and enough,
                f"{direction} packets per APID {per_apid}; breaks {broken}; rows not decoded {errors}")
    return judge


def apids_downlinked(least=2):
    """Check function: at least `least` APIDs are downlinked in the window."""
    def judge(h):
        rows = window_rows(h)
        if rows is None:
            return (False, "the window's opening marker is not in the link rows of the test")
        names = sorted({row["name"] for row in rows if "error" not in row and row["dir"] == "down" and not is_fill(row)})
        return (len(names) >= least, f"downlinked APIDs {names}")
    return judge


def _file_rows_and_done_times(h, done_event, apid=None):
    rows = window_rows(h) or []
    files = [row for row in rows if "error" not in row and row["dir"] == "down" and row["name"] == FILE]
    return files, [e.fsw for e in h.window.events(done_event) if apid is None or e.args.get("apid") == apid]


def file_packets_between(done_event, least=20, apid=None):
    """Check function: at least `least` file packets were captured between the first and the last `done_event`
    (of those naming `apid`, when one is given).

    The event time is the time Ref logged it and the row time is the time the bench captured the packet; both
    are the clock of the one host this bench is."""
    def judge(h):
        files, times = _file_rows_and_done_times(h, done_event, apid)
        if len(times) < 2:
            return (False, f"{len(times)} {done_event} events in the window")
        inside = [row for row in files if times[0] <= row["t"] <= times[-1]]
        return (len(inside) >= least, f"{len(inside)} of {len(files)} file packets between {times[0]:.3f} and {times[-1]:.3f}")
    return judge


def file_packets_after(done_event, least=5):
    """Check function: at least `least` file packets were captured after the last `done_event`."""
    def judge(h):
        files, times = _file_rows_and_done_times(h, done_event)
        if not times:
            return (False, f"no {done_event} event in the window")
        after = [row for row in files if row["t"] > times[-1]]
        return (len(after) >= least, f"{len(after)} of {len(files)} file packets after {times[-1]:.3f}")
    return judge


def restart_rows(h):
    """Link rows of the newest connection among the rows of this test, when the test saw an older one too.

    A connection starts when Ref starts, so these are the rows since the restart inside the test. None when
    the rows of the test show one connection only."""
    rows = [row for row in test_rows(h) if "error" not in row]
    conns = sorted({row["conn"] for row in rows})
    if len(conns) < 2:
        return None
    return [row for row in rows if row["conn"] == conns[-1]]


def first_down_counts_zero(h):
    """Check function: the first packet of every APID downlinked after the restart carries count 0."""
    rows = restart_rows(h)
    if rows is None:
        return (False, "the link rows of the test show no second connection")
    first = {}
    for row in rows:
        if row["dir"] == "down" and not is_fill(row):
            first.setdefault(row["name"], row["count"])
    return (bool(first) and all(count == 0 for count in first.values()), f"first counts after the restart {first}")


def first_up_count_not_zero(h):
    """Check function: the first command packet uplinked after the restart does not carry count 0."""
    rows = restart_rows(h)
    if rows is None:
        return (False, "the link rows of the test show no second connection")
    counts = [row["count"] for row in rows if row["dir"] == "up" and row["name"] == COMMAND]
    return (bool(counts) and counts[0] != 0, f"first uplink command count after the restart {counts[:1]}")


def link_rows_of_run(h):
    """Every link row of the run so far, in capture order: the rows of all tests of the plan, each once."""
    rows = {}
    for test_id in h.plan.test_ids:
        for row in h.record.evidence_of(test_id, ACTION):
            if row:
                rows[row["n"]] = row
    return [rows[n] for n in sorted(rows)]


def commands_since_restart(h):
    """(uplink row, command row) of every command packet since the newest start of Ref up to the last link row
    of this test, joined in order; None when the two lists do not agree.

    The uplink rows are the command packets of the newest connection. The command rows are those of the record
    that end with the last command sent before the closing marker of the window; a pair must name one opcode."""
    rows = [row for row in link_rows_of_run(h) if "error" not in row]
    if not rows:
        return None
    newest = max(row["conn"] for row in rows)
    uplinked = [row for row in rows if row["conn"] == newest and command_of(row) is not None]
    sent = list(h.window.cmds)
    if not sent:
        return None
    before_closing = [row for row in h.record.commands if row.idx < sent[-1].idx]
    if len(before_closing) < len(uplinked):
        return None
    pairs = list(zip(uplinked, before_closing[len(before_closing) - len(uplinked):]))
    if any(command_of(up)[0] != cmd.opcode for up, cmd in pairs):
        return None
    return pairs


# ----------------------------------------------------------------------
# Image identity
# ----------------------------------------------------------------------


def versions_match(h):
    """Check function: the framework and project version events carry the describe strings of the manifest.

    The bench action `manifest_versions` recorded the describe strings of the manifest of the run. Every
    recorded string must be the text of a version event of the window, cut to 40 characters as the version
    component cuts it; no version event may carry any other text."""
    rows = [row for row in h.evidence("manifest_versions") if row]
    wanted = sorted({text[:40] for text in rows[0].get("describe", [])}) if len(rows) == 1 else []
    named = sorted({str(e.args.get("version"))[:40] for e in h.window.ev
                    if e.short in ("version.FrameworkVersion", "version.ProjectVersion")})
    return (bool(wanted) and named == wanted, f"manifest describe strings {wanted}; version events name {named}")
