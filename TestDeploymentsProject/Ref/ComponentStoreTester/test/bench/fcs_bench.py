#!/usr/bin/env python3
"""Bench actions of the FileComponentStore system tests on a native Linux Ref.

Every action is one command line of bench.json, run from the campaign root. The bench has no hardware:
"flash" installs the Ref binary into the empty work directory, "dump" reads it back, "gds" starts the
ground system and then Ref. Ref runs with the work directory as its working directory, so the record
directory is WORK/store. Processes are stopped only by the process id written when they were started.
"""

import argparse
import json
import os
import random
import re
import shutil
import signal
import socket
import subprocess
import sys
import time
from pathlib import Path

WORK = Path("bench-work")
STORE = WORK / "store"
PID_FILE = WORK / "ref.pid"
PARAMETER_FILE = WORK / "PrmDb.dat"  # FileHandlingConfig.Paths.prmDbFile
HEADER_SIZE = (
    21  # serialized Svc.FileComponentStore.RecordHeader: U32 U8 U16 U16 U32 U32 U32
)
KILL_WINDOW_S = 3.0  # plan L3-2, L3-3: the kill falls within this time
RECORD_FILE = re.compile(r"c\d+_r\d+\.[ab]")


def evidence(data):
    """One evidence row of the run record (fth keeps stdout lines of this form)."""
    print("EVIDENCE " + json.dumps(data, sort_keys=True))


def require_no_parameter_file():
    """Plan decision 11: each start logs the boot event PrmFileReadError only when there is no parameter file."""
    if PARAMETER_FILE.exists():
        raise SystemExit(f"bench: {PARAMETER_FILE} exists: no boot event would be logged")


def start_ref(port, logs):
    """Start Ref; its console output is appended to one file of the run record."""
    require_no_parameter_file()
    with open(Path(logs) / "ref.out", "a", encoding="utf-8") as out:
        ref = subprocess.Popen(
            ["./Ref", "-a", "127.0.0.1", "-p", str(port)],
            cwd=WORK,
            stdout=out,
            stderr=subprocess.STDOUT,
            start_new_session=True,
        )
    PID_FILE.write_text(f"{ref.pid}\n", encoding="utf-8")
    print(f"bench: Ref started pid={ref.pid}", flush=True)


def running(pid):
    """Whether the process exists and has not exited (an exited child stays a zombie until it is reaped)."""
    try:
        state = Path(f"/proc/{pid}/stat").read_text(encoding="utf-8")
    except (FileNotFoundError, ProcessLookupError):
        return False
    return state.rpartition(")")[2].split()[0] != "Z"


def require_alive():
    """Ref must still run when a test ends it: one that exited by itself is not a restart but a crash."""
    pid = int(PID_FILE.read_text(encoding="utf-8"))
    if not running(pid):
        raise SystemExit(f"bench: Ref pid={pid} had already exited")
    evidence({"alive": True})


def stop_ref(sig):
    """Signal the recorded Ref process and wait for its exit."""
    pid = int(PID_FILE.read_text(encoding="utf-8"))
    os.kill(pid, sig)
    for _ in range(150):
        if not running(pid):
            PID_FILE.unlink()
            return
        time.sleep(0.1)
    raise SystemExit(f"bench: Ref pid={pid} did not exit on signal {sig}")


def flash(args):
    if PID_FILE.is_file():
        stop_ref(signal.SIGKILL)
    shutil.rmtree(
        WORK, ignore_errors=True
    )  # the record directory is empty at run start
    WORK.mkdir()
    shutil.copyfile(args.image, WORK / "Ref")
    os.chmod(WORK / "Ref", 0o755)
    # No debugger on a native bench: the host name stands where fth expects a probe serial
    print(f"Serial# = {socket.gethostname()}")


def dump(args):
    shutil.copyfile(WORK / "Ref", args.readback)


def gds(args):
    """Ground system first, then Ref; stays in the foreground until terminated."""
    require_no_parameter_file()
    command = [
        "fprime-gds",
        "-n",
        "--gui",
        "none",
        "--dictionary",
        args.dictionary,
        "--logs",
        args.logs,
    ]
    ground = subprocess.Popen(command + ["--ip-port", str(args.port)])

    def stop(*_):
        if PID_FILE.is_file():
            stop_ref(signal.SIGTERM)
        ground.terminate()
        ground.wait()
        sys.exit(0)

    signal.signal(signal.SIGTERM, stop)
    signal.signal(signal.SIGINT, stop)
    time.sleep(args.delay)
    start_ref(args.port, args.logs)
    ground.wait()
    stop()


def recorder(args):
    """The event and telemetry recorder: a ground pipeline that logs each event and sample as it arrives.

    `fprime-cli events` is not used: it searches its whole event history for each event it prints and
    falls minutes behind late in a run."""
    from fprime_gds.executables.cli import ParserBase, StandardPipelineParser

    options = [
        "--dictionary",
        args.dictionary,
        "--logs",
        args.logs,
        "--log-prefix",
        "fprime-cli",
    ]
    parsed = ParserBase.parse_args(
        [StandardPipelineParser], "recorder", options, client=True
    )
    pipeline = StandardPipelineParser.pipeline_factory(parsed[0])
    signal.signal(signal.SIGTERM, lambda *_: sys.exit(0))
    signal.signal(signal.SIGINT, lambda *_: sys.exit(0))
    try:
        while True:
            signal.pause()
    finally:
        pipeline.disconnect()


def send(args):
    """One command. The plan names commands `instance.COMMAND`; the dictionary gives the full name."""
    names = [
        c["name"]
        for c in json.loads(Path(args.dictionary).read_text(encoding="utf-8"))[
            "commands"
        ]
    ]
    full = [n for n in names if n == args.command or n.endswith("." + args.command)]
    if len(full) != 1:
        raise SystemExit(
            f"bench: {args.command} names {len(full)} commands of the dictionary"
        )
    command = [
        "fprime-cli",
        "command-send",
        "--dictionary",
        args.dictionary,
        "--logs",
        args.logs,
        full[0],
    ]
    os.execvp(command[0], command + ["--arguments"] + args.arguments)


def restart(args):
    """Orderly restart: SIGTERM, wait for the exit, start."""
    require_alive()
    stop_ref(signal.SIGTERM)
    start_ref(args.port, args.logs)


def kill_restart(args):
    """Power loss: SIGKILL at a random time, start. `kill_t` is the delay drawn, in seconds."""
    delay = random.uniform(0.0, KILL_WINDOW_S)
    time.sleep(delay)
    require_alive()
    stop_ref(signal.SIGKILL)
    evidence({"kill_t": round(delay, 3)})
    start_ref(args.port, args.logs)


def corrupt(args):
    """Flip every bit of the first data byte of one record file."""
    if not RECORD_FILE.fullmatch(args.file):
        raise SystemExit(f"bench: {args.file} is not a record file name")
    with open(STORE / args.file, "r+b") as record:
        record.seek(HEADER_SIZE)
        before = record.read(1)
        record.seek(HEADER_SIZE)
        record.write(bytes([before[0] ^ 0xFF]))
    evidence(
        {
            "file": args.file,
            "offset": HEADER_SIZE,
            "before": before[0],
            "after": before[0] ^ 0xFF,
        }
    )


def read_store_files(_args):
    """Name, size and content of every entry of the record directory, hidden and temporary ones included.

    The first row is the number of entries, so an empty directory differs from an action that printed nothing."""
    entries = sorted(STORE.iterdir())
    evidence({"entries": len(entries)})
    for entry in entries:
        data = entry.read_bytes() if entry.is_file() else b""
        evidence({"name": entry.name, "size": len(data), "hex": data.hex()})


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    sub = parser.add_subparsers(dest="action", required=True)

    def action(fn, *names):
        command = sub.add_parser(fn.__name__)
        for name in names:
            command.add_argument(name)
        command.set_defaults(fn=fn)
        return command

    action(flash, "image")
    action(dump, "readback")
    ground = action(gds, "dictionary", "logs")
    ground.add_argument("--delay", type=float, required=True)
    action(recorder, "dictionary", "logs")
    action(send, "dictionary", "logs", "command").add_argument(
        "--arguments", nargs="*", default=[]
    )
    for command in (ground, action(restart, "logs"), action(kill_restart, "logs")):
        command.add_argument("--port", type=int, required=True)
    action(corrupt, "file")
    action(read_store_files)
    args = parser.parse_args()
    args.fn(args)


if __name__ == "__main__":
    main()
