#!/usr/bin/env python3
"""Bench actions of the SeqScheduler system tests on a native Linux Ref.

Every action is one command line of bench.json, run from the campaign root. The bench has no
hardware: "flash" installs the Ref binary into the work directory, "dump" reads it back,
"gds" starts the ground system and then Ref, "reset" stops and starts the Ref process.
Ref runs with the work directory as its working directory, so table, sequence, parameter and
data product files are all found there.
"""
import argparse
import hashlib
import json
import os
import re
import shutil
import signal
import socket
import struct
import subprocess
import sys
import time
import zlib
from pathlib import Path

HERE = Path(__file__).resolve().parent
TABLE_SCRIPT = HERE.parents[1] / "scripts" / "seq_schedule_table.py"
FILES = HERE.parent / "int" / "files"
WORK = Path("bench-work")
PID_FILE = WORK / "ref.pid"
START_FILE = WORK / "ref.start"
RAW_TIME = re.compile(r",\((\d+)\((\d+)\)-(\d+):(\d+)\),([^,]+),\d+,(.*)$")
YEAR_2100 = 4102444800  # 2100-01-01T00:00:00Z


def start_ref(port):
    out = open(WORK / "ref.out", "a")
    proc = subprocess.Popen(
        ["./Ref", "-a", "127.0.0.1", "-p", str(port)],
        cwd=WORK,
        stdout=out,
        stderr=subprocess.STDOUT,
        start_new_session=True,
    )
    PID_FILE.write_text(f"{proc.pid}\n")
    START_FILE.write_text(f"{time.time():.3f}\n")
    print(f"bench: Ref started pid={proc.pid}", flush=True)
    return proc


def stop_ref():
    if not PID_FILE.is_file():
        return
    pid = int(PID_FILE.read_text())
    PID_FILE.unlink()
    try:
        os.kill(pid, signal.SIGTERM)
    except ProcessLookupError:
        return
    for _ in range(100):
        try:
            os.kill(pid, 0)
        except ProcessLookupError:
            return
        time.sleep(0.1)
    os.kill(pid, signal.SIGKILL)


def flash(args):
    stop_ref()
    shutil.rmtree(WORK, ignore_errors=True)
    WORK.mkdir(parents=True)
    shutil.copyfile(args.image, WORK / "Ref")
    os.chmod(WORK / "Ref", 0o755)
    for name in os.listdir(FILES):
        shutil.copyfile(FILES / name, WORK / name)
    # The two table files Ref loads at start are written by `gds`, which is given the dictionary
    # No debugger on a native bench: the host name stands where the tool expects a probe serial
    print(f"Serial# = {socket.gethostname()}")


def dump(args):
    shutil.copyfile(WORK / "Ref", args.readback)


def gds(args):
    """Ground system first, then Ref; stays in the foreground until terminated."""
    cmd = [
        "fprime-gds",
        "-n",
        "--gui",
        "none",
        "--dictionary",
        args.dictionary,
        "--logs",
        args.logs,
        "--ip-port",
        str(args.port),
    ]
    ground = subprocess.Popen(cmd)

    def stop(*_):
        stop_ref()
        ground.terminate()
        sys.exit(0)

    signal.signal(signal.SIGTERM, stop)
    signal.signal(signal.SIGINT, stop)
    time.sleep(args.delay)
    # The table files of a flashed bench: the layout comes from the dictionary, which `flash` is not given
    for table in ("T-BASE", "T-BASE-B"):
        if not (WORK / tables()[table][0]).is_file():
            write_table(argparse.Namespace(table=table, dictionary=args.dictionary))
    start_ref(args.port)
    ground.wait()
    stop_ref()


def recorder(args):
    """The event and telemetry recorder, with the ground receive time of each event.

    Connects a ground data system pipeline to the running ground system. The pipeline logs every event and every
    telemetry sample as it arrives, one line each, to event.log and channel.log under `logs`/fprime-cli-<time>.
    Each line of that event.log is copied to `logs`/event-recv.log behind the host time at which it appeared
    there (polled every 20 ms). A last line without its line end is written when the recorder stops.

    `fprime-cli events` is not used: it searches its whole event history for each event it prints, takes a full
    processor late in a run, and then writes event.log minutes after the events arrive."""
    from fprime_gds.executables.cli import ParserBase, StandardPipelineParser

    parsed = ParserBase.parse_args(
        [StandardPipelineParser],
        "recorder",
        [
            "--dictionary",
            args.dictionary,
            "--logs",
            args.logs,
            "--log-prefix",
            "fprime-cli",
        ],
        client=True,
    )
    pipeline = StandardPipelineParser.pipeline_factory(parsed[0])
    stopping = []
    signal.signal(signal.SIGTERM, lambda *_: stopping.append(True))
    signal.signal(signal.SIGINT, lambda *_: stopping.append(True))
    try:
        log, held = (
            open(
                Path(parsed[0].logs) / "event.log", encoding="utf-8", errors="replace"
            ),
            "",
        )
        with open(Path(args.logs) / "event-recv.log", "w", buffering=1) as out:
            while True:
                ending = bool(stopping)
                held += log.read()
                now = time.time()
                *whole, held = held.split("\n")
                for line in whole:
                    if line.strip():
                        out.write(f"{now:.6f} {line}\n")
                if ending:
                    if held.strip():
                        out.write(f"{time.time():.6f} {held}\n")
                    break
                time.sleep(0.02)
    finally:
        pipeline.disconnect()


def reset(args):
    stop_ref()
    time.sleep(1.0)
    start_ref(args.port)


def evidence(data):
    """One evidence row of the run record (the test tool keeps stdout lines of this form)."""
    print("EVIDENCE " + json.dumps(data, sort_keys=True))


def last_row(logs, log_name, channel=None):
    """Raw time and age of the newest recorder row (of one channel, if named)."""
    files = sorted(Path(logs).glob(f"fprime-cli-*/{log_name}"))
    if not files:
        return None
    found = None
    for line in files[-1].read_text(errors="replace").splitlines():
        m = RAW_TIME.search(line)
        if m and (channel is None or m.group(5).endswith("." + channel)):
            found = (m, line)
    if found is None:
        return None
    m, line = found
    return {
        "base": int(m.group(1)),
        "sec": int(m.group(3)),
        "usec": int(m.group(4)),
        "age_s": round(time.time() - files[-1].stat().st_mtime, 3),
        "value": m.group(6),
    }


def fsw_now(args):
    """FSW time of the newest recorded event: the source of every 'FSW time + N s' of the plan."""
    evidence(last_row(args.logs, "event.log"))


def next_due(args):
    """Newest NextTimeDue sample of a scheduler and the FSW time it was written at."""
    evidence(last_row(args.logs, "channel.log", args.instance + ".NextTimeDue"))


def ref_start(args):
    """Ground time at which the bench started the running Ref process."""
    evidence({"start": float(START_FILE.read_text()), "pid": int(PID_FILE.read_text())})


def stored_params(args):
    """Parameters stored in the parameter file of the work directory, the one Ref was started from, by name.

    Decoded by the ground system's own reader of that file, which refuses a wrong checksum or an unknown id."""
    from fprime_gds.common.loaders.prm_json_loader import PrmJsonLoader
    from fprime_gds.common.models.dictionaries import Dictionaries
    from fprime_gds.common.tools.params import decode_dat_to_params

    Dictionaries.load_dictionaries_into_config(args.dictionary)
    by_id = PrmJsonLoader(args.dictionary).construct_dicts(args.dictionary)[0]
    try:
        stored = decode_dat_to_params((WORK / "PrmDb.dat").read_bytes(), by_id)
    except (OSError, RuntimeError) as error:
        evidence({"stored": None, "error": str(error)})
        return
    evidence(
        {"stored": {template.get_full_name(): value for template, value in stored}}
    )


def manifest_versions(args):
    """Describe strings of the repositories the run's manifest pins (`fth run` names the manifest in FTH_MANIFEST)."""
    path = os.environ.get("FTH_MANIFEST")
    if not path:
        evidence({"describe": []})
        return
    with open(path, encoding="utf-8") as manifest:
        pinned = json.load(manifest)
    # a harness the manifest declares a test tool only (harness_in_image false) is not compiled into Ref
    repos = [
        r
        for r in pinned.get("repos", [])
        if pinned.get("harness_in_image", True) or r.get("name") != "harness"
    ]
    evidence(
        {"describe": sorted({str(r["describe"]) for r in repos if r.get("describe")})}
    )


def base_rows(file_name="short.bin"):
    return [
        {
            "timeBase": "TB_WORKSTATION_TIME",
            "seconds": YEAR_2100,
            "mode": "ABSOLUTE",
            "fileName": file_name,
            "busyPolicy": "WAIT_FOR_RUNNING",
            "enabled": "DISABLED",
        }
        for _ in range(16)
    ]


def tables():
    t_base = base_rows()
    t_base_b = base_rows()
    t_base_b[0]["fileName"] = "short2.bin"
    t_fields = base_rows()
    t_fields[14] = {
        "timeBase": "TB_SC_TIME",
        "seconds": YEAR_2100,
        "mode": "ABSOLUTE",
        "fileName": "short2.bin",
        "busyPolicy": "CANCEL_RUNNING",
        "enabled": "ENABLED",
    }
    t_fields[15] = {
        "timeBase": "TB_NONE",
        "seconds": 1000000,
        "mode": "START_RELATIVE",
        "fileName": "short.bin",
        "busyPolicy": "SKIP_WHEN_RUNNING",
        "enabled": "DISABLED",
    }
    t_other = base_rows()
    t_other[5]["fileName"] = "short2.bin"
    t_noseq = base_rows()
    for row in range(6):
        t_noseq[row]["fileName"] = f"nosuch{row}.bin"
    t_noseq[1]["enabled"] = "ENABLED"
    t_noseq[6] = {}
    t_notional = base_rows()
    t_notional[0].update(
        {"fileName": "notional.bin", "enabled": "ENABLED"}
    )  # its time is set when written
    return {
        "T-BASE": ("seq_sched.tbl", t_base),
        "T-BASE-B": ("seq_sched_b.tbl", t_base_b),
        "T-FIELDS": ("seq_sched.tbl", t_fields),
        "T-TRUNC": ("t_trunc.tbl", base_rows()),
        "T-BADCRC": ("t_badcrc.tbl", base_rows()),
        "T-ZERO": ("t_zero.tbl", base_rows()),
        "T-OTHER": ("t_other.tbl", t_other),
        "T-OVER": ("t_over.tbl", base_rows("short2.bin") + base_rows("short2.bin")[:1]),
        "T-BADSUM": ("t_badsum.tbl", base_rows()),
        "T-NOSEQ": ("t_noseq.tbl", t_noseq),
        "T-NOTIONAL": ("seq_sched.tbl", t_notional),
    }


# Table files written as T-BASE and then changed: its last byte removed, one byte of row 0 or of row 3 inverted,
# or every byte removed
DAMAGED = {
    "T-TRUNC": "truncate",
    "T-BADCRC": "invert",
    "T-BADSUM": "invert3",
    "T-ZERO": "empty",
}
# Table files written as T-BASE, one thing changed, and the checksum then computed over the changed bytes
RESEALED = {
    "T-LONGNAME": "t_longname.tbl",
    "T-BADMODE": "t_badmode.tbl",
    "T-BADENABLED": "t_badenabled.tbl",
    "T-EXTRA": "t_extra.tbl",
    "T-V1": "t_v1.tbl",
}
DIGEST_SIZE = 4
V1_NAME_SIZE = 241  # file version 1: FileNameStringSize + 1 bytes of name, NUL padded
V1_ROW_HEAD = struct.Struct(
    ">HBIIBBB"
)  # time base, context, seconds, microseconds, mode, busy policy, enabled
V1_TIME_BASES = {
    "TB_NONE": 0,
    "TB_PROC_TIME": 1,
    "TB_WORKSTATION_TIME": 2,
    "TB_SC_TIME": 3,
}
V1_MODES = ("ABSOLUTE", "START_RELATIVE", "TIME_BASE_RELATIVE")
V1_POLICIES = ("WAIT_FOR_RUNNING", "CANCEL_RUNNING", "SKIP_WHEN_RUNNING")
# Files a test needs absent: the bench removes them before the opening marker
ABSENT = ("missing.tbl", "notional.bin", "seq_sched.after_clear") + tuple(
    f"nosuch{row}.bin" for row in range(6)
)


def table_script():
    """The table script as a module: the bench writes and reads table files with its functions."""
    sys.path.insert(0, str(TABLE_SCRIPT.parent))
    import seq_schedule_table  # pylint: disable=import-outside-toplevel

    return seq_schedule_table


def seal(body):
    """The bytes with the checksum of a table file after them (CRC-32, computed here, not by the table script)."""
    return bytes(body) + struct.pack(">I", zlib.crc32(bytes(body)) & 0xFFFFFFFF)


def sealed(data):
    """Whether the last four bytes are the checksum of the bytes before them."""
    return len(data) >= DIGEST_SIZE and seal(data[:-DIGEST_SIZE]) == bytes(data)


def version_1_file(rows):
    """The rows in the format of table file version 1: fixed 255-byte rows, version byte 1."""
    body = bytearray(struct.pack(">BH", 1, len(rows)))
    for row in rows:
        body += V1_ROW_HEAD.pack(
            V1_TIME_BASES[row.get("timeBase", "TB_NONE")],
            0,
            row["seconds"],
            row.get("useconds", 0),
            V1_MODES.index(row["mode"]),
            V1_POLICIES.index(row["busyPolicy"]),
            1 if row["enabled"] == "ENABLED" else 0,
        )
        body += row["fileName"].encode("ascii").ljust(V1_NAME_SIZE, b"\0")
    return seal(body)


def resealed_bytes(table, dictionary):
    """T-BASE with one thing changed and a checksum that matches the changed bytes (plan L5-7, L5-8)."""
    script = table_script()
    model = script.Model(dictionary)
    rows = base_rows()
    if table == "T-V1":
        return version_1_file(rows)
    header = model.header({"version": model.version, "rowCount": len(rows)}).serialize()
    packed = [script.pack_row(model, row, index) for index, row in enumerate(rows)]
    # A serialized row: time, mode (1 byte), length of the name, name, busy policy (1 byte), enabled (1 byte)
    name = rows[3]["fileName"].encode("ascii")
    name_at = len(packed[3]) - 2 - len(name)
    length_size = name_at - model.row.MEMBER_LIST[0][1]().getMaxSize() - 1
    assert packed[3][name_at - length_size : name_at] == len(name).to_bytes(
        length_size, "big"
    ), "row layout"
    row = bytearray(packed[3])
    extra = b""
    if table == "T-LONGNAME":
        row[name_at - length_size : name_at + len(name)] = (241).to_bytes(
            length_size, "big"
        ) + b"n" * 241
    elif table == "T-BADMODE":
        row[name_at - length_size - 1] = 3
    elif table == "T-BADENABLED":
        row[-1] = 0xFF
    elif table == "T-EXTRA":
        extra = b"\0"
    else:
        raise ValueError(table)
    packed[3] = bytes(row)
    return seal(header + b"".join(packed) + extra)


def table_bytes(table, dictionary, rows=None):
    """The bytes of a table file of the plan, as the table script writes it and the plan then changes it."""
    if table in RESEALED:
        return RESEALED[table], resealed_bytes(table, dictionary)
    script = table_script()
    name, authored = tables()[table]
    authored = authored if rows is None else rows
    (WORK / (table + ".json")).write_text(json.dumps(authored, indent=1) + "\n")
    model = script.Model(dictionary)
    data = bytearray(script.pack_table(model, authored))
    damage = DAMAGED.get(table)
    if damage == "truncate":
        del data[-1]
    elif damage == "invert":
        data[model.header().getMaxSize()] ^= 0xFF  # first byte of row 0
    elif damage == "invert3":
        before = sum(
            len(script.pack_row(model, row, i)) for i, row in enumerate(authored[:3])
        )
        at = model.header().getMaxSize() + before
        data[at] ^= 0xFF  # first byte of row 3
    elif damage == "empty":
        del data[:]
    return name, bytes(data)


def write_table(args):
    name, data = table_bytes(args.table, args.dictionary)
    (WORK / name).write_bytes(data)
    print(f"bench: wrote {args.table} to {name}")


def write_notional(args):
    """Table T-NOTIONAL: row 0 names notional.bin, is enabled, and is due `delay` s after the newest FSW time."""
    now = last_row(args.logs, "event.log")
    name, rows = tables()["T-NOTIONAL"]
    due = (now["sec"] if now else 0) + args.delay
    rows[0]["seconds"] = due
    (WORK / name).write_bytes(table_bytes("T-NOTIONAL", args.dictionary, rows)[1])
    evidence({"now": now, "due": due, "name": name})


def compare_tables(args):
    """Whether each named file of the bench file system holds, byte for byte, the plan's table of that name."""
    for pair in args.pairs:
        table, _, name = pair.partition("=")
        default, want = table_bytes(table, args.dictionary)
        path = WORK / (name or default)
        got = path.read_bytes() if path.is_file() else None
        evidence(
            {
                "table": table,
                "name": path.name,
                "same": got == want,
                "size": None if got is None else len(got),
            }
        )


def remove_files(args):
    """Remove the files a test needs absent (a directory of such a name too)."""
    for name in ABSENT:
        path = WORK / name
        if path.is_dir():
            shutil.rmtree(path)
        elif path.exists():
            path.unlink()
    evidence({"present": [name for name in ABSENT if (WORK / name).exists()]})


def copy_file(args):
    shutil.copyfile(WORK / args.source, WORK / args.target)
    print(f"bench: copied {args.source} to {args.target}")


def read_table(args):
    """Rows of a table file of the bench file system as the table script reads it (checksum verified).

    `repacked` tells whether the rows read, written again by the table script, give the bytes of the file.
    """
    script = table_script()
    path = WORK / args.name
    rows, error, repacked = None, "", None
    try:
        model = script.Model(args.dictionary)
        data = path.read_bytes()
        rows = script.unpack_table(model, data)
        repacked = script.pack_table(model, rows) == data
    except (script.TableError, OSError) as failure:
        error = str(failure)
    evidence(
        {
            "name": args.name,
            "valid": rows is not None,
            "rows": rows,
            "error": error,
            "repacked": repacked,
            "size": path.stat().st_size if path.is_file() else None,
        }
    )


def check_sealed(args):
    """Whether each file written with a changed row has a checksum that matches its bytes."""
    for table, name in sorted(RESEALED.items()):
        path = WORK / name
        data = path.read_bytes() if path.is_file() else b""
        evidence(
            {
                "table": table,
                "name": name,
                "checksum_ok": sealed(data),
                "size": len(data),
                "same": data == resealed_bytes(table, args.dictionary),
            }
        )


def read_dp(args):
    """The newest data product file written by Ref, decoded with the dictionary by fprime-dp."""
    files = sorted((WORK / "DpCat").glob("*.fdp"), key=lambda f: f.stat().st_mtime)
    if not files:
        evidence(None)
        return
    out = WORK / "dp-decoded.json"
    done = subprocess.run(
        [
            "fprime-dp",
            "decode",
            "-b",
            str(files[-1]),
            "-d",
            args.dictionary,
            "-o",
            str(out),
        ],
        capture_output=True,
        text=True,
        check=False,
    )
    decoded = (
        json.loads(out.read_text()) if done.returncode == 0 and out.is_file() else None
    )
    rows = None
    if decoded is not None:
        rows = [product_row(record) for record in decoded["Records"]]
    container = plain(decoded["Header"]["Id"]) if decoded else None
    evidence(
        {
            "file": files[-1].name,
            "files": len(files),
            "container": container,
            "rows": rows,
            "error": done.stderr.strip()[-300:],
        }
    )


def product_row(record):
    """One decoded record of the data product, as one flat row."""
    data = record["Data"]
    held = {
        key: value
        for key, value in data["row"].items()
        if key not in ("format", "description")
    }
    row = {key: plain(value) for key, value in held.items() if key != "time"}
    for key in ("timeBase", "seconds", "useconds"):
        row[key] = plain(held["time"][key])
    row["state"] = plain(data["state"])
    row["record"] = record["Record"]["record_name"]
    return row


def plain(field):
    """Value of a decoded data-product field."""
    return field["value"] if isinstance(field, dict) else field


def count_dp(args):
    """Number of data product files Ref has written so far."""
    evidence({"files": len(list((WORK / "DpCat").glob("*.fdp")))})


def hash_file(args):
    """Size and digest of a file of the bench file system."""
    data = (WORK / args.name).read_bytes() if (WORK / args.name).is_file() else b""
    evidence(
        {
            "name": args.name,
            "size": len(data),
            "sha256": hashlib.sha256(data).hexdigest(),
            "exists": (WORK / args.name).exists(),
        }
    )


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    sub = parser.add_subparsers(dest="action", required=True)
    p = sub.add_parser("flash")
    p.add_argument("image")
    p.set_defaults(fn=flash)
    p = sub.add_parser("dump")
    p.add_argument("readback")
    p.set_defaults(fn=dump)
    p = sub.add_parser("gds")
    p.add_argument("dictionary")
    p.add_argument("logs")
    p.add_argument("--port", type=int, default=50000)
    p.add_argument("--delay", type=float, default=6.0)
    p.set_defaults(fn=gds)
    p = sub.add_parser("recorder")
    p.add_argument("dictionary")
    p.add_argument("logs")
    p.set_defaults(fn=recorder)
    p = sub.add_parser("reset")
    p.add_argument("--port", type=int, default=50000)
    p.set_defaults(fn=reset)
    p = sub.add_parser("write-table")
    p.add_argument("table", choices=sorted(set(tables()) | set(RESEALED)))
    p.add_argument("dictionary")
    p.set_defaults(fn=write_table)
    p = sub.add_parser("write-notional")
    p.add_argument("logs")
    p.add_argument("dictionary")
    p.add_argument("--delay", type=int, default=20)
    p.set_defaults(fn=write_notional)
    p = sub.add_parser("compare-tables")
    p.add_argument("dictionary")
    p.add_argument("pairs", nargs="+", help="TABLE or TABLE=file")
    p.set_defaults(fn=compare_tables)
    p = sub.add_parser("remove-files")
    p.set_defaults(fn=remove_files)
    p = sub.add_parser("copy-file")
    p.add_argument("source")
    p.add_argument("target")
    p.set_defaults(fn=copy_file)
    p = sub.add_parser("fsw-now")
    p.add_argument("logs")
    p.set_defaults(fn=fsw_now)
    p = sub.add_parser("next-due")
    p.add_argument("logs")
    p.add_argument("instance")
    p.set_defaults(fn=next_due)
    p = sub.add_parser("ref-start")
    p.set_defaults(fn=ref_start)
    p = sub.add_parser("stored-params")
    p.add_argument("dictionary")
    p.set_defaults(fn=stored_params)
    p = sub.add_parser("manifest-versions")
    p.set_defaults(fn=manifest_versions)
    p = sub.add_parser("read-table")
    p.add_argument("name")
    p.add_argument("dictionary")
    p.set_defaults(fn=read_table)
    p = sub.add_parser("check-sealed")
    p.add_argument("dictionary")
    p.set_defaults(fn=check_sealed)
    p = sub.add_parser("read-dp")
    p.add_argument("dictionary")
    p.set_defaults(fn=read_dp)
    p = sub.add_parser("count-dp")
    p.set_defaults(fn=count_dp)
    p = sub.add_parser("hash-file")
    p.add_argument("name")
    p.set_defaults(fn=hash_file)
    args = parser.parse_args()
    args.fn(args)


if __name__ == "__main__":
    main()
