"""Known-answer tests of `link_counts`: the decoder on frames built here, and each check function on one
record that holds and at least one that does not. Run with `pytest` from this directory; no bench is used."""
import struct
import sys
from pathlib import Path
from types import SimpleNamespace as NS

sys.path.insert(0, str(Path(__file__).resolve().parent.parent.parent))
from apid_sequence_common import link_counts as lc  # noqa: E402

NAMES = {0: "FW_PACKET_COMMAND", 1: "FW_PACKET_TELEM", 3: "FW_PACKET_FILE", 0x7FF: "SPP_IDLE_PACKET"}
TM_SIZE = 64
MARK = 0x01000001
KEEP_ALIVE = b"sitting well"


def packet(apid, count, data, uplink=False):
    return struct.pack(">HHH", (0x1000 if uplink else 0) | apid, 0xC000 | count, len(data) - 1) + data


def tm_frame(field, pointer):
    assert len(field) == TM_SIZE - 8
    body = struct.pack(">HBBH", 0x0441, 0, 0, 0x1800 | pointer) + field
    return body + struct.pack(">H", lc.crc16(body))


def tc_frame(packets):
    body = struct.pack(">HH", 0x2044, 0x0400 | (5 + len(packets) + 2 - 1)) + b"\x00" + packets
    return body + struct.pack(">H", lc.crc16(body))


def command(count, opcode, args=b""):
    return packet(0, count, struct.pack(">HI", 0, opcode) + args, uplink=True)


def marker(count, number, width=8):
    text = str(number).encode()
    return command(count, MARK, len(text).to_bytes(width, "big") + text)


def chunk(direction, data=b"", when=100.0):
    return {"t": when, "dir": direction, "hex": data.hex()}


def fill(used):
    return packet(0x7FF, 0, bytes(TM_SIZE - 8 - used - 6))


def test_crc_known_answer():
    assert lc.crc16(b"123456789") == 0x29B1  # the published check value of CRC-16/CCITT-FALSE


def test_downlink_packets_fill_and_spanning():
    first = packet(1, 5, bytes(10)) + packet(3, 16383, bytes(4))
    spanning = packet(3, 0, bytes(70))
    frames = [tm_frame(first + fill(len(first)), 0),
              tm_frame(spanning[:56], 0),
              tm_frame(spanning[56:] + fill(len(spanning) - 56), len(spanning) - 56),
              tm_frame(bytes(56), lc.FHP_IDLE_ONLY)]
    stream = b"".join(frames)
    # delivered in pieces that do not end on frame boundaries
    rows = lc.decode([chunk("connect"), chunk("down", stream[:100]), chunk("down", stream[100:])], TM_SIZE, NAMES)
    assert [(r["name"], r["count"], r["len"]) for r in rows] == [
        ("FW_PACKET_TELEM", 5, 10), ("FW_PACKET_FILE", 16383, 4), ("SPP_IDLE_PACKET", 0, 24),
        ("FW_PACKET_FILE", 0, 70), ("SPP_IDLE_PACKET", 0, 30)]
    assert all(r["dir"] == "down" and r["conn"] == 1 for r in rows)


def test_downlink_wrong_error_control_is_an_error_row():
    frame = bytearray(tm_frame(fill(0), 0))
    frame[20] ^= 1
    rows = lc.decode([chunk("connect"), chunk("down", bytes(frame))], TM_SIZE, NAMES)
    assert len(rows) == 1 and "error" in rows[0]


def test_uplink_frames_between_keep_alive_text():
    stream = KEEP_ALIVE + tc_frame(marker(7, 12)) + KEEP_ALIVE + KEEP_ALIVE + tc_frame(command(8, 0x10008000, b"\x00\xfe"))
    rows = lc.decode([chunk("connect"), chunk("up", stream[:30]), chunk("up", stream[30:]), chunk("up", KEEP_ALIVE)],
                     TM_SIZE, NAMES)
    assert [(r["dir"], r["name"], r["count"]) for r in rows] == [("up", "FW_PACKET_COMMAND", 7), ("up", "FW_PACKET_COMMAND", 8)]
    assert lc.marker_of(rows[0], MARK) == 12 and lc.marker_of(rows[1], MARK) is None
    assert lc.command_of(rows[1]) == (0x10008000, b"\x00\xfe")


def test_decode_is_stable_when_more_is_captured():
    capture = [chunk("connect"), chunk("up", KEEP_ALIVE + tc_frame(marker(0, 1))[:9])]
    more = capture + [chunk("up", tc_frame(marker(0, 1))[9:] + KEEP_ALIVE), chunk("connect"),
                      chunk("up", tc_frame(marker(1, 2)))]
    early, late = lc.decode(capture, TM_SIZE, NAMES), lc.decode(more, TM_SIZE, NAMES)
    assert late[:len(early)] == early and [r["conn"] for r in late] == [1, 2]


def test_marker_width_and_text():
    row = lc.decode([chunk("connect"), chunk("up", tc_frame(marker(0, 4294901760, width=2)))], TM_SIZE, NAMES)[0]
    assert lc.marker_of(row, MARK) == 4294901760
    text = lc.decode([chunk("connect"), chunk("up", tc_frame(command(0, MARK, (7).to_bytes(8, "big") + b"APIDVAL")))],
                     TM_SIZE, NAMES)[0]
    assert lc.marker_of(text, MARK) is None


# ----------------------------------------------------------------------
# Check functions on small records
# ----------------------------------------------------------------------


def up(n, count, opcode=0x500, args=b"", conn=1, when=100.0):
    data = (struct.pack(">HI", 0, opcode) + args).hex()
    return {"n": n, "t": when, "dir": "up", "conn": conn, "apid": 0, "name": "FW_PACKET_COMMAND", "count": count,
            "len": 6, "data": data}


def up_marker(n, count, number, conn=1):
    text = str(number).encode()
    return up(n, count, MARK, len(text).to_bytes(8, "big") + text, conn)


def down(n, name, count, conn=1, when=100.0):
    return {"n": n, "t": when, "dir": "down", "conn": conn, "apid": 1, "name": name, "count": count, "len": 10}


def cmd(idx, name, opcode, raw="[]"):
    return NS(idx=idx, name=name, short=name.split(".", 1)[1], opcode=opcode, raw=raw)


def context(rows, cmds=(), events=(), start=20, end=21, other_tests=None):
    """What a check function receives, holding only what `link_counts` reads."""
    evidence = {"T": {lc.ACTION: rows}}
    evidence.update(other_tests or {})
    all_cmds = [cmd(1, "CdhCore.cmdDisp.CMD_NO_OP_STRING", MARK)] + list(cmds)
    window = NS(start_id=start, end_id=end, cmds=list(cmds), ev=list(events),
                events=lambda short: [e for e in events if e.short == short])
    record = NS(commands=all_cmds, evidence_of=lambda test, action: evidence.get(test, {}).get(action, []))
    plan = NS(raw={"markers": {"command": "CdhCore.cmdDisp.CMD_NO_OP_STRING"}}, test_ids=sorted(evidence))
    return NS(window=window, record=record, plan=plan, evidence=lambda action: evidence["T"].get(action, []))


def test_window_rows_start_at_the_opening_marker():
    rows = [down(0, "FW_PACKET_TELEM", 3), up_marker(1, 0, 20), down(2, "FW_PACKET_TELEM", 9), up_marker(3, 1, 21),
            down(4, "FW_PACKET_TELEM", 50)]
    assert [r["n"] for r in lc.window_rows(context(rows))] == [1, 2]
    assert lc.window_rows(context(rows, start=30)) is None


def test_consecutive_holds_and_fails():
    good = [up_marker(0, 16383, 20), down(1, "FW_PACKET_TELEM", 16383), down(2, "FW_PACKET_LOG", 4),
            down(3, "FW_PACKET_TELEM", 0), up(4, 0), down(5, "SPP_IDLE_PACKET", 0), down(6, "SPP_IDLE_PACKET", 0)]
    assert lc.consecutive("down")(context(good))[0]
    assert lc.consecutive("up", lc.COMMAND)(context(good))[0]
    skipped = good[:3] + [down(3, "FW_PACKET_TELEM", 1)]
    assert not lc.consecutive("down")(context(skipped))[0]
    assert not lc.consecutive("down", "FW_PACKET_TELEM")(context(skipped))[0]
    repeated = [up_marker(0, 5, 20), up(1, 5)]
    assert not lc.consecutive("up", lc.COMMAND)(context(repeated))[0]


def test_consecutive_fails_without_enough_rows_or_with_an_error_row():
    assert not lc.consecutive("down")(context([up_marker(0, 0, 20)]))[0]
    assert not lc.consecutive("down", lc.FILE)(context([up_marker(0, 0, 20), down(1, lc.FILE, 0)]))[0]
    damaged = [up_marker(0, 0, 20), down(1, lc.FILE, 0), down(2, lc.FILE, 1),
               {"n": 3, "t": 100.0, "dir": "down", "conn": 1, "error": "TM frame with a wrong error control field"}]
    assert not lc.consecutive("down", lc.FILE)(context(damaged))[0]
    assert not lc.consecutive("down")(context([down(0, lc.FILE, 0), down(1, lc.FILE, 1)]))[0]  # no opening marker


def test_consecutive_restarts_with_a_new_connection():
    rows = [up_marker(0, 9, 20), down(1, "FW_PACKET_TELEM", 700), down(2, "FW_PACKET_TELEM", 0, conn=2),
            down(3, "FW_PACKET_TELEM", 1, conn=2)]
    assert lc.consecutive("down")(context(rows))[0]


def test_apids_downlinked():
    one = [up_marker(0, 0, 20), down(1, "FW_PACKET_TELEM", 0), down(2, "SPP_IDLE_PACKET", 0)]
    assert not lc.apids_downlinked(2)(context(one))[0]
    assert lc.apids_downlinked(2)(context(one + [down(3, "FW_PACKET_LOG", 0)]))[0]


VAL = 0x10008000
DONE_ID = 0x10008001
VALIDATE = "Ref.apidSequenceTester.VALIDATE"
DONE = "apidSequenceTester.ValidateDone"
REQ = 0x10008002
REQUEST_DONE_ID = 0x10008003
REQUEST = "Ref.apidSequenceTester.REQUEST"
REQUEST_DONE = "apidSequenceTester.RequestDone"


def done(apid="FW_PACKET_FILE"):
    return NS(short=DONE, id=DONE_ID, args={"apid": apid})


def down_event(n, count, event=DONE_ID):
    row = down(n, lc.LOG, count)
    row["data"] = struct.pack(">HI", 0, event).hex()
    return row


def overlap_rows(before, after):
    """Marker, `before` file packets, one VALIDATE and its event packet, `after` file packets."""
    rows = [up_marker(0, 0, 20)] + [down(0, lc.FILE, i) for i in range(before)]
    rows += [up(0, 1, VAL), down(0, lc.FILE, before), down_event(0, 0)]
    rows += [down(0, lc.FILE, before + 1 + i) for i in range(after)]
    return [dict(row, n=n) for n, row in enumerate(rows)]


def overlap(rows, events, apid="FW_PACKET_FILE"):
    judge = lc.commands_during_file_downlink(((VALIDATE, DONE), (REQUEST, REQUEST_DONE)), apid, 5)
    return judge(context(rows, cmds=[cmd(2, VALIDATE, VAL), cmd(3, REQUEST, REQ)], events=events))[0]


def test_commands_during_file_downlink_judges_a_request_too():
    """What the planted fault `steal_file_count` inserts: a REQUEST on the file APID after the VALIDATE."""
    asked = NS(short=REQUEST_DONE, id=REQUEST_DONE_ID, args={"apid": "FW_PACKET_FILE"})
    inside = overlap_rows(5, 12)
    inside[12:12] = [up(0, 2, REQ), down_event(0, 1, REQUEST_DONE_ID)]  # five file packets follow
    assert overlap([dict(row, n=n) for n, row in enumerate(inside)], [done(), asked])
    late = overlap_rows(5, 5) + [up(0, 2, REQ), down_event(0, 1, REQUEST_DONE_ID)]
    assert not overlap([dict(row, n=n) for n, row in enumerate(late)], [done(), asked])
    assert not overlap([dict(row, n=n) for n, row in enumerate(late)], [done()])  # packet without its event


def test_commands_during_file_downlink():
    assert overlap(overlap_rows(5, 5), [done()])
    assert not overlap(overlap_rows(4, 5), [done()])  # the command came before the downlink was under way
    assert not overlap(overlap_rows(5, 4), [done()])  # the downlink ended before the command was done
    assert not overlap(overlap_rows(0, 0), [done()])
    assert not overlap(overlap_rows(5, 5), [])  # no event in the record
    assert not overlap(overlap_rows(5, 5), [done(), done()])  # the lists do not pair
    assert not overlap(overlap_rows(5, 5), [done("FW_PACKET_LOG")])  # no command on the APID asked for
    assert not overlap([dict(r, n=n) for n, r in enumerate(overlap_rows(5, 5)[1:])], [done()])  # no opening marker


def test_commands_during_file_downlink_judges_every_command():
    first = overlap_rows(5, 5)
    late = [up(0, 2, VAL), down_event(0, 1)]  # a second command after the last file packet
    rows = [dict(row, n=n) for n, row in enumerate(first + late)]
    assert not overlap(rows, [done(), done()])
    assert overlap(rows, [done(), done("FW_PACKET_LOG")])  # the late one is on another APID: not judged


def test_event_of_reads_the_event_id_of_a_log_packet():
    assert lc.event_of(down_event(0, 0)) == DONE_ID
    assert lc.event_of(down(0, lc.FILE, 0)) is None
    assert lc.event_of(up(0, 0)) is None


def test_first_counts_after_a_restart():
    rows = [down(0, "FW_PACKET_TELEM", 40), up(1, 7), down(2, "SPP_IDLE_PACKET", 0, conn=2),
            down(3, "FW_PACKET_TELEM", 0, conn=2), down(4, "FW_PACKET_LOG", 0, conn=2), down(5, "FW_PACKET_TELEM", 1, conn=2),
            up(6, 8, conn=2)]
    assert lc.first_down_counts_zero()(context(rows))[0]
    assert lc.first_up_count_not_zero(context(rows))[0]
    carried = rows[:3] + [down(3, "FW_PACKET_TELEM", 41, conn=2)]
    assert not lc.first_down_counts_zero()(context(carried))[0]
    assert not lc.first_up_count_not_zero(context(rows[:6] + [up(6, 0, conn=2)]))[0]
    one_connection = [r for r in rows if r["conn"] == 2]
    assert not lc.first_down_counts_zero()(context(one_connection))[0]
    marked = [up_marker(0, 6, 20)] + [dict(row, n=row["n"] + 1) for row in rows]
    assert lc.first_down_counts_zero(in_window=True)(context(marked))[0]
    after_restart = [dict(row, n=n) for n, row in enumerate(rows[:6] + [up_marker(0, 8, 20, conn=2), down(0, "FW_PACKET_TELEM", 2, conn=2)])]
    assert lc.first_down_counts_zero()(context(after_restart))[0]
    assert not lc.first_down_counts_zero(in_window=True)(context(after_restart))[0]  # the restart is before the window
    assert not lc.first_up_count_not_zero(context(one_connection))[0]


def test_commands_since_restart_joins_by_opcode():
    earlier = {"S": {lc.ACTION: [up(0, 3, 0x111), up(1, 4, 0x222, conn=2)]}}
    rows = [up_marker(2, 5, 20, conn=2), up(3, 6, 0x333, conn=2)]
    cmds = [cmd(4, "CdhCore.cmdDisp.CMD_NO_OP_STRING", MARK), cmd(5, "Ref.apidSequenceTester.REQUEST", 0x333),
            cmd(6, "CdhCore.cmdDisp.CMD_NO_OP_STRING", MARK)]
    h = context(rows, cmds, other_tests=earlier)
    h.record.commands = [cmd(2, "A.b.C", 0x111), cmd(3, "A.b.D", 0x222)] + cmds
    pairs = lc.commands_since_restart(h)
    assert [(u["count"], c.idx) for u, c in pairs] == [(4, 3), (5, 4), (6, 5)]
    h.record.commands[1] = cmd(3, "A.b.D", 0x999)
    assert lc.commands_since_restart(h) is None


def version(short, text):
    return NS(short=short, args={"version": text})


def test_versions_match():
    long = "v4.0.0-123-g0123456789abcdef0123456789abcdef-dirty-and-more"
    events = [version("version.FrameworkVersion", long[:40]), version("version.ProjectVersion", long[:40])]
    h = context([], events=events)
    recorded = {"manifest_versions": [{"describe": [long]}]}
    h.evidence = lambda action: recorded.get(action, [])
    assert lc.versions_match(h)[0]
    recorded["manifest_versions"] = [{"describe": ["v4.0.0-1-gother"]}]
    assert not lc.versions_match(h)[0]
    recorded["manifest_versions"] = [{"describe": []}]
    assert not lc.versions_match(h)[0]
