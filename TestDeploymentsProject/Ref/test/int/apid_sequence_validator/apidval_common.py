"""Names and check functions of the APIDVAL system tests (plan.json beside this file).

Each test sends the plan's procedure inside its windows and declares the plan's named checks. The verdict is
computed from the record when a window closes; waits are pacing only. Check functions read the record and
the bench evidence in it, never a file and never what a test sent.
"""
import ast

from apid_sequence_common import link_counts
from apid_sequence_common.names import *  # noqa: F401,F403
from apid_sequence_common.names import MISMATCH, VALIDATE, VALIDATE_STEP

SAMPLE = "apidSequenceValidator.MismatchCount"
REPORTING = "apidSequenceValidator.ReportingEnabled"
LINK_SAMPLE = "comQueue.comQueueDepth"  # the channel of the plan's telemetry packet `link`: written every second
MISMATCH_EVENT = "apidSequenceValidator.SequenceCountMismatch"
REPORTING_EVENT = "apidSequenceValidator.ReportingSet"
DONE_EVENT = "apidSequenceTester.ValidateDone"
SENTINEL_APID = "FW_PACKET_LOG"  # the plan's sentinel: VALIDATE(FW_PACKET_LOG, 0, 1), one mismatch of 0 against 1
MODULUS = 16384  # written out: the checks do not use the code under test
IGNORED = ("SPP_IDLE_PACKET", "INVALID_UNINITIALIZED")  # SDD 3.5.1: counts on these APIDs are not validated
JOIN = ("the second FW_PACKET_COMMAND SequenceCountMismatch received == the link-capture count of the command after "
        "VALIDATE(FW_PACKET_COMMAND), and the first expected == the link-capture count of that VALIDATE command + 1 "
        "(check function over link_counts evidence)")
EXPECTED_MODEL = ("each SequenceCountMismatch expected == that APID's expected count recomputed from every VALIDATE and "
                  "VALIDATE_STEP since the restart (check function: 14-bit model over commands.jsonl)")
COUNT_MODEL = ("last(MismatchCount) == mismatches recomputed from every VALIDATE, VALIDATE_STEP and uplinked command "
               "since the restart (check function: 14-bit model over commands.jsonl and link_counts evidence)")
AFTER_RESTART = "first uplink FW_PACKET_COMMAND count after the restart is not 0 in the link capture (check function over link_counts evidence)"
FIRST_IS_ONE = ("the first MismatchCount sample of the window is 1 (check function; with both sentinels done, no sample "
                "is a failure)")
FILE_OVERLAP_FILE = ("at least 20 downlink FW_PACKET_FILE packets lie between the first and the last "
                     "ValidateDone(apid=FW_PACKET_FILE) (check function over link_counts evidence)")


def rise(n):
    """Name of the plan's count check of a window whose test makes `n` mismatches."""
    return (f"MismatchCount rises by {n + 1} from its first to its last sample of the window: {n} from the test and 1 "
            "from the closing sentinel (check function; with both sentinels done, fewer than 2 samples is a failure)")


def reporting(value):
    """Name of the plan's check of the ReportingEnabled channel in a window that sends SET_REPORTING."""
    return (f"a ReportingEnabled sample of the window follows ReportingSet and its last value is {value} (check "
            "function; with ReportingSet in the window, no sample is a failure)")


def reqs(numbers):
    """Requirement ids of the component from their numbers."""
    return ["REQ-ApidSequenceValidator-" + n for n in numbers.split()]


def bracket(bench, n=3):
    """The plan's "bracket (3 link samples)": `n` more samples of a channel Ref writes every second whatever the
    validator does, so the wait does not depend on the unit and the telemetry cycle after a sentinel has run."""
    bench.wait_samples(LINK_SAMPLE, n)


def link_rows(bench):
    """The link rows of the test so far into the record, for the checks over the link capture."""
    bench.action("link_counts")


def _sentinels_done(h):
    """The window's sentinel ValidateDone events: they show the helper made the sentinel calls."""
    return [e for e in h.window.events(DONE_EVENT)
            if e.args.get("apid") == SENTINEL_APID and e.args.get("first") == 0 and e.args.get("length") == 1]


def _count_samples(h):
    """(MismatchCount samples of the window, None) or (None, an UNVERIFIED result) when a sentinel did not complete.

    A window opens and closes with a sentinel. With both done and the plan's STD holding, the uplink, the helper
    and the telemetry path worked, so what the samples show, or their absence, is the validator's."""
    done = _sentinels_done(h)
    if len(done) < 2:
        return None, (False, f"{len(done)} sentinel ValidateDone events in the window: not judged", [], True)
    return h.window.channel(SAMPLE), None


def mismatch_rise(n):
    """Check function of `rise(n)`: last minus first MismatchCount sample of the window is n + 1."""
    def judge(h):
        samples, unjudged = _count_samples(h)
        if unjudged:
            return unjudged
        if len(samples) < 2:
            return (False, f"{len(samples)} MismatchCount samples in a window with both sentinels done")
        got = samples[-1].value - samples[0].value
        return (got == n + 1, f"first {samples[0].value}, last {samples[-1].value}, rise {got}; {len(samples)} samples")
    return judge


def first_sample_is_one(h):
    """Check function of FIRST_IS_ONE: the opening sentinel's sample is the first mismatch since the start."""
    samples, unjudged = _count_samples(h)
    if unjudged:
        return unjudged
    if not samples:
        return (False, "no MismatchCount sample in a window with both sentinels done")
    return (samples[0].value == 1, f"first sample {samples[0].value}")


def reporting_sample(value):
    """Check function of `reporting(value)`: after the window's ReportingSet event the channel was sent, and its
    last sample is `value`. The event shows the command ran, so a missing sample is the validator's."""
    def judge(h):
        events = h.window.events(REPORTING_EVENT)
        if not events:
            return (False, "no ReportingSet event in the window: the command is not shown to have run", [], True)
        samples = h.window.channel(REPORTING)
        if not samples:
            return (False, "no ReportingEnabled sample in a window with a ReportingSet event")
        return (str(samples[-1].value) == value, f"last sample {samples[-1].value}; {len(samples)} samples")
    return judge


def _command_apid(cmd):
    """First argument of a recorded VALIDATE command: its APID name."""
    return str(ast.literal_eval(cmd.raw.strip())[0])


def mismatch_joins_link(h):
    """L2-3: the two FW_PACKET_COMMAND mismatch events carry the counts the link capture shows around the
    VALIDATE(FW_PACKET_COMMAND) command. The sentinels are VALIDATE commands too: the one judged is found by its
    place among the window's VALIDATE commands."""
    rows = link_counts.window_rows(h)
    validates = [c for c in h.window.cmds if c.name == VALIDATE]
    place = [i for i, c in enumerate(validates) if _command_apid(c) == link_counts.COMMAND]
    events = [e for e in h.window.events(MISMATCH_EVENT) if e.args.get("apid") == link_counts.COMMAND]
    if rows is None or len(place) != 1 or len(events) != 2:
        return (False, f"{len(events)} FW_PACKET_COMMAND mismatch events, {len(place)} VALIDATE(FW_PACKET_COMMAND) "
                       f"commands, link rows of the window {'found' if rows is not None else 'not found'}")
    uplinked = [row for row in rows if link_counts.command_of(row) is not None]
    at = [i for i, row in enumerate(uplinked) if link_counts.command_of(row)[0] == validates[0].opcode]
    if len(at) != len(validates) or at[place[0]] + 1 >= len(uplinked):
        return (False, f"{len(at)} VALIDATE packets among {len(uplinked)} uplinked command packets of the window")
    count, following = uplinked[at[place[0]]]["count"], uplinked[at[place[0]] + 1]["count"]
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
