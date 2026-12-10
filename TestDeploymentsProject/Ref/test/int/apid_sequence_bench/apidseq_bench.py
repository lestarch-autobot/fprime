#!/usr/bin/env python3
"""Bench actions of the APID sequence system tests (plans APIDVAL and APIDGEN) on a native Linux Ref.

Every action is one command line of a plan's bench.json, run from the campaign root. The bench has no
hardware: "flash" installs the Ref binary into the work directory, "dump" reads it back, "gds" starts the
ground system, the link capture and then Ref, "reset" stops and starts the Ref process. "toolchain" is
not a bench action: it prints the toolchain JSON of a build cache for `fth manifest`.

The link capture is a TCP relay between Ref and the ground system that paces the downlink: Ref connects to the capture, the
capture connects to the ground system, and every block of bytes relayed is written with its direction and
host time to `link-capture.jsonl` in the record. `link-counts` decodes that file with
`link_counts.decode` and prints one evidence row per Space Packet not printed by an earlier call.
"""
import argparse
import getpass
import json
import os
import shutil
import signal
import socket
import subprocess
import sys
import threading
import time
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent.parent))
from apid_sequence_common import link_counts  # noqa: E402

WORK = Path("bench-work")
PID_FILE = WORK / "ref.pid"
STATE_FILE = WORK / "link-counts.next"
CAPTURE = "link-capture.jsonl"
FILE_NAME = "apidseq_16m.bin"
FILE_SIZE = 16 * 1024 * 1024  # about 32 s of downlink on this bench, so commands can overlap it
FALLBACK_TM_FRAME_SIZE = 1024


def start_ref(port):
    out = open(WORK / "ref.out", "a")
    proc = subprocess.Popen(["./Ref", "-a", "127.0.0.1", "-p", str(port)], cwd=WORK, stdout=out,
                            stderr=subprocess.STDOUT, start_new_session=True)
    PID_FILE.write_text(f"{proc.pid}\n")
    print(f"bench: Ref started pid={proc.pid}", flush=True)
    return proc


def stop_ref():
    """Stop the Ref process this bench started, by its recorded pid."""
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
    # The file the plans downlink: 16 MiB of a fixed byte pattern
    (WORK / FILE_NAME).write_bytes((bytes(range(251)) * (FILE_SIZE // 251 + 1))[:FILE_SIZE])
    # No debugger on a native bench: the host name stands where the tool expects a probe serial
    print(f"Serial# = {socket.gethostname()}")


def dump(args):
    shutil.copyfile(WORK / "Ref", args.readback)


#: Rate of the bench downlink, in bytes of frames per second. A 16 MiB file is about 31 MiB of frames and takes
#: about 32 s, the duration the plans' file tests are written for: it ends inside their 40 s wait however long
#: a command takes to return. Unpaced, Ref sends the file in about 2 s.
DOWNLINK_RATE = 1024 * 1024
DOWNLINK_BLOCK = 4096  # bytes read at once from Ref
DOWNLINK_BURST = 0.05  # seconds of unused rate that may be caught up
DOWNLINK_BUFFER = 32 * 1024  # receive buffer of the socket Ref connects to


class Capture:
    """TCP relay between Ref and the ground system that writes what it relays and paces the downlink."""

    def __init__(self, listen_port, ground_port, path):
        self.ground_port = ground_port
        self.out = open(path, "a", buffering=1)
        self.lock = threading.Lock()
        self.server = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
        self.server.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
        # A small receive buffer, inherited by the accepted socket, keeps little downlink waiting unread
        self.server.setsockopt(socket.SOL_SOCKET, socket.SO_RCVBUF, DOWNLINK_BUFFER)
        self.server.bind(("127.0.0.1", listen_port))
        self.server.listen(1)

    def write(self, direction, data=b""):
        with self.lock:
            self.out.write(json.dumps({"t": round(time.time(), 6), "dir": direction, "hex": data.hex()}) + "\n")

    def relay(self, source, sink, direction):
        """Write and pass on what `source` sends. The downlink is passed on at no more than `DOWNLINK_RATE`:
        the capture reads no faster, so Ref's sends wait as they would on a link of that rate."""
        paced = direction == "down"
        ready = time.monotonic()
        try:
            while True:
                data = source.recv(DOWNLINK_BLOCK if paced else 65536)
                if not data:
                    break
                self.write(direction, data)
                sink.sendall(data)
                if paced:
                    ready = max(ready, time.monotonic() - DOWNLINK_BURST) + len(data) / DOWNLINK_RATE
                    time.sleep(max(0.0, ready - time.monotonic()))
        except OSError:
            pass
        finally:
            # One side closed: close both so the other relay ends and the next connection starts clean
            for sock in (source, sink):
                try:
                    sock.shutdown(socket.SHUT_RDWR)
                except OSError:
                    pass

    def serve(self):
        """One connection at a time: Ref connects, the capture connects to the ground system for it."""
        while True:
            ref, _ = self.server.accept()
            try:
                ground = socket.create_connection(("127.0.0.1", self.ground_port), timeout=10)
                ground.settimeout(None)
            except OSError as error:
                print(f"bench: capture cannot reach the ground system: {error}", flush=True)
                ref.close()
                continue
            self.write("connect")
            print("bench: capture connected Ref to the ground system", flush=True)
            up = threading.Thread(target=self.relay, args=(ground, ref, "up"), daemon=True)
            up.start()
            self.relay(ref, ground, "down")
            up.join()
            ref.close()
            ground.close()
            self.write("disconnect")


GROUND_SOCKETS = ("/tmp/fprime-server-in-{user}", "/tmp/fprime-server-out-{user}")


def descendants(root):
    """Process ids of ``root`` and of every process below it, read from /proc."""
    parents = {}
    for entry in Path("/proc").iterdir():
        if entry.name.isdigit():
            try:
                fields = (entry / "stat").read_text().rsplit(")", 1)[1].split()
            except (OSError, IndexError):
                continue
            parents[int(entry.name)] = int(fields[1])
    found = {root}
    grew = True
    while grew:
        more = {pid for pid, parent in parents.items() if parent in found} - found
        grew = bool(more)
        found |= more
    return found


def alive(pid):
    """True while ``pid`` is a running process (a zombie is not)."""
    try:
        return (Path("/proc") / str(pid) / "stat").read_text().rsplit(")", 1)[1].split()[0] != "Z"
    except (OSError, IndexError):
        return False


def gds(args):
    """Ground system first, then the capture, then Ref; stays in the foreground until terminated."""
    cmd = ["fprime-gds", "-n", "--gui", "none", "--dictionary", args.dictionary, "--logs", args.logs,
           "--ip-port", str(args.port), "--framing-selection", "space-packet-space-data-link"]
    # Its own process group: the ground system starts further processes, which must end with it
    ground = subprocess.Popen(cmd, start_new_session=True)

    def stop_ground():
        """End the ground system and every process it started, then remove its two socket files.

        The ground system starts its comm process in a session of its own, and that process can ignore SIGTERM:
        the descendants are listed before the first signal, and SIGKILL follows SIGTERM.
        """
        pids = descendants(ground.pid)
        for sig, grace in ((signal.SIGTERM, 4.0), (signal.SIGKILL, 1.0)):
            pids |= descendants(ground.pid)
            for pid in pids:
                try:
                    os.kill(pid, sig)
                except ProcessLookupError:
                    pass
            deadline = time.monotonic() + grace
            while time.monotonic() < deadline and any(alive(pid) for pid in pids):
                ground.poll()
                time.sleep(0.1)
        for name in GROUND_SOCKETS:
            Path(name.format(user=getpass.getuser())).unlink(missing_ok=True)

    def stop(*_):
        stop_ref()
        stop_ground()
        sys.exit(0)

    signal.signal(signal.SIGTERM, stop)
    signal.signal(signal.SIGINT, stop)
    time.sleep(args.delay)
    if ground.poll() is not None:
        stop_ground()
        raise SystemExit(f"bench: the ground system ended with status {ground.returncode} before Ref was started")
    capture = Capture(args.ref_port, args.port, Path(args.logs) / CAPTURE)
    threading.Thread(target=capture.serve, daemon=True).start()
    start_ref(args.ref_port)
    ground.wait()
    stop_ref()
    stop_ground()


def recorder(args):
    """The event and telemetry recorder, with the ground receive time of each event.

    Connects a ground data system pipeline to the running ground system. The pipeline logs every event and
    every telemetry sample as it arrives, one line each, to event.log and channel.log under
    `logs`/fprime-cli-<time>. Each line of that event.log is copied to `logs`/event-recv.log behind the host
    time at which it appeared there (polled every 20 ms)."""
    from fprime_gds.executables.cli import ParserBase, StandardPipelineParser

    parsed = ParserBase.parse_args([StandardPipelineParser], "recorder", ["--dictionary", args.dictionary, "--logs",
                                   args.logs, "--log-prefix", "fprime-cli"], client=True)
    pipeline = StandardPipelineParser.pipeline_factory(parsed[0])
    stopping = []
    signal.signal(signal.SIGTERM, lambda *_: stopping.append(True))
    signal.signal(signal.SIGINT, lambda *_: stopping.append(True))
    try:
        log, held = open(Path(parsed[0].logs) / "event.log", encoding="utf-8", errors="replace"), ""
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
    start_ref(args.ref_port)


def evidence(data):
    """One evidence row of the run record (the test tool keeps stdout lines of this form)."""
    print("EVIDENCE " + json.dumps(data, sort_keys=True))


def dictionary_facts(path):
    """(TM frame size, APID number to name) from the deployment dictionary."""
    with open(path, encoding="utf-8") as handle:
        dictionary = json.load(handle)
    size = FALLBACK_TM_FRAME_SIZE
    for constant in dictionary.get("constants", []):
        if constant.get("qualifiedName") == "ComCfg.TmFrameFixedSize":
            size = int(constant["value"])
    names = {}
    for definition in dictionary.get("typeDefinitions", []):
        if definition.get("qualifiedName") == "ComCfg.Apid":
            names = {int(member["value"]): member["name"] for member in definition["enumeratedConstants"]}
    if not names:
        raise SystemExit("bench: the dictionary has no ComCfg.Apid enumeration")
    return size, names


def link_counts_action(args):
    """One evidence row per Space Packet of the capture that no earlier call of this action printed."""
    size, names = dictionary_facts(args.dictionary)
    with open(Path(args.logs) / CAPTURE, encoding="utf-8") as handle:
        # A last line still being written is left for the next call
        capture = [json.loads(line) for line in handle.read().split("\n")[:-1] if line.strip()]
    rows = link_counts.decode(capture, size, names)
    first = int(STATE_FILE.read_text()) if STATE_FILE.is_file() else 0
    for row in rows[first:]:
        evidence(row)
    STATE_FILE.write_text(f"{len(rows)}\n")


def manifest_versions(args):
    """Describe strings of the repositories the run's manifest pins (`fth run` names the manifest in FTH_MANIFEST)."""
    path = os.environ.get("FTH_MANIFEST")
    if not path:
        evidence({"describe": []})
        return
    with open(path, encoding="utf-8") as manifest:
        pinned = json.load(manifest)
    evidence({"describe": sorted({str(r["describe"]) for r in pinned.get("repos", []) if r.get("describe")})})


def cache_values(build_cache):
    """The entries of a build cache's CMakeCache.txt, by name."""
    values = {}
    for line in (Path(build_cache) / "CMakeCache.txt").read_text(encoding="utf-8").splitlines():
        name, sep, value = line.partition("=")
        if sep and not line.startswith(("#", "//")):
            values[name.split(":")[0]] = value
    return values


def toolchain(args):
    """Print the toolchain JSON of a build cache: the compiler that built it and whether it is instrumented."""
    values = cache_values(args.build_cache)
    compiler = values["CMAKE_CXX_COMPILER"]
    version = subprocess.run([compiler, "--version"], capture_output=True, text=True, check=True).stdout.splitlines()[0]
    print(json.dumps({"compiler": version, "compiler_path": compiler,
                      "cmake_build_type": values.get("CMAKE_BUILD_TYPE", ""),
                      "cmake_generator": values.get("CMAKE_GENERATOR", ""),
                      "gcov_instrumented": values.get("REF_APID_SEQUENCE_COVERAGE", "OFF") == "ON"}, indent=1))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    sub = parser.add_subparsers(dest="action", required=True)
    p = sub.add_parser("flash")
    p.add_argument("image")
    p.set_defaults(run=flash)
    p = sub.add_parser("dump")
    p.add_argument("readback")
    p.set_defaults(run=dump)
    p = sub.add_parser("gds")
    p.add_argument("dictionary")
    p.add_argument("logs")
    p.add_argument("--port", type=int, required=True, help="port of the ground system's IP adapter")
    p.add_argument("--ref-port", type=int, required=True, help="port of the link capture, which Ref connects to")
    p.add_argument("--delay", type=float, default=30.0, help="seconds between starting the ground system and Ref")
    p.set_defaults(run=gds)
    p = sub.add_parser("recorder")
    p.add_argument("dictionary")
    p.add_argument("logs")
    p.set_defaults(run=recorder)
    p = sub.add_parser("reset")
    p.add_argument("--ref-port", type=int, required=True)
    p.set_defaults(run=reset)
    p = sub.add_parser("link-counts")
    p.add_argument("dictionary")
    p.add_argument("logs")
    p.set_defaults(run=link_counts_action)
    p = sub.add_parser("manifest-versions")
    p.set_defaults(run=manifest_versions)
    p = sub.add_parser("toolchain")
    p.add_argument("build_cache")
    p.set_defaults(run=toolchain)
    args = parser.parse_args()
    args.run(args)


if __name__ == "__main__":
    main()
