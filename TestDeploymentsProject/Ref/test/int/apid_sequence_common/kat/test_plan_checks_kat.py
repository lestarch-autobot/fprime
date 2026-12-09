"""Known-answer tests of the check functions of the two plans (`apidval_common`, `apidgen_common`): each on one
record that holds and at least one that does not. Run with `pytest` from this directory; no bench is used."""
import importlib
import sys
from pathlib import Path
from types import SimpleNamespace as NS

INT = Path(__file__).resolve().parent.parent.parent
sys.path.insert(0, str(Path(__file__).resolve().parent))
from test_link_counts_kat import MARK, cmd, context, up, up_marker  # noqa: E402

VALIDATE, STEP, REQUEST = 0x10008000, 0x10008001, 0x10008002


def plan_module(directory, name):
    """A plan's module, imported with that plan's directory first on the path so it finds its own copy of
    the shared code."""
    for loaded in [m for m in sys.modules if m.startswith("apid_sequence_common")]:
        del sys.modules[loaded]
    sys.path.insert(0, str(INT / directory))
    try:
        return importlib.import_module(name)
    finally:
        sys.path.pop(0)


val = plan_module("apid_sequence_validator", "apidval_common")
gen = plan_module("apid_sequence_generator", "apidgen_common")


def mismatch(apid, received, expected):
    return NS(short=val.MISMATCH_EVENT, args={"apid": apid, "received": received, "expected": expected})


def sample(value):
    return NS(short=val.SAMPLE, value=value)


def validator_record(events, last):
    """Marker, VALIDATE(FW_PACKET_HAND, 23384, 2), VALIDATE_STEP(FW_PACKET_HAND, 10, 10, 3), then a command whose
    packet count on the link skips one; the model gives 7000/absent, 10/7002, 20/11, 30/21 and command 4/3."""
    rows = [up_marker(0, 0, 80), up(1, 1, VALIDATE), up(2, 2, STEP), up(3, 4, 0x500)]
    cmds = [cmd(1, "CdhCore.cmdDisp.CMD_NO_OP_STRING", MARK),
            cmd(2, "Ref.apidSequenceTester.VALIDATE", VALIDATE, "['FW_PACKET_HAND', 23384, 2]"),
            cmd(3, "Ref.apidSequenceTester.VALIDATE_STEP", STEP, "['FW_PACKET_HAND', 10, 10, 3]"),
            cmd(4, "CdhCore.cmdDisp.CMD_NO_OP", 0x500), cmd(5, "CdhCore.cmdDisp.CMD_NO_OP_STRING", MARK)]
    h = context(rows, cmds, events, start=80, end=81)
    h.record.commands = cmds
    h.window.channel = lambda short: [sample(last)] if short == val.SAMPLE else []
    return h


MODEL = [("FW_PACKET_HAND", 10, 7002), ("FW_PACKET_HAND", 20, 11), ("FW_PACKET_HAND", 30, 21), ("FW_PACKET_COMMAND", 4, 3)]


def test_validator_model():
    h = validator_record([mismatch(*m) for m in MODEL], 4)
    assert [m[:3] for m in val.model(h)] == MODEL
    assert val.expected_counts_recomputed(h)[0]
    assert val.mismatch_count_recomputed(h)[0]


def test_validator_model_fails():
    wrong = [mismatch(*m) for m in MODEL[:3]] + [mismatch("FW_PACKET_COMMAND", 4, 2)]
    assert not val.expected_counts_recomputed(validator_record(wrong, 4))[0]
    assert not val.expected_counts_recomputed(validator_record([mismatch(*m) for m in MODEL[:3]], 4))[0]
    assert not val.expected_counts_recomputed(validator_record([], 4))[0]
    assert not val.mismatch_count_recomputed(validator_record([mismatch(*m) for m in MODEL], 3))[0]


def test_validator_model_ignores_the_reserved_apids():
    h = validator_record([], 0)
    h.record.commands[1].raw = "['SPP_IDLE_PACKET', 5, 2]"
    h.record.commands[2].raw = "['INVALID_UNINITIALIZED', 10, 10, 3]"
    assert [m[:3] for m in val.model(h)] == [("FW_PACKET_COMMAND", 4, 3)]


def join_record(first_expected, second_received):
    rows = [up_marker(0, 100, 24), up(1, 101, 0x500), up(2, 102, VALIDATE), up(3, 103, 0x500)]
    cmds = [cmd(1, "CdhCore.cmdDisp.CMD_NO_OP_STRING", MARK), cmd(2, "CdhCore.cmdDisp.CMD_NO_OP", 0x500),
            cmd(3, "Ref.apidSequenceTester.VALIDATE", VALIDATE, "['FW_PACKET_COMMAND', 9000, 1]"),
            cmd(4, "CdhCore.cmdDisp.CMD_NO_OP", 0x500), cmd(5, "CdhCore.cmdDisp.CMD_NO_OP_STRING", MARK)]
    events = [mismatch("FW_PACKET_COMMAND", 9000, first_expected), mismatch("FW_PACKET_COMMAND", second_received, 9001)]
    return context(rows, cmds, events, start=24, end=25)


def test_mismatch_joins_link():
    assert val.mismatch_joins_link(join_record(103, 103))[0]
    assert not val.mismatch_joins_link(join_record(104, 103))[0]
    assert not val.mismatch_joins_link(join_record(103, 104))[0]


def request_done(apid, first, last):
    return NS(short=gen.DONE_EVENT, args={"apid": apid, "first": first, "last": last})


def test_counts_join():
    assert gen.counts_join(context([], events=[request_done("FW_PACKET_UNKNOWN", 0, 1), request_done("FW_PACKET_UNKNOWN", 2, 3)]))[0]
    assert not gen.counts_join(context([], events=[request_done("FW_PACKET_UNKNOWN", 0, 1), request_done("FW_PACKET_UNKNOWN", 3, 4)]))[0]
    assert not gen.counts_join(context([], events=[request_done("FW_PACKET_UNKNOWN", 0, 1)]))[0]


def sums_record(firsts):
    """Before the window: REQUEST(FW_PACKET_HAND, 5) and (FW_PACKET_PARAM, 2). In it: one count on each."""
    earlier = {"S": {"link_counts": [up(0, 0, REQUEST), up(1, 1, REQUEST)]}}
    rows = [up_marker(2, 2, 80), up(3, 3, REQUEST), up(4, 4, REQUEST)]
    before = [cmd(1, "Ref.apidSequenceTester.REQUEST", REQUEST, "['FW_PACKET_HAND', 5]"),
              cmd(2, "Ref.apidSequenceTester.REQUEST", REQUEST, "['FW_PACKET_PARAM', 2]")]
    cmds = [cmd(3, "CdhCore.cmdDisp.CMD_NO_OP_STRING", MARK),
            cmd(4, "Ref.apidSequenceTester.REQUEST", REQUEST, "['FW_PACKET_HAND', 1]"),
            cmd(5, "Ref.apidSequenceTester.REQUEST", REQUEST, "['FW_PACKET_PARAM', 1]"),
            cmd(6, "CdhCore.cmdDisp.CMD_NO_OP_STRING", MARK)]
    events = [request_done("FW_PACKET_HAND", firsts[0], firsts[0]), request_done("FW_PACKET_PARAM", firsts[1], firsts[1])]
    h = context(rows, cmds, events, start=80, end=81, other_tests=earlier)
    h.record.commands = before + cmds
    return h


def test_firsts_are_sums():
    assert gen.firsts_are_sums(sums_record((5, 2)))[0]
    assert not gen.firsts_are_sums(sums_record((5, 3)))[0]
    assert not gen.firsts_are_sums(sums_record((0, 0)))[0]
