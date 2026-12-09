"""Names and check functions of the APIDVAL system tests (plan.json beside this file).

Each test sends the plan's procedure inside its windows and declares the plan's named checks. The verdict is
computed from the record when a window closes; waits are pacing only. Check functions read the record and
the bench evidence in it, never a file and never what a test sent.
"""
import ast

from apid_sequence_common import link_counts
from apid_sequence_common.names import *  # noqa: F401,F403
from apid_sequence_common.names import MISMATCH, VALIDATE, VALIDATE_STEP

SAMPLE = "apidSequenceValidator.MismatchCount"  # a channel of the plan's telemetry packet `apidval`
MISMATCH_EVENT = "apidSequenceValidator.SequenceCountMismatch"
MODULUS = 16384  # written out: the checks do not use the code under test
IGNORED = ("SPP_IDLE_PACKET", "INVALID_UNINITIALIZED")  # SDD 3.5.1: counts on these APIDs are not validated
JOIN = ("the second SequenceCountMismatch received == the link-capture count of the command after VALIDATE, and the "
        "first expected == the link-capture count of the VALIDATE command + 1 (check function over link_counts evidence)")
EXPECTED_MODEL = ("each SequenceCountMismatch expected == that APID's expected count recomputed from every VALIDATE and "
                  "VALIDATE_STEP since the restart (check function: 14-bit model over commands.jsonl)")
COUNT_MODEL = ("last(MismatchCount) == mismatches recomputed from every VALIDATE, VALIDATE_STEP and uplinked command "
               "since the restart (check function: 14-bit model over commands.jsonl and link_counts evidence)")
AFTER_RESTART = "first uplink FW_PACKET_COMMAND count after the restart is not 0 in the link capture (check function over link_counts evidence)"


def reqs(numbers):
    """Requirement ids of the component from their numbers."""
    return ["REQ-ApidSequenceValidator-" + n for n in numbers.split()]


def bracket(bench, n=2):
    """The plan's "bracket (n apidval samples)", then the link rows of the window so far into the record."""
    bench.wait_samples(SAMPLE, n)
    bench.action("link_counts")


def mismatch_joins_link(h):
    """L2-3: the two mismatch events carry the counts the link capture shows around the VALIDATE command."""
    rows = link_counts.window_rows(h)
    validate = [c.opcode for c in h.window.cmds if c.name == VALIDATE]
    events = h.window.events(MISMATCH_EVENT)
    if rows is None or len(validate) != 1 or len(events) != 2:
        return (False, f"{len(events)} mismatch events, {len(validate)} VALIDATE commands, link rows of the window "
                       f"{'found' if rows is not None else 'not found'}")
    uplinked = [row for row in rows if link_counts.command_of(row) is not None]
    at = [i for i, row in enumerate(uplinked) if link_counts.command_of(row)[0] == validate[0]]
    if len(at) != 1 or at[0] + 1 >= len(uplinked):
        return (False, f"{len(at)} VALIDATE packets among {len(uplinked)} uplinked command packets of the window")
    count, following = uplinked[at[0]]["count"], uplinked[at[0] + 1]["count"]
    first, second = events[0].args, events[1].args
    return (first.get("expected") == (count + 1) % MODULUS and second.get("received") == following,
            f"VALIDATE packet count {count}, following command count {following}; first event expected "
            f"{first.get('expected')}, second event received {second.get('received')}")


def model(h):
    """Mismatches the SDD's rule gives for every count validated since the newest start of Ref.

    Returns a list of (APID name, received, expected, command row index), or None when the command packets on
    the link and the command rows of the record cannot be joined. Every uplinked packet is one validated
    count; a VALIDATE or VALIDATE_STEP command then adds the counts its recorded arguments name. A count is
    compared in its low 14 bits with the APID's expected count, which is then the received count plus one
    modulo 16384; an APID's first count is accepted; counts on the two reserved APIDs are not compared."""
    pairs = link_counts.commands_since_restart(h)
    if pairs is None:
        return None
    expected, found = {}, []

    def validate(apid, raw, idx):
        received = raw % MODULUS
        if apid in IGNORED:
            return
        if apid in expected and expected[apid] != received:
            found.append((apid, received, expected[apid], idx))
        expected[apid] = (received + 1) % MODULUS

    for up, cmd in pairs:
        validate(up["name"], up["count"], cmd.idx)
        if cmd.name in (VALIDATE, VALIDATE_STEP):
            args = ast.literal_eval(cmd.raw.strip())
            apid, first = str(args[0]), int(args[1])
            step, length = (int(args[2]), int(args[3])) if cmd.name == VALIDATE_STEP else (1, int(args[2]))
            for i in range(length):
                validate(apid, (first + i * step) % 65536, cmd.idx)
    return found


def expected_counts_recomputed(h):
    """L7-1: every mismatch event of the window is a mismatch of the model, with the model's expected count."""
    found = model(h)
    if found is None:
        return (False, "command packets on the link and command rows of the record do not join")
    first = h.window.cmds[0].idx
    wanted = [(apid, received, expected) for apid, received, expected, idx in found if idx >= first]
    seen = [(e.args.get("apid"), e.args.get("received"), e.args.get("expected")) for e in h.window.events(MISMATCH_EVENT)]
    return (bool(seen) and sorted(seen) == sorted(wanted), f"events {seen}; recomputed {wanted}")


def mismatch_count_recomputed(h):
    """L7-1: the last MismatchCount sample of the window is the number of mismatches of the model."""
    found = model(h)
    samples = h.window.channel(SAMPLE)
    if found is None or not samples:
        return (False, f"{len(samples)} samples; model {'built' if found is not None else 'not built'}")
    return (samples[-1].value == len(found), f"last sample {samples[-1].value}; recomputed {len(found)}")
