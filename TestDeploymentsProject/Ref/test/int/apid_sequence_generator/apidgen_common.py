"""Names and check functions of the APIDGEN system tests (plan.json beside this file).

Each test sends the plan's procedure inside its windows and declares the plan's named checks. The verdict is
computed from the record when a window closes; waits are pacing only. Check functions read the record and
the bench evidence in it, never a file and never what a test sent.
"""
import ast

from apid_sequence_common import link_counts
from apid_sequence_common.names import *  # noqa: F401,F403
from apid_sequence_common.names import CONSECUTIVE, REQUEST

SAMPLE = "comQueue.comQueueDepth"  # the channel of the plan's telemetry packet `link`
DONE_EVENT = "apidSequenceTester.RequestDone"
ALL_CONSECUTIVE = CONSECUTIVE.format("every downlinked APID")
FILE_CONSECUTIVE = CONSECUTIVE.format("FW_PACKET_FILE")
TWO_APIDS = "at least two APIDs are downlinked in the window (check function over link_counts evidence)"
ZERO_AFTER_RESTART = "first downlink count after the restart is 0 on every downlinked APID in the link capture (check function over link_counts evidence)"
JOIN = "second RequestDone first == first RequestDone last + 1 (check function over the two RequestDone events)"
SUMS = ("each RequestDone first == number of counts requested on that APID since the restart (check function: sum of "
        "REQUEST lengths over commands.jsonl)")


def reqs(numbers):
    """Requirement ids of the component from their numbers."""
    return ["REQ-ApidSequenceGenerator-" + n for n in numbers.split()]


def bracket(bench, n=2):
    """The plan's "bracket (n link samples)", then the link rows of the window so far into the record."""
    bench.wait_samples(SAMPLE, n)
    bench.action("link_counts")


def counts_join(h):
    """L6-1: the two RequestDone events of the window join: the second starts one after the first ends."""
    events = h.window.events(DONE_EVENT)
    if len(events) != 2:
        return (False, f"{len(events)} RequestDone events in the window")
    last, first = events[0].args.get("last"), events[1].args.get("first")
    return (isinstance(last, int) and first == last + 1, f"first event last {last}, second event first {first}")


def firsts_are_sums(h):
    """L7-1: each RequestDone of the window starts at the number of counts the commands of the record asked
    for on its APID since the newest start of Ref, before the command that produced it.

    The sums are plain sums of the recorded REQUEST lengths; they stay below 16384 after the restart."""
    pairs = link_counts.commands_since_restart(h)
    if pairs is None:
        return (False, "command packets on the link and command rows of the record do not join")
    first_of_window = h.window.cmds[0].idx
    issued, wanted = {}, []
    for _, cmd in pairs:
        if cmd.name != REQUEST:
            continue
        args = ast.literal_eval(cmd.raw.strip())
        apid, length = str(args[0]), int(args[1])
        if cmd.idx >= first_of_window:
            wanted.append((apid, issued.get(apid, 0)))
        issued[apid] = issued.get(apid, 0) + length
    seen = [(e.args.get("apid"), e.args.get("first")) for e in h.window.events(DONE_EVENT)]
    return (bool(seen) and seen == wanted, f"events (APID, first) {seen}; recomputed {wanted}")
