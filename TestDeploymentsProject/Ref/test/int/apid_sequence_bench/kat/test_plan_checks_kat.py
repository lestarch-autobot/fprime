"""Known-answer tests of the check functions of the two plans (`apidval_common`, `apidgen_common`): each on one
record that holds and at least one that does not. Run with `pytest` from this directory; no bench is used."""
import importlib
import sys
from pathlib import Path
from types import SimpleNamespace as NS

INT = Path(__file__).resolve().parent.parent.parent
sys.path.insert(0, str(Path(__file__).resolve().parent))
from test_link_counts_kat import MARK, cmd, context, down, lc, up, up_marker  # noqa: E402
from apid_sequence_common import names  # noqa: E402

VALIDATE, STEP, REQUEST = 0x10008000, 0x10008001, 0x10008002


def plan_module(directory, name):
    """A plan's module, imported as the test tool imports it: the plan's directory on the path beside the parent of the
    shared package."""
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


def join_record(first_expected, second_received, sentinel_events=True):
    """A window as the plan sends it: sentinel, NO_OP, VALIDATE(FW_PACKET_COMMAND, 9000, 1), NO_OP, sentinel."""
    rows = [up_marker(0, 100, 24), up(1, 101, VALIDATE), up(2, 102, 0x500), up(3, 103, VALIDATE), up(4, 104, 0x500),
            up(5, 105, VALIDATE)]
    sentinel = "['FW_PACKET_LOG', 0, 1]"
    cmds = [cmd(1, "CdhCore.cmdDisp.CMD_NO_OP_STRING", MARK),
            cmd(2, "Ref.apidSequenceTester.VALIDATE", VALIDATE, sentinel), cmd(3, "CdhCore.cmdDisp.CMD_NO_OP", 0x500),
            cmd(4, "Ref.apidSequenceTester.VALIDATE", VALIDATE, "['FW_PACKET_COMMAND', 9000, 1]"),
            cmd(5, "CdhCore.cmdDisp.CMD_NO_OP", 0x500), cmd(6, "Ref.apidSequenceTester.VALIDATE", VALIDATE, sentinel),
            cmd(7, "CdhCore.cmdDisp.CMD_NO_OP_STRING", MARK)]
    events = [mismatch("FW_PACKET_COMMAND", 9000, first_expected), mismatch("FW_PACKET_COMMAND", second_received, 9001)]
    if sentinel_events:
        events = [mismatch("FW_PACKET_LOG", 0, 1)] + events + [mismatch("FW_PACKET_LOG", 0, 1)]
    return context(rows, cmds, events, start=24, end=25)


def test_mismatch_joins_link():
    assert val.mismatch_joins_link(join_record(104, 104))[0]
    assert val.mismatch_joins_link(join_record(104, 104, sentinel_events=False))[0]
    assert not val.mismatch_joins_link(join_record(105, 104))[0]
    assert not val.mismatch_joins_link(join_record(104, 105))[0]
    assert not val.mismatch_joins_link(join_record(102, 102))[0]  # the counts around a sentinel, not the judged command


def sentinel_done():
    return NS(short=val.DONE_EVENT, args={"apid": val.SENTINEL_APID, "first": 0, "length": 1, "lastReturned": 0})


def count_record(values, sentinels=2, reporting=(), reporting_events=0):
    """A window with `sentinels` sentinel ValidateDone events and the given MismatchCount samples."""
    events = [sentinel_done() for _ in range(sentinels)]
    events.append(NS(short=val.DONE_EVENT, args={"apid": "FW_PACKET_HAND", "first": 0, "length": 1, "lastReturned": 0}))
    events += [NS(short=val.REPORTING_EVENT, args={"enabled": "DISABLED"}) for _ in range(reporting_events)]
    h = context([], events=events)
    samples = {val.SAMPLE: [sample(v) for v in values], val.REPORTING: [NS(value=v) for v in reporting]}
    h.window.channel = lambda short: samples.get(short, [])
    return h


def unverified(result):
    return len(result) > 3 and result[3]


def test_mismatch_rise():
    assert val.mismatch_rise(0)(count_record([4, 5]))[0]
    assert val.mismatch_rise(2)(count_record([4, 5, 7]))[0]
    for values in ([4, 4], [4, 6], [5]):  # the sentinel not counted, a mismatch too many, one sample
        result = val.mismatch_rise(0)(count_record(values))
        assert not result[0] and not unverified(result)
    result = val.mismatch_rise(0)(count_record([]))  # the window requires its sentinels, so no sample is a failure
    assert not result[0] and not unverified(result)
    assert val.rise(0) != val.rise(1) and "rises by 1 " in val.rise(0)


def test_sentinels_done_names_the_required_predicate():
    assert val.sentinels_done(3) == "event apidSequenceTester.ValidateDone(apid=FW_PACKET_LOG, first=0, length=1) count == 3"


def test_shared_steps():
    calls = []
    bench = NS(wait_samples=lambda short, n: calls.append((short, n)), action=lambda name: calls.append(name))
    lc.bracket(bench, 3)
    lc.link_rows(bench)
    assert calls == [("comQueue.comQueueDepth", 3), "link_counts"]
    assert names.reqs("ApidSequenceGenerator", "001 012") == ["REQ-ApidSequenceGenerator-001", "REQ-ApidSequenceGenerator-012"]


def test_first_sample_is_one():
    assert val.first_sample_is_one(count_record([1, 2]))[0]
    for values in ([0, 1], [2, 3], []):
        result = val.first_sample_is_one(count_record(values))
        assert not result[0] and not unverified(result)


def test_reporting_sample():
    judge = val.reporting_sample("DISABLED")
    assert judge(count_record([], reporting=["ENABLED", "DISABLED"], reporting_events=1))[0]
    for samples in (["DISABLED", "ENABLED"], []):  # the wrong last value; the event without a sample
        result = judge(count_record([], reporting=samples, reporting_events=1))
        assert not result[0] and not unverified(result)
    result = judge(count_record([], reporting=["DISABLED"]))  # no ReportingSet: the command did not run
    assert not result[0] and not unverified(result)
    assert "last ReportingEnabled sample of the window is DISABLED" in val.reporting("DISABLED")


def test_file_overlap_counts_only_the_named_apid():
    """The sentinels' ValidateDone events span the window; only those on FW_PACKET_FILE bound the overlap."""
    def done(apid, when):
        return NS(short=val.DONE_EVENT, fsw=when, args={"apid": apid})
    rows = [up_marker(0, 0, 20)] + [down(i, "FW_PACKET_FILE", i, when=50.0 + i) for i in range(1, 31)]
    events = [done("FW_PACKET_LOG", 10.0), done("FW_PACKET_FILE", 60.0), done("FW_PACKET_FILE", 62.0),
              done("FW_PACKET_LOG", 90.0)]
    h = context(rows, events=events)
    assert lc.file_packets_between(val.DONE_EVENT)(h)[0]  # every ValidateDone: the sentinels make it hold
    assert not lc.file_packets_between(val.DONE_EVENT, apid="FW_PACKET_FILE")(h)[0]  # 3 packets between 60 and 62
    assert lc.file_packets_between(val.DONE_EVENT, least=3, apid="FW_PACKET_FILE")(h)[0]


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


# ---- static checks of the two plans' test modules and planted faults (no bench, no record) ----

PLANS = ("apid_sequence_validator", "apid_sequence_generator")


def _plan(directory):
    from fth.plan import load_plan
    return load_plan(INT / directory / "plan.json")


def _sends(directory):
    """Test id -> [(command, arguments)] of every send() of the test module, in source order."""
    import ast
    sends = {}
    for path in sorted((INT / directory).glob("test_L*.py")):
        calls = [n for n in ast.walk(ast.parse(path.read_text())) if isinstance(n, ast.Call)
                 and getattr(n.func, "id", "") == "send"]
        sends[path.stem[5:].replace("_", "-")] = [
            (n.args[0].value, ast.literal_eval(n.args[1]) if len(n.args) > 1 else [])
            for n in sorted(calls, key=lambda n: (n.lineno, n.col_offset))]
    return sends


def test_command_args_reads_the_recorded_arguments():
    assert lc.command_args(NS(raw=' ["FW_PACKET_HAND", 105, 2]\n')) == ["FW_PACKET_HAND", 105, 2]
    assert lc.command_args(NS(raw="[]")) == []


def test_each_planted_fault_changes_one_send_of_its_test_and_no_other():
    """The test tool's own Faults.apply over every send of every test: a planted fault that changes nothing in the
    test it is drawn for (for one, a fault keyed on the marker command) fails here."""
    from fth.pytest_plugin import Faults
    seen = 0
    for directory in PLANS:
        plan, sends = _plan(directory), _sends(directory)
        for name, fault in plan.registry.planted_faults.items():
            for test_id, calls in sends.items():
                changed = [c for c in calls
                           if Faults(plan, {test_id: name}).apply(test_id, c[0], c[1]) != [(c[0], list(c[1]))]]
                assert len(changed) == (1 if test_id in fault.applies_to else 0), (directory, name, test_id, changed)
                seen += 1
    assert seen == 5 * 14 + 4 * 11


def test_no_planted_fault_is_keyed_on_the_marker_command_or_a_sentinel():
    from fth.pytest_plugin import Faults
    for directory in PLANS:
        plan = _plan(directory)
        marker = plan.marker_command
        for name, fault in plan.registry.planted_faults.items():
            for test_id in fault.applies_to:
                faults = Faults(plan, {test_id: name})
                assert faults.apply(test_id, marker, ["7"]) == [(marker, ["7"])]
                sentinel = (names.VALIDATE, [names.SENTINEL_APID, 0, 1])
                assert faults.apply(test_id, *sentinel) == [(sentinel[0], sentinel[1])], (name, test_id)


def test_every_window_of_every_plan_test_declares_a_check_beside_its_required_predicates():
    """A window with required predicates only is UNVERIFIED on every run."""
    import json
    for directory in PLANS:
        raw = json.loads((INT / directory / "plan.json").read_text())
        required = set(raw["std_complete"]) | {"STD"}
        for test in raw["tests"]:
            checks = test["checks"]
            windows = checks if isinstance(checks, dict) else {w["name"]: checks for w in test["windows"]}
            assert set(windows) == {w["name"] for w in test["windows"]}, (directory, test["id"])
            for window, declared in windows.items():
                judged = [c for c in declared if c not in required and "ValidateDone(apid=FW_PACKET_LOG, first=0, "
                          "length=1)" not in c]
                assert judged, (directory, test["id"], window)


def test_every_window_block_of_every_test_module_calls_check():
    """The same rule read from the test modules, which are what runs: each `with window(...)` block calls check()."""
    import ast
    blocks = 0
    for directory in PLANS:
        for path in sorted((INT / directory).glob("test_L*.py")):
            for node in ast.walk(ast.parse(path.read_text())):
                if isinstance(node, ast.With) and getattr(node.items[0].context_expr.func, "id", "") == "window":
                    calls = [n for n in ast.walk(node) if isinstance(n, ast.Call) and getattr(n.func, "id", "") == "check"]
                    assert calls, (path.name, node.lineno)
                    blocks += 1
    assert blocks == 18 + 13
