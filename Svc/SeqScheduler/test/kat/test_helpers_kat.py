"""Known-answer tests of the helper predicates of the SeqScheduler system tests.

Each helper of ../int/seqsched_common.py and ../int/planted_faults.py is given a small hand-made
record on which it must hold and one on which it must not. The rows are hand-made; the record, its
windows and the helper context are the tool's own (fth.replay.Record and Window, fth.engine.HelperContext),
so a helper is judged on the rows the tool would hand it. Run: `pytest Svc/SeqScheduler/test/kat`.
"""
import json
import sys
from pathlib import Path
from types import SimpleNamespace

import pytest

sys.path.insert(0, str(Path(__file__).resolve().parent.parent / "int"))

import seqsched_common as sc  # noqa: E402
from fth.registry import load_helpers_module  # noqa: E402
from fth.engine import HelperContext  # noqa: E402
from fth.replay import ChannelRow, CommandRow, EventRow, Record, Window  # noqa: E402

HELPERS = load_helpers_module(
    Path(__file__).resolve().parent.parent / "int" / "planted_faults.py"
).helpers
NO_OP_OPCODE = 0x1000000  # CdhCore.cmdDisp.CMD_NO_OP
MARK_OPCODE = 0x1000001  # CdhCore.cmdDisp.CMD_NO_OP_STRING

T0 = 1000.0  # FSW time of the opening marker
WS, SC_TIME = 2, 3


class Rec:
    """Builds a record of one start (epoch 0) and helper contexts over it."""

    def __init__(self):
        self.events, self.channels, self.commands, self.evidence = [], [], [], {}

    def ev(self, short, fsw, text="", base=WS, epoch=0, **args):
        row = EventRow(
            len(self.events) + 1,
            fsw,
            epoch,
            fsw,
            "Ref." + short,
            short,
            0,
            "ACTIVITY_HI",
            text,
            args,
            {},
            base,
        )
        self.events.append(row)
        return row

    def ch(self, short, fsw, value, base=WS, epoch=0):
        row = ChannelRow(
            len(self.channels) + 1,
            fsw,
            epoch,
            fsw,
            "Ref." + short,
            short,
            0,
            value,
            value,
            base,
        )
        self.channels.append(row)
        return row

    def cmd(self, short, opcode, args=(), raw=""):
        if (
            short.endswith(".SET_ROW") and len(args) == 4 and not raw
        ):  # the text of a real command row
            raw = str(
                [
                    args[0],
                    {
                        "timeBase": "TB_WORKSTATION_TIME",
                        "timeContext": args[1],
                        "seconds": args[2],
                        "useconds": args[3],
                    },
                    "ABSOLUTE",
                    "short.bin",
                    "WAIT_FOR_RUNNING",
                ]
            )
        row = CommandRow(
            len(self.commands) + 1,
            "",
            "Ref." + short,
            short,
            opcode,
            list(args),
            raw,
            "OpCodeCompleted",
        )
        self.commands.append(row)
        return row

    def mark(self, marker, fsw):
        self.cmd("cmdDisp.CMD_NO_OP_STRING", MARK_OPCODE, raw=f"['{marker}']")
        return self.ev("cmdDisp.NoOpStringReceived", fsw, id=marker)

    def record(self):
        return Record(
            Path("kat"),
            self.events,
            self.channels,
            self.commands,
            marker_event="cmdDisp.NoOpStringReceived",
            marker_command="cmdDisp.CMD_NO_OP_STRING",
            evidence=[
                {"test": "KAT", "action": action, "data": row}
                for action, rows in self.evidence.items()
                for row in rows
            ],
        )

    def win(self, start, end):
        """The fth.replay.Window between two marker events, sliced by the tool as it slices a record."""
        w = Window(self.record(), start.args["id"], end.args["id"])
        # on a record whose dispatcher logs the dispatch first, the tool opens the window on the marker's dispatch row
        assert w.ok and w.end_marker is end and start in w.ev[:2]
        return w

    def ctx(self, window, **windows):
        record = self.record()
        test = SimpleNamespace(id="KAT")
        return HelperContext(record, None, test, window, dict(windows) or {"W": window})


def simple(build=None, evidence=None):
    """A window T0 .. T0+60 with what `build` adds between the markers."""
    rec = Rec()
    start = rec.mark(100, T0)
    if build:
        build(rec)
    end = rec.mark(101, T0 + 60)
    rec.evidence.update(evidence or {})
    return rec.ctx(rec.win(start, end))


def holds(result):
    return bool(result[0])


def row_set(rec, row, seconds, fsw):
    rec.ev(
        "seqSched.RowSet",
        fsw,
        f"Row {row} set: {{'timeBase': 'TB_WORKSTATION_TIME', 'seconds': {seconds}}}",
        row=row,
    )


def test_fresh_times():
    class Bench:
        dry_run, replay_record = False, None

        def __init__(self, test_id):
            self.test_id, self.rows = test_id, []

        def action(self, name):
            return self.rows[-1:]

    def window(bench, ages, limit=1.0, before=()):
        """Readings `before` the window opens, then one window that takes a reading of each age in `ages`."""

        def take(age):
            bench.rows.append(
                None if age is None else {"age_s": age, "sec": 7, "usec": 0}
            )
            try:
                sc.fsw_now(bench)
            except RuntimeError:
                pass

        for age in before:
            take(age)
        judge = sc.fresh_times() if limit is None else sc.fresh_times(limit)
        for age in ages:
            take(age)
        return judge(simple(evidence={"fsw_now": list(bench.rows)}))

    assert holds(window(Bench("T-1"), [0.4, 1.0]))
    assert not holds(window(Bench("T-2"), [0.4, 1.5]))
    assert not holds(window(Bench("T-3"), []))  # no reading of its own
    assert not holds(window(Bench("T-4"), [0.4, None]))  # a failed reading
    assert holds(window(Bench("T-5"), [1.6, 4.0], limit=4.0))
    assert holds(
        window(Bench("T-5c"), [0.4, 2.0], limit=None)
    )  # the limit of the plan's windows: 2 s
    assert not holds(window(Bench("T-5d"), [0.4, 2.01], limit=None))
    assert not holds(window(Bench("T-5b"), [1.6, 4.1], limit=4.0))
    # two windows of one test: each judges its own readings, by position, whatever their times
    two = Bench("T-6")
    assert holds(window(two, [0.2, 0.3]))
    assert not holds(window(two, [1.5]))
    assert holds(window(two, [0.9]))
    # another test's stale readings earlier in the process are not this test's
    assert holds(window(Bench("T-7"), [0.5]))
    # a reading of the test taken before the window opened, which no window judged
    assert not holds(window(Bench("T-8"), [0.5], before=[0.1]))


def test_fsw_now_raises_on_a_failed_reading():
    class Bench:
        test_id = "T-0"

        def __init__(self, rows, dry_run=False, replay_record=None):
            self.rows, self.dry_run, self.replay_record = rows, dry_run, replay_record

        def action(self, name):
            return self.rows

    assert sc.fsw_now(Bench([{"sec": 7, "usec": 0, "age_s": 0.1}])) == 7
    assert sc.fsw_now(Bench([], dry_run=True)) == 0
    # A replay is a dry run of the bench that has the recorded readings: they are used, and a failed one raises
    assert (
        sc.fsw_now(
            Bench(
                [{"sec": 7, "usec": 0, "age_s": 0.1}],
                dry_run=True,
                replay_record="record",
            )
        )
        == 7
    )
    with pytest.raises(RuntimeError):
        sc.fsw_now(Bench([None], dry_run=True, replay_record="record"))
    for rows in ([], [None], [{"sec": 7}, None]):
        with pytest.raises(RuntimeError):
            sc.fsw_now(Bench(rows))


def test_sequencers_idle():
    def before(ended):
        rec = Rec()
        rec.ev("schedSeq.CS_SequenceLoaded", T0 - 20)
        if ended:
            rec.ev("schedSeq.CS_SequenceComplete", T0 - 10)
        start = rec.mark(100, T0)
        return rec.ctx(rec.win(start, rec.mark(101, T0 + 60)))

    assert holds(sc.sequencers_idle(before(True)))
    assert not holds(sc.sequencers_idle(before(False)))


def test_plan_params():
    def with_set(raw):
        rec = Rec()
        rec.cmd("seqSched.LATE_TOLERANCE_SEC_PRM_SET", 5, raw=raw)
        start = rec.mark(100, T0)
        rec.cmd("cmdDisp.CMD_NO_OP_STRING", 1, [100])
        ctx = rec.ctx(rec.win(start, rec.mark(101, T0 + 60)))
        ctx.window.cmds = rec.commands[1:]
        return ctx

    assert holds(sc.plan_params(with_set("['2']")))
    assert holds(sc.plan_params(with_set("[2]")))
    assert not holds(
        sc.plan_params(with_set("['1']"))
    )  # the default before the ruling of 2026-12-08
    assert not holds(sc.plan_params(with_set("['5']")))
    assert not holds(
        sc.plan_params(with_set("['20']"))
    )  # holds the plan value as a substring only
    assert not holds(sc.plan_params(with_set("['2', '2']")))
    assert not holds(sc.plan_params(with_set("not a list")))
    assert holds(
        sc.plan_params(simple())
    )  # no parameter command before the window: the start-up values stand


def test_run_not_before_row_time():
    def case(run, commanded=1010, reported=1010):
        def build(rec):
            rec.cmd("seqSched.SET_ROW", 7, [0, 0, commanded, 0])
            row_set(rec, 0, reported, T0 + 1)
            rec.ev("seqSched.SeqRun", run, row=0)

        return simple(build)

    assert holds(sc.run_not_before_row_time(0)(case(1010.2)))
    assert not holds(sc.run_not_before_row_time(0)(case(1009.2)))  # run early
    assert not holds(
        sc.run_not_before_row_time(0)(case(1010.2, reported=1005))
    )  # RowSet reports another time
    assert not holds(
        sc.run_not_before_row_time(0)(case(1007.0, commanded=1010, reported=1005))
    )
    assert not holds(sc.run_not_before_row_time(1)(case(1010.2)))  # no such row


def test_run_not_before_delay():
    def case(run, start=({"start": 990.0},)):
        def build(rec):
            row_set(rec, 0, 30, T0 + 1)
            rec.ev("seqSched.SeqRun", run, row=0)

        return simple(build, {"ref_start": list(start)})

    assert holds(sc.run_not_before_delay(0)(case(1020.5)))
    assert not holds(sc.run_not_before_delay(0)(case(1019.5)))
    assert not holds(sc.run_not_before_delay(0)(case(1020.5, start=())))


def test_command_time_and_run_after():
    def case(run):
        def build(rec):
            rec.cmd("seqSched.SET_ROW", 0x10000A04)
            rec.ev(
                "cmdDisp.OpCodeDispatched",
                T0 + 2,
                "Opcode 0x10000a04 dispatched to port 0",
            )
            rec.ev("seqSched.SeqRun", run, row=0)

        return simple(build)

    assert sc.command_time(case(T0 + 10), "seqSched.SET_ROW") == T0 + 2
    assert sc.command_time(case(T0 + 10), "seqSched.SET_ROW", 1) is None

    def prefix(
        rec,
    ):  # an opcode that is the leading digits of another's is not that command
        rec.cmd("seqSched.SET_ROW", 0x10000A0)
        rec.ev(
            "cmdDisp.OpCodeDispatched", T0 + 2, "Opcode 0x10000a04 dispatched to port 0"
        )

    assert sc.command_time(simple(prefix), "seqSched.SET_ROW") is None
    assert holds(sc.run_after(0, "seqSched.SET_ROW", 8, 12)(case(T0 + 12)))
    assert not holds(sc.run_after(0, "seqSched.SET_ROW", 8, 12)(case(T0 + 9)))
    assert not holds(sc.run_after(0, "seqSched.SET_ROW", 8, 12)(case(T0 + 15)))
    assert not holds(sc.run_after(0, "seqSched.LOAD_TABLE", 8, 12)(case(T0 + 12)))


def test_version_strings_match(tmp_path, monkeypatch):
    def manifest(*describe):
        path = tmp_path / "manifest.json"
        path.write_text(json.dumps({"repos": [{"describe": d} for d in describe]}))
        monkeypatch.setenv("FTH_MANIFEST", str(path))

    def case(text, wanted=({"describe": ["608087211"]},)):
        return simple(
            lambda rec: rec.ev("version.FrameworkVersion", T0 + 1, text),
            {"manifest_versions": list(wanted)},
        )

    manifest("608087211")
    assert holds(sc.version_strings_match(case("Framework Version: [608087211]")))
    assert not holds(sc.version_strings_match(case("Framework Version: [bogus]")))
    assert not holds(
        sc.version_strings_match(case("Framework Version: [v4.0.0-12-g608087211]"))
    )  # not the whole string
    assert not holds(
        sc.version_strings_match(case("Framework Version: 608087211"))
    )  # no version named
    assert not holds(
        sc.version_strings_match(
            case("Framework Version: [608087211]", wanted=[{"describe": []}])
        )
    )
    assert not holds(
        sc.version_strings_match(case("Framework Version: [608087211]", wanted=[]))
    )
    assert not holds(
        sc.version_strings_match(
            simple(evidence={"manifest_versions": [{"describe": ["608087211"]}]})
        )
    )
    # the record judged against another manifest than the one of its live run
    manifest("736179b67")
    assert not holds(sc.version_strings_match(case("Framework Version: [608087211]")))
    assert not holds(sc.version_strings_match(case("Framework Version: [736179b67]")))
    # a harness the manifest declares a test tool only is not looked for in the image; one compiled in is
    tool = {
        "repos": [
            {"name": "uut", "describe": "608087211"},
            {"name": "harness", "describe": "v0.1.28"},
        ]
    }
    assert sc.describes_in_image(tool) == {"608087211", "v0.1.28"}
    assert sc.describes_in_image({**tool, "harness_in_image": False}) == {"608087211"}
    assert sc.describes_in_image({**tool, "harness_in_image": True}) == {
        "608087211",
        "v0.1.28",
    }
    # no manifest in hand
    monkeypatch.delenv("FTH_MANIFEST")
    assert not holds(sc.version_strings_match(case("Framework Version: [608087211]")))


def test_one_clock():
    def case(start, end):
        ctx = simple()
        ctx.window.start_marker.recv, ctx.window.end_marker.recv = start, end
        return ctx

    assert holds(sc.one_clock(case(T0 + 0.01, T0 + 62.0)))
    assert not holds(sc.one_clock(case(T0 + 0.01, T0 + 62.1)))
    assert not holds(
        sc.one_clock(case(T0 - 3600, T0 + 60 - 3600))
    )  # the bench an hour behind
    assert not holds(
        sc.one_clock(case(None, T0 + 60))
    )  # a marker without a receive time


def test_no_start_up():
    assert holds(sc.no_start_up(simple()))
    assert not holds(
        sc.no_start_up(simple(lambda rec: rec.ev("prmDb.PrmFileLoadComplete", T0 + 5)))
    )


def span(inside_base=SC_TIME, outside_base=WS, missing=None, inside_fsw=T0 + 20):
    """Override span T0+10 .. T0+30 with one record of each of the five instances inside it."""

    def build(rec):
        rec.ch("seqSched.NextTimeDue", T0 + 5, 0, outside_base)
        rec.ev("timeBaseSetter.TimeBaseSet", T0 + 10, base=SC_TIME)
        for name in sc.FIVE:
            if name != missing:
                rec.ch(name + ".Sample", inside_fsw, 0, inside_base)
        rec.ev("timeBaseSetter.TimeBaseCleared", T0 + 30)
        rec.ch("seqSched.NextTimeDue", T0 + 35, 0, outside_base)

    return simple(build)


def test_span_receive():
    def case(offsets):
        def build(rec):
            rec.ev("seqSched.RowSet", T0 + 5).recv = (
                T0 + 9.0
            )  # outside the span: not judged
            for i, offset in enumerate(offsets):
                rec.ev("seqSched.RowSet", T0 + 20 + i, base=SC_TIME).recv = (
                    None if offset is None else T0 + 20 + i + offset
                )

        return simple(build)

    assert holds(sc.span_receive(case([0.01, 1.9, -1.9])))
    assert holds(sc.span_receive(case([2.0])))  # at the limit
    assert not holds(
        sc.span_receive(case([0.01, 2.1]))
    )  # seconds 2.1 s behind the receive time
    assert not holds(sc.span_receive(case([0.01, -2.1])))
    assert not holds(sc.span_receive(case([])))  # no event in the span
    assert not holds(sc.span_receive(case([None])))  # nothing to judge
    # an event the recorder did not stamp is a bench condition, judged by span_stamped
    assert holds(sc.span_receive(case([0.01, None])))
    assert holds(sc.span_stamped(case([0.01, 2.5])))
    assert not holds(sc.span_stamped(case([0.01, None])))
    assert not holds(sc.span_stamped(case([])))
    assert len(sc.span_events(case([0.01, None]))) == 2


def test_enables_while_running():
    def case(sets, run=T0 + 10, done=T0 + 40):
        def build(rec):
            if run is not None:
                rec.ev("seqSched.SeqRun", run, row=0)
            for fsw in sets:
                rec.ev("seqSched.EnabledSet", fsw)
            if done is not None:
                rec.ev("seqSched.SeqCompleted", done, row=0)
            rec.ev(
                "seqSched.SeqRun", T0 + 5, row=3
            )  # another row's run is not the bound

        return simple(build)

    assert holds(sc.enables_while_running(0)(case([T0 + 20, T0 + 22])))
    assert holds(sc.enables_while_running(0)(case([T0 + 10.001, T0 + 39.999])))
    assert not holds(
        sc.enables_while_running(0)(case([T0 + 9, T0 + 22]))
    )  # disabled before long.bin ran
    assert not holds(
        sc.enables_while_running(0)(case([T0 + 20, T0 + 41]))
    )  # enabled after it completed
    assert not holds(
        sc.enables_while_running(0)(case([T0 + 20, T0 + 40]))
    )  # at the completion: not inside
    assert not holds(sc.enables_while_running(0)(case([])))
    assert not holds(sc.enables_while_running(0)(case([T0 + 20], run=None)))
    assert not holds(sc.enables_while_running(0)(case([T0 + 20], done=None)))


def test_override_span_helpers():
    assert holds(sc.span_has_records(span()))
    assert not holds(sc.span_has_records(span(missing="health")))
    assert not holds(sc.span_has_records(simple()))
    assert holds(sc.span_base(span()))
    assert not holds(sc.span_base(span(inside_base=WS)))
    assert not holds(sc.span_base(span(outside_base=SC_TIME)))
    assert not holds(sc.span_base(simple()))
    assert holds(sc.span_seconds(span()))
    assert not holds(
        sc.span_seconds(span(inside_fsw=T0 + 50))
    )  # seconds altered: later than the records after
    assert not holds(
        sc.span_seconds(span(inside_fsw=T0 + 2))
    )  # earlier than the records before
    assert not holds(sc.span_seconds(simple()))
    # missing evidence: a span with no record of the other base before it, inside it, after it
    for gone in ("before", "inside", "after"):
        ctx = span()
        lo, hi = sc.override_span(ctx)
        keep = {
            "before": lambda r: not (r.fsw < lo and r.base != SC_TIME),
            "inside": lambda r: r.base != SC_TIME,
            "after": lambda r: not (r.fsw > hi and r.base != SC_TIME),
        }[gone]
        for (
            r
        ) in (
            ctx.window.ev
        ):  # the two events that bound the span stay, in the other base
            if r.short.startswith("timeBaseSetter.") and gone == "inside":
                r.base = WS
        ctx.window.ev = [
            r for r in ctx.window.ev if keep(r) or r.short.startswith("timeBaseSetter.")
        ]
        ctx.window.ch = [r for r in ctx.window.ch if keep(r)]
        assert not holds(sc.span_seconds(ctx)), gone


def test_second_set_base():
    def case(base):
        def build(rec):
            rec.ev("timeBaseSetter.TimeBaseSet", T0 + 10)
            rec.ev("timeBaseSetter.TimeBaseSet", T0 + 20, base=base)

        return simple(build)

    assert holds(sc.second_set_base(case(SC_TIME)))
    assert not holds(sc.second_set_base(case(WS)))
    assert not holds(
        sc.second_set_base(
            simple(
                lambda rec: rec.ev("timeBaseSetter.TimeBaseSet", T0 + 10, base=SC_TIME)
            )
        )
    )


def two_windows(build1=None, build2=None, evidence=None, names=("W1", "W2")):
    rec = Rec()
    s1 = rec.mark(100, T0)
    if build1:
        build1(rec)
    e1 = rec.mark(101, T0 + 40)
    s2 = rec.mark(102, T0 + 41)
    if build2:
        build2(rec)
    e2 = rec.mark(103, T0 + 100)
    rec.evidence.update(evidence or {})
    w1, w2 = rec.win(s1, e1), rec.win(s2, e2)
    return rec.ctx(w2, **{names[0]: w1, names[1]: w2})


def test_row1_after_its_set_row():
    def case(run, rows=((0, T0 + 11), (1, T0 + 30))):
        def build1(rec):
            for row, seconds in rows:
                rec.cmd("seqSched.SET_ROW", 0xA04, [row, 0, seconds, 0])

        return two_windows(build1, lambda rec: rec.ev("seqSched.SeqRun", run, row=1))

    assert holds(sc.row1_after_its_set_row(case(T0 + 30.3)))
    assert holds(
        sc.row1_after_its_set_row(case(T0 + 30))
    )  # at the row time: the lower limit
    assert holds(sc.row1_after_its_set_row(case(T0 + 33)))  # 3 s after: the upper limit
    assert not holds(sc.row1_after_its_set_row(case(T0 + 29.999)))
    assert not holds(sc.row1_after_its_set_row(case(T0 + 33.001)))
    assert not holds(
        sc.row1_after_its_set_row(case(T0 + 11.3))
    )  # judged on row 1's command, not row 0's
    assert not holds(
        sc.row1_after_its_set_row(case(T0 + 30.3, rows=((0, T0 + 11),)))
    )  # no SET_ROW of row 1
    assert not holds(sc.row1_after_its_set_row(two_windows()))


def due(seconds):
    return f"{{'timeBase': 'TB_WORKSTATION_TIME', 'seconds': {seconds}, 'useconds': 0}}"


def test_due_seconds():
    assert sc.due_seconds(SimpleNamespace(raw=due(1234))) == 1234
    assert sc.due_seconds(SimpleNamespace(raw="none")) is None


def test_elapsed_helpers():
    sample = {
        "value": due(1000000 - 30 + 1050),
        "sec": 1050,
        "usec": 0,
    }  # elapsed 30 s at FSW 1050
    assert sc.elapsed_evidence(simple(evidence={"next_due": [sample]})) == (30, 1050.0)
    assert sc.elapsed_evidence(simple()) is None
    assert holds(
        sc.elapsed_since_ref_start(
            simple(evidence={"next_due": [sample], "ref_start": [{"start": 1019.0}]})
        )
    )
    assert not holds(
        sc.elapsed_since_ref_start(
            simple(evidence={"next_due": [sample], "ref_start": [{"start": 1010.0}]})
        )
    )
    assert not holds(
        sc.elapsed_since_ref_start(simple(evidence={"next_due": [sample]}))
    )

    def with_set(fsw):
        return simple(
            lambda rec: rec.ev(
                "timeBaseSetter.TimeBaseSet", fsw, timeBase="TB_SC_TIME"
            ),
            {"next_due": [sample]},
        )

    assert holds(sc.first_set_recorded("TB_SC_TIME")(with_set(1020.0)))
    assert not holds(sc.first_set_recorded("TB_PROC_TIME")(with_set(1020.0)))
    assert holds(sc.elapsed_since_first_set("TB_SC_TIME")(with_set(1021.0)))
    assert not holds(sc.elapsed_since_first_set("TB_SC_TIME")(with_set(1040.0)))
    assert not holds(sc.elapsed_since_first_set("TB_PROC_TIME")(with_set(1021.0)))


def test_not_restarted():
    def case(boot):
        return simple(
            lambda rec: rec.ev("prmDb.PrmFileLoadComplete", boot),
            {"ref_start": [{"start": 990.0}]},
        )

    assert holds(sc.not_restarted(case(991.0)))
    assert not holds(sc.not_restarted(case(1005.0)))
    assert not holds(sc.not_restarted(simple()))


def test_due_samples():
    def case(seconds, times=(2, 4, 6, 8)):
        def build(rec):
            row_set(rec, 0, 5000, T0 + 1)
            for t, s in zip(times, seconds):
                rec.ch("seqSched.NextTimeDue", T0 + t, due(s))

        return simple(build)

    assert holds(sc.enough_due_samples(case([5000] * 4)))
    assert not holds(sc.enough_due_samples(case([5000] * 2)))
    assert not holds(sc.enough_due_samples(case([5000] * 3, times=(2, 3, 4))))
    assert holds(sc.due_steady(case([5000, 5001, 5000, 5000])))
    assert not holds(sc.due_steady(case([5000, 5001, 5002, 5003])))
    assert not holds(sc.due_steady(simple()))


def test_due_steady_across_report():
    def case(after):
        def build2(rec):
            rec.ev("timeBaseSetter.TimeBaseSet", T0 + 50)
            rec.ch("seqSched.NextTimeDue", T0 + 55, due(after))

        return two_windows(
            lambda rec: rec.ch("seqSched.NextTimeDue", T0 + 5, due(7000)), build2
        )

    assert holds(sc.due_steady_across_report(case(7001)))
    assert not holds(sc.due_steady_across_report(case(7010)))
    assert not holds(sc.due_steady_across_report(two_windows()))


def test_run_after_w1_sample():
    def case(run):
        rec = Rec()
        s = rec.mark(100, T0)
        rec.ev("seqSched.SeqRun", run, row=0)
        e = rec.mark(101, T0 + 60)
        rec.evidence["next_due"] = [{"value": due(2000), "sec": 1005, "usec": 0}]
        w = rec.win(s, e)
        return rec.ctx(w, W1=w, W3=w)

    assert holds(sc.run_after_w1_sample(10, 20)(case(1020.0)))
    assert not holds(sc.run_after_w1_sample(10, 20)(case(1030.0)))
    assert not holds(sc.run_after_w1_sample(10, 20)(case(1010.0)))
    assert holds(sc.run_after_w1_sample(10, 20)(case(1015.0)))  # at the lower limit
    assert holds(sc.run_after_w1_sample(10, 20)(case(1025.0)))  # at the upper limit
    assert not holds(sc.run_after_w1_sample(10, 20)(case(1014.999)))
    assert not holds(sc.run_after_w1_sample(10, 20)(case(1025.001)))
    no_sample = case(1020.0)
    no_sample.evidence = lambda action: []
    assert not holds(
        sc.run_after_w1_sample(10, 20)(no_sample)
    )  # no NextTimeDue sample read in W1
    w = simple()
    w.evidence = lambda action: [{"value": due(2000), "sec": 1005, "usec": 0}]
    w.windows = {"W1": w.window, "W3": w.window}
    assert not holds(sc.run_after_w1_sample(10, 20)(w))  # no run of row 0 in W3


def test_last_before_marker():
    def case(value):
        def build(rec):
            rec.ch("seqSched.RowsWaiting", T0 + 5, value)
            rec.mark(150, T0 + 10)
            rec.ch("seqSched.RowsWaiting", T0 + 15, 9)

        return simple(build)

    assert holds(sc.last_before_marker("seqSched.RowsWaiting", 150, 1)(case(1)))
    assert not holds(sc.last_before_marker("seqSched.RowsWaiting", 150, 1)(case(0)))
    assert not holds(sc.last_before_marker("seqSched.RowsWaiting", 151, 1)(case(1)))


def test_active_row_is():
    def case(reported=T0 + 30, name="short.bin", sets=((1, T0 + 30),), report_row=1):
        def build(rec):
            for row, seconds in sets:
                rec.cmd("seqSched.SET_ROW", 1, [row, 0, int(seconds), 0])
            rec.ev(
                "seqSched.ActiveRow",
                T0 + 12,
                row=report_row,
                fileName=name,
                timeDue=f"{{'timeBase': 'TB_WORKSTATION_TIME', 'timeContext': 0, 'seconds': {int(reported)}, 'useconds': 0}}",
            )

        return simple(build)

    judge = sc.active_row_is("seqSched", 1, "short.bin")
    assert holds(judge(case()))
    assert not holds(judge(case(reported=T0 + 31)))  # another time
    assert not holds(judge(case(name="long.bin")))  # another file
    assert not holds(judge(case(report_row=0)))  # no report of row 1
    assert not holds(judge(case(sets=((0, T0 + 30),))))  # no SET_ROW of row 1
    assert holds(
        judge(case(sets=((1, T0 + 5), (0, T0 + 9), (1, T0 + 30))))
    )  # the last SET_ROW of the row counts
    assert not holds(judge(case(sets=((1, T0 + 30), (1, T0 + 5)))))
    assert not holds(
        sc.active_row_is("seqSchedB", 1, "short.bin")(case())
    )  # the other instance


def test_query_row_is():
    def case(
        reported=T0 + 16,
        name="short.bin",
        sets=((3, T0 + 16),),
        positions=(0,),
        reporter="seqQueryB",
    ):
        def build(rec):
            for row, seconds in sets:
                rec.cmd("seqSchedB.SET_ROW", 1, [row, 0, int(seconds), 0])
            for position in positions:
                rec.ev(
                    f"{reporter}.UpcomingRow",
                    T0 + 12,
                    position=position,
                    timeBase="TB_WORKSTATION_TIME",
                    seconds=int(reported),
                    fileName=name,
                )
            rec.ev(
                f"{reporter}.UpcomingRow",
                T0 + 40,
                position=0,
                timeBase="TB_WORKSTATION_TIME",
                seconds=4102444800,
                fileName="short2.bin",
            )

        return simple(build)

    judge = sc.query_row_is("seqQueryB", "seqSchedB", 0, 3, "short.bin")
    assert holds(
        judge(case())
    )  # the first report of position 0 counts, not the later one
    assert not holds(judge(case(reported=T0 + 17)))  # another time
    assert not holds(judge(case(name="long.bin")))  # another file
    assert not holds(
        judge(case(positions=(1,)))
    )  # the first report of position 0 is then the year-2100 row
    assert not holds(judge(case(sets=((1, T0 + 16),))))  # no SET_ROW of row 3
    assert holds(
        judge(case(sets=((3, T0 + 5), (1, T0 + 9), (3, T0 + 16))))
    )  # the last SET_ROW of the row counts
    assert not holds(judge(case(reporter="seqQuery")))  # the other reporter
    assert not holds(
        sc.query_row_is("seqQueryB", "seqSched", 0, 3, "short.bin")(case())
    )  # the other scheduler


def test_run_gap():
    def case(second):
        def build(rec):
            rec.ev("seqSched.SeqRun", T0 + 10, row=0)
            rec.ev("seqSched.SeqRun", second, row=1)

        return simple(build)

    assert holds(sc.run_gap(0, 1, 5)(case(T0 + 16)))
    assert not holds(sc.run_gap(0, 1, 5)(case(T0 + 12)))
    assert not holds(sc.run_gap(0, 2, 5)(case(T0 + 16)))


def test_sample_while_running():
    def case(waiting, running, at=T0 + 15, apart=0.0):
        def build(rec):
            rec.ev("seqSched.SeqRun", T0 + 10, row=2)
            rec.ch("seqSched.RowsWaiting", at, waiting)
            rec.ch("seqSched.RunningRow", at + apart, running)
            rec.ev("seqSched.SeqCompleted", T0 + 20, row=2)

        return simple(build)

    assert holds(sc.sample_while_running(2, 1)(case(1, 2)))
    assert not holds(sc.sample_while_running(2, 1)(case(0, 2)))
    assert not holds(sc.sample_while_running(2, 1)(case(1, 3)))
    assert not holds(sc.sample_while_running(2, 1)(case(1, 2, at=T0 + 25)))
    # The two channels of one tick are microseconds apart; those of two ticks are not paired
    assert holds(sc.sample_while_running(2, 1)(case(1, 2, apart=0.000004)))
    assert not holds(sc.sample_while_running(2, 1)(case(1, 2, apart=1.0)))
    assert holds(
        sc.sample_while_running(2, 1)(case(1, 2, apart=0.499))
    )  # just inside the pairing limit
    assert not holds(
        sc.sample_while_running(2, 1)(case(1, 2, apart=0.5))
    )  # at it: not paired
    assert not holds(
        sc.sample_while_running(2, 1)(case(1, 2, at=T0 + 10))
    )  # at the run: not inside the span
    assert not holds(
        sc.sample_while_running(2, 1)(case(1, 2, at=T0 + 20))
    )  # at the completion
    assert not holds(sc.sample_while_running(2, 1)(simple()))  # no run, no completion
    only_run = simple(
        lambda rec: (
            rec.ev("seqSched.SeqRun", T0 + 10, row=2),
            rec.ch("seqSched.RowsWaiting", T0 + 15, 1),
            rec.ch("seqSched.RunningRow", T0 + 15, 2),
        )
    )
    assert not holds(
        sc.sample_while_running(2, 1)(only_run)
    )  # no completion in the window


def test_samples_b():
    def case(n):
        return simple(
            lambda rec: [rec.ch(sc.SAMPLE_B, T0 + 1 + i, due(1)) for i in range(n)]
        )

    assert holds(sc.samples_b(case(2)))
    assert not holds(sc.samples_b(case(1)))
    # judged live in the first window, a later window is not recorded yet: only the helper's own window counts
    rec = Rec()
    start = rec.mark(100, T0)
    for i in range(2):
        rec.ch(sc.SAMPLE_B, T0 + 1 + i, due(1))
    w = rec.win(start, rec.mark(101, T0 + 40))
    later = rec.win(rec.mark(102, T0 + 41), rec.mark(103, T0 + 42))
    assert holds(sc.samples_b(rec.ctx(w, W=w, C=later)))
    assert not holds(sc.samples_b(rec.ctx(later, W=w, C=later)))


def test_first_set_before_test():
    def case(fsw):
        rec = Rec()
        if fsw < T0:
            rec.ev("timeBaseSetter.TimeBaseSet", fsw, timeBase="TB_SC_TIME")
        start = rec.mark(100, T0)
        if fsw >= T0:
            rec.ev("timeBaseSetter.TimeBaseSet", fsw, timeBase="TB_SC_TIME")
        return rec.ctx(rec.win(start, rec.mark(101, T0 + 60)))

    assert holds(sc.first_set_before_test("TB_SC_TIME")(case(T0 - 5)))
    assert not holds(sc.first_set_before_test("TB_SC_TIME")(case(T0 + 5)))
    assert not holds(sc.first_set_before_test("TB_PROC_TIME")(case(T0 - 5)))


def test_override_cleared_before_test():
    def case(*before, inside=()):
        rec = Rec()
        for n, name in enumerate(before):
            rec.ev("timeBaseSetter." + name, T0 - 20 + n, timeBase="TB_SC_TIME")
        start = rec.mark(100, T0)
        for n, name in enumerate(inside):
            rec.ev("timeBaseSetter." + name, T0 + 5 + n, timeBase="TB_SC_TIME")
        return rec.ctx(rec.win(start, rec.mark(101, T0 + 60)))

    assert holds(sc.override_cleared_before_test(case("TimeBaseSet", "TimeBaseCleared")))
    assert not holds(sc.override_cleared_before_test(case("TimeBaseSet")))  # left set
    assert not holds(sc.override_cleared_before_test(case("TimeBaseSet", "TimeBaseCleared", "TimeBaseSet")))
    assert not holds(sc.override_cleared_before_test(case()))  # never set
    assert not holds(sc.override_cleared_before_test(case("TimeBaseSet", inside=("TimeBaseCleared",))))
    assert holds(sc.override_cleared_before_test(case("TimeBaseSet", "TimeBaseCleared", inside=("TimeBaseSet",))))


def test_up_at_marker():
    assert holds(
        sc.up_at_marker(30)(simple(evidence={"ref_start": [{"start": T0 - 31}]}))
    )
    assert not holds(
        sc.up_at_marker(30)(simple(evidence={"ref_start": [{"start": T0 - 29}]}))
    )
    assert not holds(sc.up_at_marker(30)(simple()))


def test_run_after_restart():
    def case(run, starts):
        return simple(
            lambda rec: rec.ev("seqSched.SeqRun", run, row=0), {"ref_start": starts}
        )

    two = [{"start": 900.0}, {"start": 1010.0}]
    assert holds(sc.run_after_restart(0, 8, 12)(case(1020.0, two)))
    assert not holds(sc.run_after_restart(0, 8, 12)(case(1030.0, two)))
    assert not holds(sc.run_after_restart(0, 8, 12)(case(1020.0, two[:1])))
    # a start recorded by a later window is not the restart of this check: the second row stays the one judged
    assert holds(
        sc.run_after_restart(0, 8, 12)(case(1020.0, two + [{"start": 1500.0}]))
    )


def test_loads_around_run():
    def case(second_load):
        def build(rec):
            rec.ev("seqSched.TableLoaded", T0 + 2)
            rec.ev("seqSched.SeqRun", T0 + 10, row=0)
            rec.ev("seqSched.TableLoaded", second_load)
            rec.ev("schedSeq.CS_SequenceComplete", T0 + 30, fileName="long.bin")

        return simple(build)

    assert holds(sc.loads_around_run(case(T0 + 20)))
    assert not holds(sc.loads_around_run(case(T0 + 5)))  # loaded before the run
    assert not holds(
        sc.loads_around_run(case(T0 + 35))
    )  # loaded after the sequence ended
    assert not holds(sc.loads_around_run(case(T0 + 10)))  # at the run: not after it
    assert not holds(
        sc.loads_around_run(case(T0 + 30))
    )  # at the end of the sequence: not before it
    assert holds(sc.loads_around_run(case(T0 + 10.001)))
    assert holds(sc.loads_around_run(case(T0 + 29.999)))

    def missing(what):
        def build(rec):
            rec.ev("seqSched.TableLoaded", T0 + 2)
            if what != "run":
                rec.ev("seqSched.SeqRun", T0 + 10, row=0)
            if what != "load":
                rec.ev("seqSched.TableLoaded", T0 + 20)
            if what != "complete":
                rec.ev("schedSeq.CS_SequenceComplete", T0 + 30, fileName="long.bin")

        return simple(build)

    for what in ("run", "load", "complete"):
        assert not holds(sc.loads_around_run(missing(what))), what


def test_file_unchanged():
    def case(last):
        return simple(
            evidence={
                "read_file": [
                    {"sha256": "a" * 64, "size": 10},
                    {"sha256": last * 64, "size": 10},
                ]
            }
        )

    assert holds(sc.file_unchanged("read_file")(case("a")))
    assert not holds(sc.file_unchanged("read_file")(case("b")))
    assert not holds(
        sc.file_unchanged("read_file")(
            simple(evidence={"read_file": [{"sha256": "a" * 64, "size": 10}]})
        )
    )
    three = [
        {"sha256": "a" * 64, "size": 10}
    ] * 3  # a third reading: the check no longer knows its pair
    assert not holds(
        sc.file_unchanged("read_file")(simple(evidence={"read_file": three}))
    )


def test_differing():
    assert sc.differing(sc.t_base(), sc.t_base(), sc.FIELDS) == []
    assert sc.differing(sc.t_fields(), sc.t_base(), sc.FIELDS) != []
    assert sc.differing(sc.t_base()[:15], sc.t_base(), sc.FIELDS) != []
    assert sc.differing(None, sc.t_base(), sc.FIELDS) != []
    got = sc.t_base()
    got[3]["enabled"] = "ENABLED"
    assert sc.differing(got, sc.t_base(), sc.FIELDS) == [
        "row 3 enabled: 'ENABLED' != 'DISABLED'"
    ]
    assert sc.differing(got, sc.t_base(), sc.FIELDS, skip=((3, "enabled"),)) == []


def test_product_is():
    def case(rows, error=""):
        return simple(
            evidence={
                "read_dp": [{"rows": rows, "file": "a.fdp", "files": 1, "error": error}]
            }
        )

    states = ["PENDING"] * 16
    good = [dict(r, state="PENDING") for r in sc.t_base()]
    assert holds(sc.product_is(sc.t_base(), states)(case(good)))
    assert not holds(sc.product_is(sc.t_fields(), states)(case(good)))
    assert not holds(sc.product_is(sc.t_base(), ["EXECUTED"] + states[1:])(case(good)))
    assert not holds(sc.product_is(sc.t_base())(case(None, "no file")))
    assert not holds(sc.product_is(sc.t_base())(simple()))
    later = {
        "rows": good,
        "file": "b.fdp",
        "files": 2,
        "error": "",
    }  # a second product read later in the test
    twice = simple(
        evidence={
            "read_dp": [{"rows": good, "file": "a.fdp", "files": 1, "error": ""}, later]
        }
    )
    assert not holds(sc.product_is(sc.t_base(), states)(twice))


def test_new_product():
    def case(before, after):
        return simple(
            evidence={"count_dp": [{"files": before}], "read_dp": [{"files": after}]}
        )

    assert holds(sc.new_product(case(1, 2)))
    assert not holds(sc.new_product(case(2, 2)))
    assert not holds(sc.new_product(simple()))
    assert not holds(
        sc.new_product(
            simple(
                evidence={
                    "count_dp": [{"files": 1}],
                    "read_dp": [{"files": 2}, {"files": 3}],
                }
            )
        )
    )
    assert not holds(
        sc.new_product(
            simple(
                evidence={
                    "count_dp": [{"files": 1}, {"files": 1}],
                    "read_dp": [{"files": 2}],
                }
            )
        )
    )


def test_table_is_final():
    def case(change=None, valid=True):
        rows = sc.t_final()
        rows[6]["seconds"] = rows[8]["seconds"] = 900
        if change:
            change(rows)
        return simple(
            evidence={"read_table": [{"valid": valid, "rows": rows, "error": "crc"}]}
        )

    assert holds(sc.table_is_final(case()))
    assert not holds(
        sc.table_is_final(case(lambda rows: rows[5].update(enabled="DISABLED")))
    )
    assert not holds(
        sc.table_is_final(case(lambda rows: rows[0].update(state="PENDING")))
    )
    assert not holds(
        sc.table_is_final(case(lambda rows: rows[6].update(seconds=sc.YEAR_2100)))
    )  # not a past time
    assert not holds(sc.table_is_final(case(valid=False)))
    assert not holds(sc.table_is_final(simple()))
    good = case().evidence("read_table")
    assert not holds(
        sc.table_is_final(simple(evidence={"read_table": good + good}))
    )  # a second reading of the table


def dispatched(rec, opcode, fsw):
    rec.ev("cmdDisp.OpCodeDispatched", fsw, f"Opcode 0x{opcode:x} dispatched to port 0")


def test_commands_dispatched():
    def case(set_row=1, no_op=0):
        rec = Rec()
        dispatched(
            rec, 0x1000001, T0 - 0.1
        )  # the opening marker's own dispatch precedes its event
        start = rec.mark(100, T0)
        rec.cmd("seqSched.SET_ROW", 0x10000A04)
        for i in range(set_row):
            dispatched(rec, 0x10000A04, T0 + 2 + i)
        for i in range(no_op):
            dispatched(rec, NO_OP_OPCODE, T0 + 10 + i)
        dispatched(rec, 0x1000001, T0 + 59.9)
        return rec.ctx(rec.win(start, rec.mark(101, T0 + 60)))

    assert holds(HELPERS["commands_dispatched"](case()))
    assert holds(
        HELPERS["commands_dispatched"](case(no_op=2))
    )  # a sequence's own CMD_NO_OP commands
    assert not holds(
        HELPERS["commands_dispatched"](case(set_row=0))
    )  # a command sent was not dispatched
    assert not holds(
        HELPERS["commands_dispatched"](case(set_row=2))
    )  # a command dispatched twice


def test_dropped_steady():
    def case(inside, name="events.EventsDropped", before=0):
        rec = Rec()
        if before is not None:
            rec.ch(name, T0 - 50, before)
        start = rec.mark(100, T0)
        if inside is not None:
            rec.ch(name, T0 + 5, inside)
        return rec.ctx(rec.win(start, rec.mark(101, T0 + 60)))

    assert holds(HELPERS["events_dropped_steady"](case(0)))
    assert holds(
        HELPERS["events_dropped_steady"](case(None))
    )  # sent on change: no sample means no change
    assert not holds(HELPERS["events_dropped_steady"](case(1)))
    assert not holds(
        HELPERS["events_dropped_steady"](case(1, before=None))
    )  # first sample of the start is not zero
    assert holds(HELPERS["com_dropped_steady"](case(0, "comQueue.comIngressDropped")))
    assert not holds(
        HELPERS["com_dropped_steady"](case(3, "comQueue.comManagedDropped"))
    )

    def choice(inside, other=None, earlier_start=None, same_start=7, late=None):
        """The sample before the window is the last of the same channel and the same start, before the marker."""
        rec = Rec()
        rec.ch("comQueue.comIngressDropped", T0 - 50, 3)
        rec.ch("comQueue.comIngressDropped", T0 - 40, same_start)
        if (
            earlier_start is not None
        ):  # a start before this one, filed after this start's samples
            rec.ch("comQueue.comIngressDropped", T0 - 10, earlier_start, epoch=-1)
        if other is not None:
            rec.ch(
                "comQueue.comManagedDropped", T0 - 30, other
            )  # the other channel, later than the sample wanted
        start = rec.mark(100, T0)
        rec.ch("comQueue.comIngressDropped", T0 + 5, inside)
        end = rec.mark(101, T0 + 60)
        if late is not None:
            rec.ch(
                "comQueue.comIngressDropped", T0 + 70, late
            )  # after the window: not the sample before it
        return rec.ctx(rec.win(start, end))

    steady = HELPERS["com_dropped_steady"]
    assert holds(steady(choice(7)))
    assert not holds(
        steady(choice(3))
    )  # the last sample before the window, not an earlier one
    assert holds(
        steady(choice(7, other=9))
    )  # another channel's sample is not this channel's
    assert not holds(steady(choice(9, other=9)))
    assert holds(
        steady(choice(7, earlier_start=9))
    )  # a sample of an earlier start is not of this start
    assert not holds(steady(choice(9, earlier_start=9)))
    assert holds(
        steady(choice(7, late=9))
    )  # a sample after the closing marker is not before the window
    assert not holds(steady(choice(9, late=9)))


def test_every_predicate_has_a_known_answer_test():
    """A new helper of seqsched_common.py without a test here fails this test."""
    here = Path(__file__).read_text(encoding="utf-8")
    not_predicates = {
        "reqs",
        "run_event",
        "time_value",
        "fsw_now",
        "this_start",
        "standard_requires",
        "run_time",
        "bracket",
        "override_span",
        "records_of",
        "elapsed_of",
        "due_samples_after_row_set",
        "first_set_of_start",
        "row_event_time",
        "abs_time",
        "span_events",
        "_raw_args",
        "manifest_in_hand",
        "bracket_both",
        "t_base",
        "t_fields",
        "t_final",
        "t_base_row2",
        "products",
        "first_event",
        "last_event",
    }
    names = [
        n
        for n, f in vars(sc).items()
        if callable(f) and getattr(f, "__module__", "") == sc.__name__
    ]
    missing = [n for n in names if n not in not_predicates and f"sc.{n}(" not in here]
    assert not missing, missing


# One case per condition whose and/or flip survived the reviewer's mutation run (harness review R10-1, R10-2)


def test_sequencers_idle_counts_this_start_up_to_the_opening_marker_only():
    def case(fsw, epoch):
        rec = Rec()
        start = rec.mark(100, T0)
        rec.ev("schedSeq.CS_SequenceLoaded", fsw, epoch=epoch)
        return rec.ctx(rec.win(start, rec.mark(101, T0 + 60)))

    assert holds(
        sc.sequencers_idle(case(T0 + 5, 0))
    )  # loaded inside the window: after the opening marker
    assert holds(
        sc.sequencers_idle(case(T0 - 20, 1))
    )  # loaded by another start of the image
    assert not holds(sc.sequencers_idle(case(T0 - 20, 0)))


def test_plan_params_ignores_other_commands_and_sets_inside_the_window():
    rec = Rec()
    rec.cmd("seqSched.SET_ENABLED", 3, raw="['5']")  # not a plan parameter
    start = rec.mark(100, T0)
    rec.cmd("cmdDisp.CMD_NO_OP_STRING", 1, [100])
    rec.cmd(
        "seqSched.LATE_TOLERANCE_SEC_PRM_SET", 5, raw="['5']"
    )  # set by the window itself
    ctx = rec.ctx(rec.win(start, rec.mark(101, T0 + 60)))
    ctx.window.cmds = rec.commands[2:]
    assert holds(sc.plan_params(ctx))


def test_run_not_before_row_time_takes_the_set_row_of_its_own_row():
    def case(other_first):
        def build(rec):
            if other_first:
                rec.cmd(
                    "seqSched.SET_ROW", 7, [1, 0, 1030, 0]
                )  # another row, a later time
                rec.cmd(
                    "seqSched.SET_ENABLED", 3, [0, 0, 1030, 0]
                )  # another command with the row as first argument
            rec.cmd("seqSched.SET_ROW", 7, [0, 0, 1010, 0])
            row_set(rec, 0, 1010, T0 + 1)
            rec.ev("seqSched.SeqRun", 1010.2, row=0)

        return simple(build)

    assert holds(sc.run_not_before_row_time(0)(case(False)))
    assert holds(sc.run_not_before_row_time(0)(case(True)))


def test_override_span_needs_a_set_and_a_clear():
    assert (
        sc.override_span(
            simple(
                lambda rec: rec.ev("timeBaseSetter.TimeBaseSet", T0 + 10, base=SC_TIME)
            )
        )
        is None
    )
    assert (
        sc.override_span(
            simple(lambda rec: rec.ev("timeBaseSetter.TimeBaseCleared", T0 + 30))
        )
        is None
    )
    assert sc.override_span(span()) == (T0 + 10, T0 + 30)


def test_row1_after_its_set_row_needs_the_run_and_the_command():
    def sets(rec):
        rec.cmd("seqSched.SET_ROW", 0xA04, [1, 0, T0 + 30, 0])

    assert not holds(
        sc.row1_after_its_set_row(two_windows(sets, None))
    )  # no run of row 1
    assert not holds(
        sc.row1_after_its_set_row(  # the run, but no SET_ROW of row 1 in W1
            two_windows(None, lambda rec: rec.ev("seqSched.SeqRun", T0 + 30.3, row=1))
        )
    )
    assert not holds(
        sc.row1_after_its_set_row(  # a command that carries no time
            two_windows(
                lambda rec: rec.cmd("seqSched.SET_ROW", 0xA04, [1]),
                lambda rec: rec.ev("seqSched.SeqRun", T0 + 30.3, row=1),
            )
        )
    )


def test_elapsed_of():
    def bench(rows):
        return SimpleNamespace(action=lambda name: rows)

    assert sc.elapsed_of(bench([])) == 0
    assert sc.elapsed_of(bench([None])) == 0
    assert sc.elapsed_of(
        bench([{"value": "{'seconds': '1000900'}", "sec": 1000}])
    ) == 1000000 - (1000900 - 1000)


def test_dropped_steady_array_of_zeros_and_a_sample_at_the_opening_marker():
    def case(inside, before=None, at=T0 + 5):
        rec = Rec()
        if before is not None:
            rec.ch("comQueue.comIngressDropped", T0 - 50, before)
        start = rec.mark(100, T0)
        rec.ch("comQueue.comIngressDropped", at, inside)
        return rec.ctx(rec.win(start, rec.mark(101, T0 + 60)))

    steady = HELPERS["com_dropped_steady"]
    assert holds(
        steady(case("[0, 0]"))
    )  # the first sample of the start: zero in every element
    assert not holds(steady(case("[0, 10]")))
    # a sample at the time of the opening marker is of the window, not the sample before it
    assert not holds(steady(case("[0, 1]", before="[0, 0]", at=T0)))


def test_row_time_is_the_reading_plus_the_offset_in_workstation_time():
    assert json.loads(sc.row_time(5000, 18)) == {
        "timeBase": "TB_WORKSTATION_TIME",
        "timeContext": 0,
        "seconds": 5018,
        "useconds": 0,
    }
    # rows of one group keep their spacing: nothing is read between them
    assert (
        json.loads(sc.row_time(5000, 26))["seconds"]
        - json.loads(sc.row_time(5000, 23))["seconds"]
        == 3
    )


def test_rows_set_ahead_judges_each_absolute_workstation_set_row_by_its_dispatch_time():
    ws = "TB_WORKSTATION_TIME"
    opcode = {"seqSched": 0x10005004, "seqSchedB": 0x10006004}

    def case(*rows, raw=None):
        """rows: (instance, FSW time of the dispatch or None for no dispatch event, time base, seconds, mode)"""
        rec = Rec()
        start = rec.mark(100, T0)
        for inst, fsw, base, seconds, mode in rows:
            time = {
                "timeBase": base,
                "timeContext": 0,
                "seconds": seconds,
                "useconds": 0,
            }
            rec.cmd(
                inst + ".SET_ROW",
                opcode[inst],
                [0, 0, seconds, 0],
                raw
                if raw is not None
                else str([0, time, mode, "short.bin", "WAIT_FOR_RUNNING"]),
            )
            if fsw is not None:
                rec.ev(
                    "cmdDisp.OpCodeDispatched",
                    fsw,
                    f"Opcode 0x{opcode[inst]:x} dispatched to port 3",
                )
        return rec.ctx(rec.win(start, rec.mark(101, T0 + 60)))

    def ahead(h):
        return sc.rows_set_ahead(h)

    due = int(T0) + 6
    assert holds(ahead(case()))  # no row command: nothing was set late
    assert holds(ahead(case(("seqSched", T0 + 5.9, ws, due, "ABSOLUTE"))))
    assert not holds(
        ahead(case(("seqSched", T0 + 6.0, ws, due, "ABSOLUTE")))
    )  # dispatched at its time
    assert not holds(
        ahead(case(("seqSched", T0 + 8.4, ws, due, "ABSOLUTE")))
    )  # the L6-2 case
    assert not holds(
        ahead(case(("seqSched", None, ws, due, "ABSOLUTE")))
    )  # no dispatch event: not shown
    assert not holds(
        ahead(case(("seqSched", T0 + 1, ws, due, "ABSOLUTE"), raw="not a list"))
    )
    # each command is judged by its own dispatch, per instance
    second_late = case(
        ("seqSched", T0 + 2, ws, due, "ABSOLUTE"),
        ("seqSched", T0 + 9, ws, due, "ABSOLUTE"),
    )
    assert not holds(ahead(second_late)) and "1 of 2" not in ahead(second_late)[1]
    late_b = case(
        ("seqSched", T0 + 2, ws, due, "ABSOLUTE"),
        ("seqSchedB", T0 + 9, ws, due, "ABSOLUTE"),
    )
    assert not holds(ahead(late_b)) and "seqSchedB.SET_ROW row 0" in ahead(late_b)[1]
    assert holds(
        ahead(
            case(
                ("seqSched", T0 + 2, ws, due, "ABSOLUTE"),
                ("seqSchedB", T0 + 3, ws, due, "ABSOLUTE"),
            )
        )
    )
    # not judged: another time base, a relative row, a year-2100 row; they still take their place among the dispatches
    assert holds(ahead(case(("seqSched", T0 + 9, "TB_SC_TIME", due, "ABSOLUTE"))))
    assert holds(ahead(case(("seqSched", T0 + 9, ws, 5, "START_RELATIVE"))))
    assert holds(ahead(case(("seqSched", T0 + 9, ws, sc.YEAR_2100, "ABSOLUTE"))))
    mixed = case(
        ("seqSched", T0 + 9, ws, sc.YEAR_2100, "ABSOLUTE"),
        ("seqSched", T0 + 10, ws, int(T0) + 20, "ABSOLUTE"),
    )
    assert holds(ahead(mixed)) and "1 of 1" in ahead(mixed)[1]
    assert not holds(
        ahead(
            case(
                ("seqSched", T0 + 30, ws, sc.YEAR_2100, "ABSOLUTE"),
                ("seqSched", T0 + 31, ws, int(T0) + 20, "ABSOLUTE"),
            )
        )
    )


def test_events_received_in_time():
    def case(lags, marker_lag=0.5):
        rec = Rec()
        start = rec.mark(100, T0)
        start.recv = None if marker_lag is None else T0 + marker_lag
        for i, lag in enumerate(lags):
            rec.ev("seqSched.RowSet", T0 + 5 + i).recv = (
                None if lag is None else T0 + 5 + i + lag
            )
        end = rec.mark(101, T0 + 60)
        end.recv = T0 + 60.5
        rec.ev("seqSched.RowSet", T0 + 70).recv = (
            T0 + 99.0
        )  # after the window: not judged
        return rec.ctx(rec.win(start, end))

    for rule in (
        HELPERS["events_received_in_time"],
        lambda h: sc.received_in_time(h),
    ):  # one rule, in two files
        check_received_in_time(rule, case)


def check_received_in_time(rule, case):
    assert holds(rule(case([0.2, 10.0])))  # the bound itself holds
    assert holds(rule(case([])))
    assert holds(rule(case([-0.3])))  # received "before" its tag: clock jitter
    assert not holds(rule(case([0.2, 10.01])))
    assert not holds(rule(case([0.2, None])))  # an event without a receive time
    assert not holds(rule(case([0.2], marker_lag=11.0)))  # the markers are judged
    assert not holds(rule(case([0.2], marker_lag=None)))


def test_commanded_seconds_and_row_commands():
    rec = Rec()
    real = rec.cmd("seqSched.SET_ROW", 7, [2, 0, 1010, 0])
    assert "'seconds': 1010" in real.raw and sc.commanded_seconds(real) == 1010
    assert (
        sc.commanded_seconds(
            rec.cmd("seqSched.SET_ROW", 7, [2], raw="[2, 1010, 'ABSOLUTE']")
        )
        is None
    )  # no time
    assert (
        sc.commanded_seconds(rec.cmd("seqSched.SET_ROW", 7, [2], raw="not a list"))
        is None
    )
    assert (
        sc.commanded_seconds(
            rec.cmd("seqSched.SET_ROW", 7, [2], raw="[2, {'timeBase': 'TB_NONE'}]")
        )
        is None
    )
    rec.cmd("seqSchedB.SET_ROW", 7, [2, 0, 1020, 0])  # the other instance
    rec.cmd("seqSched.SET_ROW_ENABLED", 3, [2], raw="[2, True]")
    w = SimpleNamespace(cmds=rec.commands)
    assert [sc.commanded_seconds(c) for c in sc.row_commands(w, 2)] == [
        1010,
        None,
        None,
    ]
    assert sc.row_commands(w, 3) == []


def test_run_within_row_time():
    def case(run, rows=((1, 1030), (0, 1010))):
        def build(rec):
            for row, seconds in rows:
                rec.cmd("seqSched.SET_ROW", 7, [row, 0, seconds, 0])
            if run is not None:
                rec.ev("seqSched.SeqRun", run, row=0)

        return simple(build)

    assert holds(sc.run_within_row_time(0, 3)(case(1010.2)))
    assert holds(sc.run_within_row_time(0, 3)(case(1013.0)))  # the limit
    assert not holds(sc.run_within_row_time(0, 3)(case(1013.001)))
    assert not holds(
        sc.run_within_row_time(0, 3)(case(1031.0))
    )  # judged on row 0's command, not row 1's
    assert not holds(sc.run_within_row_time(0, 3)(case(None)))  # no run
    assert not holds(
        sc.run_within_row_time(0, 3)(case(1010.2, rows=((1, 1030),)))
    )  # no command of the row


def test_run_after_sample_takes_the_named_reading():
    def case(run, readings):
        def build(rec):
            rec.ev("seqSched.SeqRun", run, row=0)

        rows = [
            {"value": due(1000000 - 30 + sec), "sec": sec, "usec": 0}
            for sec in readings
        ]
        return simple(build, evidence={"next_due": rows})

    assert holds(sc.run_after_sample(10, 15, reading=1)(case(1062.0, [1000, 1050])))
    assert not holds(
        sc.run_after_sample(10, 15, reading=1)(case(1012.0, [1000, 1050]))
    )  # not the first reading
    assert holds(sc.run_after_sample(10, 15)(case(1012.0, [1000, 1050])))
    assert holds(
        sc.run_after_sample(10, 15, reading=1)(case(1060.0, [1000, 1050]))
    )  # the limits
    assert holds(sc.run_after_sample(10, 15, reading=1)(case(1065.0, [1000, 1050])))
    assert not holds(
        sc.run_after_sample(10, 15, reading=1)(case(1059.999, [1000, 1050]))
    )
    assert not holds(
        sc.run_after_sample(10, 15, reading=1)(case(1065.001, [1000, 1050]))
    )
    assert not holds(
        sc.run_after_sample(10, 15, reading=1)(case(1062.0, [1000]))
    )  # no second reading


def test_telemetry_not_stalled():
    def case(times, start=T0, end=T0 + 60):
        rec = Rec()
        first = rec.mark(100, start)
        rec.ch(
            "seqSched.RowsPending", start - 20.0, 16
        )  # before the window: not judged
        for t in times:
            rec.ch("seqSched.RowsPending", t, 16)
            rec.ch(
                "seqSchedB.RowsPending", t + 30.0, 16
            )  # another channel plays no part
        last = rec.mark(101, end)
        return rec.ctx(rec.win(first, last))

    every_second = [T0 + 1 + i for i in range(59)]
    for rule in (
        HELPERS["telemetry_not_stalled"],
        lambda h: sc.not_stalled(h),
    ):  # one rule, in two files
        assert holds(rule(case(every_second)))
        assert holds(
            rule(case([T0 + 4.0 * i for i in range(1, 15)]))
        )  # 4 s apart: the limit
        assert not holds(
            rule(case([T0 + 4.0 * i + (0.01 if i >= 7 else 0.0) for i in range(1, 15)]))
        )  # 4.01 s
        assert not holds(
            rule(case([t for t in every_second if not T0 + 20 < t < T0 + 25]))
        )  # 5 s without a sample
        assert not holds(
            rule(case(every_second[:-5]))
        )  # the last sample 5 s and more before the END marker
        assert not holds(
            rule(case(every_second[5:]))
        )  # the first sample 6 s after the START marker
        assert not holds(rule(case([])))  # no sample in a window of 60 s
        assert holds(rule(case([], end=T0 + 4.0)))  # a window no longer than the limit


# ----------------------------------------------------------------------
# Helpers of the clear, validate and notional-file tests
# ----------------------------------------------------------------------


def dp(rows, files, name=None, error=""):
    return {
        "rows": rows,
        "file": name or f"p{files}.fdp",
        "files": files,
        "error": error,
    }


def dump_rows(rows, state="PENDING"):
    return [dict(r, state=state) for r in rows]


def test_product_n_and_new_products():
    empty, base = dump_rows(sc.empty_rows()), dump_rows(sc.t_base())
    two = simple(
        evidence={"count_dp": [{"files": 3}], "read_dp": [dp(empty, 4), dp(base, 5)]}
    )
    assert holds(sc.product_n(0, 2, sc.empty_rows(), sc.ALL_PENDING)(two))
    assert holds(sc.product_n(1, 2, sc.t_base(), sc.ALL_PENDING)(two))
    assert not holds(
        sc.product_n(1, 2, sc.empty_rows(), sc.ALL_PENDING)(two)
    )  # the other product
    assert not holds(sc.product_n(0, 3, sc.empty_rows())(two))  # a product is missing
    skipped = dump_rows(sc.empty_rows())
    skipped[0]["state"] = "SKIPPED"
    one = simple(evidence={"read_dp": [dp(skipped, 4)]})
    assert not holds(
        sc.product_n(0, 1, sc.empty_rows(), sc.ALL_PENDING)(one)
    )  # a state
    assert holds(sc.product_n(0, 1, sc.empty_rows())(one))  # states not judged
    assert not holds(
        sc.product_n(0, 1, sc.empty_rows())(
            simple(evidence={"read_dp": [dp(None, 4, error="x")]})
        )
    )
    late = dump_rows(sc.t_base())
    late[0]["seconds"] = 5
    assert not holds(
        sc.product_n(0, 1, sc.t_base())(simple(evidence={"read_dp": [dp(late, 4)]}))
    )
    assert holds(
        sc.product_n(0, 1, sc.t_base(), skip=((0, "seconds"),))(
            simple(evidence={"read_dp": [dp(late, 4)]})
        )
    )

    assert holds(sc.new_products(2)(two))
    assert not holds(sc.new_products(3)(two))

    def case(before, files, names=None):
        return simple(
            evidence={
                "count_dp": [{"files": before}],
                "read_dp": [
                    dp(empty, f, (names or {}).get(i)) for i, f in enumerate(files)
                ],
            }
        )

    assert holds(sc.new_products(3)(case(1, [2, 3, 4])))
    assert not holds(
        sc.new_products(3)(case(2, [2, 3, 4]))
    )  # the first is not newer than the count
    assert not holds(
        sc.new_products(3)(case(1, [2, 2, 4]))
    )  # the second dump wrote no file
    assert not holds(
        sc.new_products(2)(case(1, [2, 3], {0: "a.fdp", 1: "a.fdp"}))
    )  # one file read twice
    assert not holds(
        sc.new_products(2)(case(1, [2, 3, 4], {0: "a.fdp", 1: "a.fdp", 2: "b.fdp"}))
    )  # three products
    assert not holds(
        sc.new_products(1)(simple(evidence={"read_dp": [dp(empty, 2)]}))
    )  # no count before


def test_flags_in_products():
    def table(enabled):
        rows = dump_rows(sc.t_base())
        for i in enabled:
            rows[i]["enabled"] = "ENABLED"
        return rows

    def case(*tables):
        return simple(
            evidence={"read_dp": [dp(t, i + 2) for i, t in enumerate(tables)]}
        )

    assert holds(
        sc.flags_in_products(3, (0, 1))(
            case(table((0, 1)), table((0, 1)), table((0, 1)))
        )
    )
    assert not holds(
        sc.flags_in_products(3, (0, 1))(case(table((0, 1)), table(()), table((0, 1))))
    )  # cleared
    assert not holds(
        sc.flags_in_products(3, (0, 1))(
            case(table((0, 1)), table((0, 1)), table((0, 1, 2)))
        )
    )
    assert not holds(
        sc.flags_in_products(3, (0, 1))(case(table((0, 1)), table((0, 1))))
    )  # two products
    assert not holds(
        sc.flags_in_products(1, (0, 1))(case(table((0, 1))[:15]))
    )  # 15 rows
    assert not holds(sc.flags_in_products(1, (0, 1))(case(None)))


def test_dumps_around_disable():
    def case(dumps, off=20.0, skip=20.1, on=40.0):
        def build(rec):
            rows = [(T0 + t, "seqSched.TableDumped", {}) for t in dumps]
            if off is not None:
                rows.append((T0 + off, "seqSched.EnabledSet", {"enabled": "DISABLED"}))
            if skip is not None:
                rows.append((T0 + skip, "seqSched.RowSkippedDisabled", {"row": 0}))
            if on is not None:
                rows.append((T0 + on, "seqSched.EnabledSet", {"enabled": "ENABLED"}))
            for t, name, args in sorted(rows, key=lambda r: r[0]):
                rec.ev(name, t, **args)

        return simple(build)

    assert holds(sc.dumps_around_disable(case([5, 38, 42])))
    assert not holds(sc.dumps_around_disable(case([5, 6, 42])))  # none while disabled
    assert not holds(
        sc.dumps_around_disable(case([5, 20.05, 42]))
    )  # before the skip of row 0
    assert not holds(
        sc.dumps_around_disable(case([21, 38, 42]))
    )  # none before the disable
    assert not holds(
        sc.dumps_around_disable(case([5, 38, 39]))
    )  # none after the enable
    assert not holds(
        sc.dumps_around_disable(case([5, 41, 42]))
    )  # the second after the enable
    assert not holds(sc.dumps_around_disable(case([5, 38])))
    assert not holds(sc.dumps_around_disable(case([5, 38, 42, 43])))
    assert not holds(sc.dumps_around_disable(case([5, 38, 42], skip=None)))
    assert not holds(sc.dumps_around_disable(case([5, 38, 42], on=None)))


def test_samples_between():
    def case(values, first=10.0, last=20.0, other=None, again=None):
        def build(rec):
            rows = [(T0 + t, "ch", ("seqSched.RowsPending", v)) for t, v in values]
            rows += [
                (T0 + t, "ch", ("seqSched.RowsSkipped", v)) for t, v in (other or [])
            ]
            if first is not None:
                rows.append((T0 + first, "ev", ("seqSched.SeqCompleted", {"row": 0})))
            if last is not None:
                rows.append((T0 + last, "ev", ("seqSched.TableSaved", {})))
            if again is not None:
                rows.append((T0 + again, "ev", ("seqSched.TableSaved", {})))
            for t, kind, (name, value) in sorted(rows, key=lambda r: r[0]):
                if kind == "ch":
                    rec.ch(name, t, value)
                else:
                    rec.ev(name, t, **value)

        return simple(build)

    a, b = ("seqSched.SeqCompleted", {"row": 0}), ("seqSched.TableSaved", {})
    one = sc.samples_between(("seqSched.RowsPending",), a, b, 0, 5)
    zeros = [(11 + i, 0) for i in range(5)]
    assert holds(one(case(zeros)))
    assert holds(
        one(case([(9, 16)] + zeros + [(21, 3)]))
    )  # samples outside the two events are not judged
    assert not holds(one(case(zeros[:4])))  # four samples
    assert not holds(one(case(zeros + [(18, 1)])))  # one sample differs
    assert not holds(one(case(zeros, first=None)))  # a bounding event is absent
    assert not holds(one(case(zeros, last=None)))
    assert not holds(one(case(zeros, first=30.0)))  # the events in the other order
    assert not holds(
        sc.samples_between(("seqSched.RowsPending",), a, b, 0, 0)(
            case(zeros, first=30.0)
        )
    )
    both = sc.samples_between(
        ("seqSched.RowsPending", "seqSched.RowsSkipped"), a, b, 0, 5
    )
    assert holds(both(case(zeros, other=zeros)))
    assert not holds(
        both(case(zeros, other=zeros[:4] + [(15.5, 1)]))
    )  # the second channel differs
    assert not holds(
        both(case(zeros, other=zeros[:3]))
    )  # the second channel has too few samples
    # the last of the closing events, on request
    upto_last = sc.samples_between(("seqSched.RowsPending",), a, b, 0, 0, last_of=True)
    assert holds(
        sc.samples_between(("seqSched.RowsPending",), a, b, 0, 0)(
            case(zeros + [(25, 1)], again=30.0)
        )
    )
    assert not holds(upto_last(case(zeros + [(25, 1)], again=30.0)))

    enough = sc.enough_samples_between("seqSched.RowsPending", a, b, 2)
    assert holds(enough(case(zeros[:2])))
    assert not holds(enough(case(zeros[:1])))
    assert holds(
        enough(case(zeros[:1] + [(25, 7)], again=30.0))
    )  # counted up to the last closing event
    assert not holds(enough(case(zeros, first=None)))


def test_clear_step_while_running():
    def case(step, name="seqSched.TableCleared", run=10.0, done=40.0):
        def build(rec):
            rows = [(T0 + step, name, {})] if step is not None else []
            if run is not None:
                rows.append((T0 + run, "seqSched.SeqRun", {"row": 0}))
            if done is not None:
                rows.append((T0 + done, "seqSched.SeqCompleted", {"row": 0}))
            for t, short, args in sorted(rows, key=lambda r: r[0]):
                rec.ev(short, t, **args)

        return simple(build)

    assert holds(sc.clear_step_while_running(case(15.0)))
    assert holds(
        sc.clear_step_while_running(case(15.0, name="seqSched.ActiveRow"))
    )  # the planted command's report
    assert holds(sc.clear_step_while_running(case(15.0, name="seqSched.NoActiveRow")))
    assert not holds(sc.clear_step_while_running(case(9.0)))  # before the run
    assert not holds(sc.clear_step_while_running(case(41.0)))  # after the completion
    assert not holds(sc.clear_step_while_running(case(None)))
    assert not holds(sc.clear_step_while_running(case(15.0, run=None)))
    assert not holds(sc.clear_step_while_running(case(15.0, done=None)))


def test_compared_and_table_file_rows():
    def case(*rows):
        return simple(
            evidence={
                "compare_validated": [
                    {"table": t, "name": t.lower(), "same": same, "size": 9}
                    for t, same in rows
                ]
            }
        )

    judge = sc.compared("compare_validated", ["T-BASE", "T-OTHER"])
    assert holds(judge(case(("T-BASE", True), ("T-OTHER", True))))
    assert not holds(judge(case(("T-BASE", True), ("T-OTHER", False))))
    assert not holds(judge(case(("T-BASE", True))))
    assert not holds(judge(case(("T-BASE", True), ("T-BASE", True))))
    assert not holds(
        judge(case(("T-BASE", True), ("T-OTHER", True), ("T-OVER", True)))
    )  # one reading too many
    assert not holds(judge(simple()))

    def table(rows, valid=True):
        return simple(
            evidence={
                "read_table": [
                    {
                        "name": "seq_sched.tbl",
                        "valid": valid,
                        "rows": rows,
                        "error": "bad",
                    }
                ]
            }
        )

    assert holds(sc.table_file_rows("read_table", 0)(table([])))
    assert not holds(sc.table_file_rows("read_table", 0)(table(sc.t_base())))
    assert holds(sc.table_file_rows("read_table", 16)(table(sc.t_base())))
    assert not holds(sc.table_file_rows("read_table", 0)(table(None, valid=False)))
    assert not holds(sc.table_file_rows("read_table", 0)(simple()))


def test_table_names_notional():
    def case(name="notional.bin", exists=False, valid=True, rows=16):
        table = sc.t_base()[:rows]
        if rows > 2:
            table[2]["fileName"] = name
        return simple(
            evidence={
                "read_table": [
                    {
                        "name": "seq_sched.tbl",
                        "valid": valid,
                        "rows": table,
                        "error": "",
                    }
                ],
                "hash_notional": [
                    {"name": "notional.bin", "size": 0, "sha256": "", "exists": exists}
                ],
            }
        )

    assert holds(sc.table_names_notional(case()))
    assert not holds(sc.table_names_notional(case(name="short.bin")))
    assert not holds(
        sc.table_names_notional(case(exists=True))
    )  # the file is on the bench
    assert not holds(sc.table_names_notional(case(valid=False)))
    assert not holds(sc.table_names_notional(case(rows=2)))
    assert not holds(sc.table_names_notional(simple()))


def test_no_warning_and_no_event_of():
    def case(rows):
        def build(rec):
            for t, short, severity in rows:
                rec.ev(short, T0 + t).severity = severity

        return simple(build)

    loaded = (10.0, "seqSched.TableLoaded", "ACTIVITY_HI")
    assert holds(sc.no_warning("seqSched")(case([loaded])))
    assert not holds(
        sc.no_warning("seqSched")(
            case([loaded, (12.0, "seqSched.RowLate", "WARNING_LO")])
        )
    )
    assert not holds(
        sc.no_warning("seqSched")(
            case(
                [loaded, (12.0, "seqSched.TableLoadFailed", "EventSeverity.WARNING_HI")]
            )
        )
    )
    assert holds(
        sc.no_warning("seqSched")(
            case([loaded, (12.0, "seqSchedB.RowLate", "WARNING_LO")])
        )
    )  # other instance
    assert holds(
        sc.no_warning("seqSched")(
            case([loaded, (12.0, "schedSeq.CS_FileNotFound", "WARNING_HI")])
        )
    )
    until = sc.no_warning("seqSched", "seqSched.TableLoaded")
    assert holds(
        until(
            case(
                [
                    loaded,
                    (12.0, "seqSched.TableValidationSeqFileNotOpened", "WARNING_HI"),
                ]
            )
        )
    )
    assert not holds(
        until(case([(9.0, "seqSched.TableFileRowsDropped", "WARNING_HI"), loaded]))
    )
    assert not holds(
        until(case([(9.0, "seqSched.RowLate", "WARNING_LO")]))
    )  # the bounding event is absent
    opened = (12.0, "seqSched.TableValidationSeqFileNotOpened", "WARNING_LO")
    upto = sc.no_warning("seqSched", "seqSched.TableValidationSeqFileNotOpened")
    assert holds(upto(case([loaded, opened])))  # the bounding event is not judged
    assert holds(upto(case([loaded, opened, (13.0, "seqSched.RowLate", "WARNING_LO")])))
    assert not holds(
        upto(
            case(
                [loaded, (11.0, "seqSched.TableFileRowsDropped", "WARNING_HI"), opened]
            )
        )
    )  # after the load
    assert not holds(
        upto(
            case(
                [loaded, (12.0, "seqSched.TableFileRowsDropped", "WARNING_HI"), opened]
            )
        )
    )  # same time tag
    assert holds(
        upto(
            case(
                [loaded, opened, (12.0, "seqSched.TableFileRowsDropped", "WARNING_HI")]
            )
        )
    )

    assert holds(
        sc.no_event_of("seqSched")(
            case([(5.0, "seqSchedB.TableLoaded", "ACTIVITY_HI")])
        )
    )
    assert not holds(sc.no_event_of("seqSched")(case([loaded])))


def test_run_at_file_time_and_file_time_ahead():
    def case(run, load=1005.0, due=1020, age=0.5, writes=1, now=True):
        def build(rec):
            if load is not None:
                rec.ev("seqSched.TableLoaded", load, rows=16)
            if run is not None:
                rec.ev("seqSched.SeqRun", run, row=0)

        wrote = {
            "now": {"sec": 1000, "usec": 0, "age_s": age} if now else None,
            "due": due,
            "name": "seq_sched.tbl",
        }
        return simple(build, evidence={"write_T_NOTIONAL": [wrote] * writes})

    assert holds(sc.run_at_file_time(0, 3)(case(1020.4)))
    assert holds(sc.run_at_file_time(0, 3)(case(1023.0)))  # the limit
    assert holds(sc.run_at_file_time(0, 3)(case(1020.0)))
    assert not holds(sc.run_at_file_time(0, 3)(case(1019.9)))  # early
    assert not holds(sc.run_at_file_time(0, 3)(case(1023.1)))
    assert not holds(sc.run_at_file_time(0, 3)(case(None)))
    assert not holds(sc.run_at_file_time(0, 3)(case(1020.4, writes=2)))
    assert not holds(sc.run_at_file_time(0, 3)(case(1020.4, writes=0)))

    assert holds(sc.file_time_ahead(case(1020.4)))
    assert not holds(
        sc.file_time_ahead(case(1020.4, load=1020.5))
    )  # loaded after the row time
    assert not holds(sc.file_time_ahead(case(1020.4, load=None)))
    assert not holds(
        sc.file_time_ahead(case(1020.4, age=2.1))
    )  # the FSW time read was stale
    assert holds(sc.file_time_ahead(case(1020.4, age=2.0)))
    assert not holds(
        sc.file_time_ahead(case(1020.4, now=False))
    )  # no FSW time to count from
    assert not holds(sc.file_time_ahead(case(1020.4, writes=0)))


def test_precedes_last():
    def case(rows):
        def build(rec):
            for t, short, args in rows:
                rec.ev(short, T0 + t, **args)

        return simple(build)

    judge = sc.precedes_last(
        ("seqSched.SeqCompleted", {"row": 2}), ("seqSched.TableValidated", {})
    )
    done = (20.0, "seqSched.SeqCompleted", {"row": 2})
    assert holds(
        judge(
            case(
                [
                    (5.0, "seqSched.TableValidated", {}),
                    done,
                    (30.0, "seqSched.TableValidated", {}),
                ]
            )
        )
    )
    assert not holds(
        judge(case([(5.0, "seqSched.TableValidated", {}), done]))
    )  # no validation after it
    assert not holds(
        judge(
            case(
                [
                    (5.0, "seqSched.SeqCompleted", {"row": 1}),
                    (30.0, "seqSched.TableValidated", {}),
                ]
            )
        )
    )
    assert not holds(judge(case([done])))
    same = (20.0, "seqSched.TableValidated", {})
    assert holds(
        judge(case([done, same]))
    )  # one time tag: the order of the record decides
    assert not holds(judge(case([same, done])))


def test_samples_after_last():
    def case(values, loads=(5.0, 10.0), row=2, set_at=20.0):
        def build(rec):
            rows = [(T0 + t, "ch", ("seqSchedB.RowsPending", v)) for t, v in values]
            rows += [(T0 + t, "ev", ("seqSchedB.TableLoaded", {})) for t in loads]
            if set_at is not None:
                rows.append((T0 + set_at, "ev", ("seqSchedB.RowSet", {"row": row})))
            for t, kind, (name, value) in sorted(rows, key=lambda r: r[0]):
                if kind == "ch":
                    rec.ch(name, t, value)
                else:
                    rec.ev(name, t, **value)

        return simple(build)

    judge = sc.samples_after_last(
        ("seqSchedB.RowsPending",),
        ("seqSchedB.TableLoaded", {}),
        ("seqSchedB.RowSet", {"row": 2}),
        0,
        5,
    )
    zeros = [(11 + i, 0) for i in range(5)]
    assert holds(judge(case(zeros)))
    assert holds(
        judge(case([(7, 16)] + zeros + [(21, 1)]))
    )  # samples before the last load and after the set
    assert not holds(judge(case(zeros[:4])))
    assert not holds(judge(case(zeros + [(18, 1)])))
    assert not holds(judge(case(zeros, loads=())))
    assert not holds(judge(case(zeros, set_at=None)))
    assert not holds(judge(case(zeros, row=3)))
    assert not holds(
        judge(case(zeros, loads=(5.0, 30.0)))
    )  # the last load lies after the set


def test_table_file_size_and_table_ends_at_row_2():
    assert sc.table_file_size([]) == 7
    assert sc.table_file_size(sc.t_final()) == 504
    row2 = {
        "timeBase": "TB_WORKSTATION_TIME",
        "seconds": sc.YEAR_2100,
        "useconds": 0,
        "mode": "ABSOLUTE",
        "fileName": "short2.bin",
        "busyPolicy": "WAIT_FOR_RUNNING",
        "enabled": "ENABLED",
    }

    def case(rows, size=83, valid=True):
        return simple(
            evidence={
                "read_table_b_last": [
                    {
                        "name": "seq_sched_b.tbl",
                        "valid": valid,
                        "rows": rows,
                        "error": "bad",
                        "repacked": True,
                        "size": size,
                    }
                ]
            }
        )

    good = sc.empty_rows()[:2] + [row2]
    assert holds(sc.table_ends_at_row_2(case(good)))
    assert not holds(
        sc.table_ends_at_row_2(
            case(sc.empty_rows()[:2] + [row2] + sc.empty_rows()[:13], size=369)
        )
    )
    assert not holds(
        sc.table_ends_at_row_2(case([row2], size=39))
    )  # only the row that is not empty
    assert not holds(sc.table_ends_at_row_2(case(good, size=84)))
    assert not holds(
        sc.table_ends_at_row_2(
            case(sc.empty_rows()[:2] + [dict(row2, enabled="DISABLED")])
        )
    )
    assert not holds(sc.table_ends_at_row_2(case([row2] + sc.empty_rows()[:2])))
    assert not holds(sc.table_ends_at_row_2(case(None, valid=False)))
    assert not holds(sc.table_ends_at_row_2(simple()))


def test_table_is_script_final():
    def case(rows, size=504, repacked=True, valid=True):
        return simple(
            evidence={
                "read_table": [
                    {
                        "name": "seq_sched.tbl",
                        "valid": valid,
                        "rows": rows,
                        "error": "bad",
                        "repacked": repacked,
                        "size": size,
                    }
                ]
            }
        )

    other_times = sc.t_final()
    other_times[6]["seconds"] = other_times[8][
        "seconds"
    ] = 1800000000  # the times of rows 6 and 8 are the test's
    assert holds(sc.table_is_script_final(case(sc.t_final())))
    assert holds(sc.table_is_script_final(case(other_times)))
    assert not holds(sc.table_is_script_final(case(sc.t_base())))
    assert not holds(sc.table_is_script_final(case(sc.t_final(), repacked=False)))
    assert not holds(sc.table_is_script_final(case(sc.t_final(), repacked=None)))
    assert not holds(sc.table_is_script_final(case(sc.t_final(), size=4087)))
    assert not holds(sc.table_is_script_final(case(None, valid=False)))
    assert not holds(sc.table_is_script_final(simple()))


def test_sealed_files():
    names = ["T-BADENABLED", "T-BADMODE", "T-EXTRA", "T-LONGNAME", "T-V1"]

    def case(rows):
        return simple(
            evidence={
                "check_sealed": [
                    {
                        "table": t,
                        "name": t.lower(),
                        "checksum_ok": ok,
                        "same": same,
                        "size": 9,
                    }
                    for t, ok, same in rows
                ]
            }
        )

    assert holds(sc.sealed_files(case([(t, True, True) for t in names])))
    assert not holds(sc.sealed_files(case([(t, True, True) for t in names[:4]])))
    assert not holds(sc.sealed_files(case([(t, t != "T-V1", True) for t in names])))
    assert not holds(sc.sealed_files(case([(t, True, t != "T-EXTRA") for t in names])))
    assert not holds(sc.sealed_files(simple()))


def test_badmode_file_sealed():
    def case(rows):
        return simple(
            evidence={
                "check_sealed": [
                    {
                        "table": "T",
                        "name": name,
                        "checksum_ok": ok,
                        "same": same,
                        "size": 9,
                    }
                    for name, ok, same in rows
                ]
            }
        )

    assert holds(
        sc.badmode_file_sealed(
            case([("t_badmode.tbl", True, True), ("t_v1.tbl", False, False)])
        )
    )
    assert not holds(sc.badmode_file_sealed(case([("t_badmode.tbl", False, True)])))
    assert not holds(sc.badmode_file_sealed(case([("t_badmode.tbl", True, False)])))
    assert not holds(sc.badmode_file_sealed(case([("t_v1.tbl", True, True)])))
    assert not holds(sc.badmode_file_sealed(case([("t_badmode.tbl", True, True)] * 2)))
    assert not holds(sc.badmode_file_sealed(simple()))


def test_stored_parameters_hold_the_plan_values():
    """The parameter file the bench installs (files/PrmDb.dat) holds the values of files/params.json, which are
    the plan values: a stored value overrides the default of the model, and no test sets a parameter."""
    files = Path(__file__).resolve().parent.parent / "int" / "files"
    wanted = json.loads((files / "params.json").read_text())
    for instance, short in (
        ("Ref.seqSched", "seqSched"),
        ("Ref.seqSchedB", "seqSchedB"),
    ):
        for name, value in wanted[instance].items():
            assert sc.PLAN_PARAMS[f"{short}.{name}_PRM_SET"] == value
    assert sum(len(v) for v in wanted.values()) == len(sc.PLAN_PARAMS) - len(sc.NOT_STORED)
    for name in sc.NOT_STORED:  # not stored: the default of the model, 0, is the plan value
        assert sc.PLAN_PARAMS[name] == 0
    data = (files / "PrmDb.dat").read_bytes()
    stored, at = [], 4  # after the checksum: records of 0xA5, U32 size, U32 id, value
    while at < len(data):
        assert data[at] == 0xA5
        size = int.from_bytes(data[at + 1 : at + 5], "big")
        value = data[at + 9 : at + 5 + size]
        stored.append(
            int.from_bytes(value, "big") if size == 8 else value[8:].decode()
        )  # U32, or length + text
        at += 5 + size
    assert stored == [
        v
        for params in wanted.values()
        for v in sorted(params.values(), key=lambda v: isinstance(v, str))
    ]


def test_stored_params():
    plan = {
        "Ref.seqSched.TABLE_FILE": "seq_sched.tbl",
        "Ref.seqSched.LATE_TOLERANCE_SEC": 2,
        "Ref.seqSchedB.TABLE_FILE": "seq_sched_b.tbl",
        "Ref.seqSchedB.LATE_TOLERANCE_SEC": 2,
    }

    def case(*rows):
        return sc.stored_params(simple(evidence={"stored_params": list(rows)}))

    assert holds(case({"stored": plan}))
    assert not holds(
        case({"stored": dict(plan, **{"Ref.seqSched.LATE_TOLERANCE_SEC": 1})})
    )  # the stale file of cb838b3a6
    assert not holds(
        case({"stored": dict(plan, **{"Ref.seqSchedB.LATE_TOLERANCE_SEC": 1})})
    )
    assert not holds(
        case({"stored": {k: v for k, v in plan.items() if "LATE" not in k}})
    )  # default, not stored
    assert not holds(case({"stored": dict(plan, **{"Ref.other.PARAM": 1})}))
    assert not holds(case({"stored": None, "error": "CRC mismatch"}))
    assert not holds(case())  # no reading
    assert not holds(case({"stored": plan}, {"stored": plan}))


def states_dump(rows, states):
    got = dump_rows(rows)
    for i, state in states.items():
        got[i]["state"] = state
    return got


def test_product_states():
    got = states_dump(sc.t_base(), {0: "SKIPPED", 1: "EXECUTED"})
    two = simple(evidence={"read_dp": [dp(dump_rows(sc.t_base()), 4), dp(got, 5)]})
    assert holds(sc.product_states(1, 2, {0: "SKIPPED", 1: "EXECUTED"})(two))
    assert holds(sc.product_states(0, 2, {})(two))  # the first product: all PENDING
    assert not holds(sc.product_states(0, 2, {0: "SKIPPED", 1: "EXECUTED"})(two))  # the other product
    assert not holds(sc.product_states(1, 2, {0: "SKIPPED"})(two))  # row 1 is not PENDING
    assert not holds(sc.product_states(1, 2, {0: "EXECUTED", 1: "SKIPPED"})(two))  # the states by row, not a set
    assert not holds(sc.product_states(1, 3, {0: "SKIPPED", 1: "EXECUTED"})(two))  # a product is missing
    # other=None: only the named rows are judged
    assert holds(sc.product_states(1, 2, {0: "SKIPPED"}, None)(two))
    assert not holds(sc.product_states(1, 2, {0: "EXECUTING"}, None)(two))
    short = simple(evidence={"read_dp": [dp(got[:15], 4)]})
    assert not holds(sc.product_states(0, 1, {0: "SKIPPED", 1: "EXECUTED"})(short))  # 15 rows
    assert not holds(sc.product_states(0, 1, {})(simple(evidence={"read_dp": [dp(None, 4, error="x")]})))
    assert not holds(sc.product_states(0, 1, {})(simple()))  # no product read


def test_t_base_b_and_held_rows():
    assert sc.t_base_b()[0]["fileName"] == "short2.bin"
    assert sc.t_base_b()[1:] == sc.t_base()[1:]

    def held(table, change=None, n=2, dump=T0 + 13.5, inst="seqSched", dumps=1, sets=1):
        rows = table()
        for row in (0, 1):
            rows[row].update({"timeBase": "TB_SC_TIME", "enabled": "ENABLED", "fileName": "short.bin", "seconds": 77})
        got = dump_rows(rows)
        if change:
            change(got)

        def build(rec):
            for _ in range(sets):
                rec.cmd(inst + ".SET_ROW", 7, [0, 0, int(T0) + 12, 0])
            rec.cmd(inst + ".SET_ROW", 7, [1, 0, int(T0) + 40, 0])
            for _ in range(dumps):
                rec.ev(inst + ".TableDumped", dump)

        return simple(build, evidence={"read_dp": [dp(got, 4 + i) for i in range(n)]})

    assert holds(sc.held_rows(sc.t_base)(held(sc.t_base)))  # the row times in the product are not compared
    assert holds(sc.held_rows(sc.t_base_b, "seqSchedB")(held(sc.t_base_b, inst="seqSchedB")))
    assert not holds(sc.held_rows(sc.t_base)(held(sc.t_base, lambda got: got[1].update(state="EXECUTED"))))
    assert not holds(sc.held_rows(sc.t_base)(held(sc.t_base, lambda got: got[0].update(state="SKIPPED"))))
    assert not holds(sc.held_rows(sc.t_base)(held(sc.t_base, lambda got: got[1].update(enabled="DISABLED"))))
    assert not holds(sc.held_rows(sc.t_base)(held(sc.t_base, lambda got: got[0].update(timeBase="TB_WORKSTATION_TIME"))))
    assert holds(sc.held_rows(sc.t_base)(held(sc.t_base, n=1)))  # live, in W1: the second product is not yet read
    assert not holds(sc.held_rows(sc.t_base)(held(sc.t_base, lambda got: got[1].update(state="EXECUTED"), 1)))
    assert not holds(sc.held_rows(sc.t_base)(held(sc.t_base, n=3)))
    assert not holds(sc.held_rows(sc.t_base)(simple()))
    # the dump against the time row 0's SET_ROW carries (T0 + 12): more than one tick period after it
    assert not holds(sc.held_rows(sc.t_base)(held(sc.t_base, dump=T0 + 11)))  # before the row time
    assert not holds(sc.held_rows(sc.t_base)(held(sc.t_base, dump=T0 + 12)))  # at the row time
    assert not holds(sc.held_rows(sc.t_base)(held(sc.t_base, dump=T0 + 13)))  # one tick period, not more
    assert holds(sc.held_rows(sc.t_base)(held(sc.t_base, dump=T0 + 13.01)))
    assert not holds(sc.held_rows(sc.t_base)(held(sc.t_base, dumps=0)))  # no dump event
    assert not holds(sc.held_rows(sc.t_base)(held(sc.t_base, dumps=2)))
    assert not holds(sc.held_rows(sc.t_base)(held(sc.t_base, sets=0)))  # no SET_ROW of row 0
    assert not holds(sc.held_rows(sc.t_base)(held(sc.t_base, sets=2)))
    assert not holds(sc.held_rows(sc.t_base)(held(sc.t_base, inst="seqSchedB")))  # the other instance's dump


def test_new_products_takes_the_counts_allowed():
    empty = dump_rows(sc.empty_rows())
    one = simple(evidence={"count_dp": [{"files": 3}], "read_dp": [dp(empty, 4)]})
    two = simple(evidence={"count_dp": [{"files": 3}], "read_dp": [dp(empty, 4), dp(empty, 5)]})
    three = simple(evidence={"count_dp": [{"files": 3}], "read_dp": [dp(empty, 4), dp(empty, 5), dp(empty, 6)]})
    assert holds(sc.new_products((1, 2))(one)) and holds(sc.new_products((1, 2))(two))
    assert not holds(sc.new_products((1, 2))(three))
    assert not holds(sc.new_products((1, 2))(simple(evidence={"count_dp": [{"files": 3}]})))
    assert not holds(sc.new_products((1, 2))(simple(evidence={"count_dp": [{"files": 4}], "read_dp": [dp(empty, 4)]})))


def test_dump_between_and_last_precedes():
    def case(dumps, done=T0 + 20, saved=T0 + 40, loaded=()):
        def build(rec):
            events = [(done, "seqSched.SeqCompleted", {"row": 0}), (saved, "seqSched.TableSaved", {})]
            events += [(t, "seqSched.TableDumped", {}) for t in dumps]
            events += [(t, "seqSched.TableLoaded", {"fileName": "t_over.tbl"}) for t in loaded]
            for t, name, args in sorted((e for e in events if e[0] is not None), key=lambda e: e[0]):
                rec.ev(name, t, **args)

        return simple(build)

    done, saved = ("seqSched.SeqCompleted", {"row": 0}), ("seqSched.TableSaved", {})
    mid = sc.dump_between(1, 3, done, saved)
    assert holds(mid(case([T0 + 10, T0 + 30, T0 + 50])))
    assert not holds(mid(case([T0 + 10, T0 + 15, T0 + 50])))  # before the completion
    assert not holds(mid(case([T0 + 10, T0 + 45, T0 + 50])))  # after the save
    assert not holds(mid(case([T0 + 10, T0 + 30])))  # a dump is missing
    assert not holds(mid(case([T0 + 10, T0 + 30, T0 + 50], done=None)))
    assert not holds(mid(case([T0 + 10, T0 + 30, T0 + 50], saved=None)))
    assert not holds(sc.dump_between(1, 3, done, saved, inst="seqSchedB")(case([T0 + 10, T0 + 30, T0 + 50])))
    load = ("seqSched.TableLoaded", {"fileName": "t_over.tbl"})
    assert holds(sc.dump_between(1, 2, load)(case([T0 + 5, T0 + 12], loaded=[T0 + 10])))
    assert not holds(sc.dump_between(1, 2, load)(case([T0 + 5, T0 + 8], loaded=[T0 + 10])))
    assert not holds(sc.dump_between(1, 2, load)(case([T0 + 5, T0 + 12])))
    two = [T0 + 10, T0 + 14]  # last_after: the last of two loads
    assert holds(sc.dump_between(1, 2, load)(case([T0 + 5, T0 + 12], loaded=two)))
    assert not holds(sc.dump_between(1, 2, load, last_after=True)(case([T0 + 5, T0 + 12], loaded=two)))
    assert holds(sc.dump_between(1, 2, load, last_after=True)(case([T0 + 5, T0 + 16], loaded=two)))

    def sets(*times, base=T0 + 30):
        def build(rec):
            events = [(t, "seqSched.RowSet", {"row": 0}) for t in times]
            events += [(base, "timeBaseSetter.TimeBaseSet", {"timeBase": "TB_SC_TIME"})] if base else []
            for t, name, args in sorted(events, key=lambda e: e[0]):
                rec.ev(name, t, **args)

        return simple(build)

    rule = sc.last_precedes(("seqSched.RowSet", {"row": 0}), ("timeBaseSetter.TimeBaseSet", {"timeBase": "TB_SC_TIME"}))
    assert holds(rule(sets(T0 + 5, T0 + 20)))
    assert not holds(rule(sets(T0 + 5, T0 + 35)))  # the last set follows the report
    assert not holds(rule(sets(T0 + 5, T0 + 20, base=None)))
    assert not holds(rule(sets()))


def test_t_over_rows():
    rows = sc.t_over_rows()
    assert len(rows) == 16 and {r["fileName"] for r in rows} == {"short2.bin"}
    base = sc.t_base()
    assert [{**r, "fileName": b["fileName"]} for r, b in zip(rows, base)] == base


def test_second_instance_forms():
    def case(run, inst):
        return two_windows(
            lambda rec: rec.cmd(inst + ".SET_ROW", 0xA04, [1, 0, T0 + 30, 0]),
            lambda rec: rec.ev(inst + ".SeqRun", run, row=1),
        )

    assert holds(sc.row1_after_its_set_row_b(case(T0 + 30.3, "seqSchedB")))
    assert not holds(sc.row1_after_its_set_row_b(case(T0 + 33.001, "seqSchedB")))
    assert not holds(sc.row1_after_its_set_row_b(case(T0 + 30.3, "seqSched")))  # the other instance
    assert not holds(sc.row1_after_its_set_row(case(T0 + 30.3, "seqSchedB")))


def test_dump_while_running():
    def case(dumps, inst="seqSched", run=True, done=True):
        def build(rec):
            if run:
                rec.ev(inst + ".SeqRun", T0 + 10, row=0)
            for at in dumps:
                rec.ev(inst + ".TableDumped", at)
            if done:
                rec.ev(inst + ".SeqCompleted", T0 + 30, row=0)

        return simple(build)

    assert holds(sc.dump_while_running(0)(case([T0 + 20, T0 + 40])))
    assert not holds(sc.dump_while_running(0)(case([T0 + 5, T0 + 20])))  # the first dump, before the run
    assert not holds(sc.dump_while_running(0)(case([T0 + 35])))  # after the completion
    assert not holds(sc.dump_while_running(0)(case([T0 + 10])))  # at the run: not inside
    assert not holds(sc.dump_while_running(0)(case([T0 + 30])))  # at the completion
    assert not holds(sc.dump_while_running(0)(case([])))
    assert not holds(sc.dump_while_running(0)(case([T0 + 20], run=False)))
    assert not holds(sc.dump_while_running(0)(case([T0 + 20], done=False)))
    assert not holds(sc.dump_while_running(1)(case([T0 + 20])))  # another row
    assert holds(sc.dump_while_running(0, "seqSchedB")(case([T0 + 20], "seqSchedB")))
    assert not holds(sc.dump_while_running(0, "seqSchedB")(case([T0 + 20])))


def test_late_ms_below():
    def case(late, runs=1):
        def build(rec):
            for _ in range(runs):
                rec.ev("seqSched.SeqRun", T0 + 10, row=0, lateMs=late)

        return simple(build)

    assert holds(sc.late_ms_below(0, 2000)(case("1999")))
    assert not holds(sc.late_ms_below(0, 2000)(case("2000")))
    assert not holds(sc.late_ms_below(0, 2000)(case(None)))  # an event without the lateness
    assert not holds(sc.late_ms_below(0, 2000)(case("0", runs=2)))  # run twice
    assert not holds(sc.late_ms_below(1, 2000)(case("0")))  # no such row
    assert not holds(sc.late_ms_below(0, 2000, inst="seqSchedB")(case("0")))  # the other instance


def test_late_ms_matches():
    def case(late, run=1025.2, row=2, inst="seqSched"):
        def build(rec):
            rec.cmd("seqSched.SET_ROW", 7, [1, 0, 1030, 0])  # another row
            rec.cmd(inst + ".SET_ROW", 7, [row, 0, 1010, 0])
            rec.ev(inst + ".SeqRun", run, row=row, lateMs=late)

        return simple(build)

    assert holds(sc.late_ms_matches(2, 15000)(case("15000")))
    assert holds(sc.late_ms_matches(2, 15000)(case("16700")))  # 1500 ms off the record
    assert not holds(sc.late_ms_matches(2, 15000)(case("16701")))
    assert not holds(sc.late_ms_matches(2, 15000)(case("14999")))  # below the least
    assert not holds(sc.late_ms_matches(2, 2000)(case("3000")))  # the record shows 15200 ms
    assert not holds(sc.late_ms_matches(2, 2000)(case("17000", run=1029.0)))  # beyond 1500 ms of the record
    assert holds(sc.late_ms_matches(2, 2000, 10000)(case("9999", run=1020.0)))
    assert not holds(sc.late_ms_matches(2, 2000, 10000)(case("10000", run=1020.0)))  # not below the bound
    assert not holds(sc.late_ms_matches(2, 15000)(case(None)))
    assert not holds(sc.late_ms_matches(1, 0)(case("0")))  # row 1 was set and not run
    assert not holds(sc.late_ms_matches(3, 0)(case("15000")))  # no such row
    assert not holds(sc.late_ms_matches(2, 15000, inst="seqSchedB")(case("15000")))
    assert holds(sc.late_ms_matches(2, 15000, inst="seqSchedB")(case("15000", inst="seqSchedB")))


def test_event_after_row_time():
    def case(after, events=1, row=1, inst="seqSched", name="RowWaitExceeded", event_row=None):
        def build(rec):
            rec.cmd("seqSched.SET_ROW", 7, [2, 0, 1000, 0])  # another row
            rec.cmd(inst + ".SET_ROW", 7, [row, 0, 1010, 0])
            for _ in range(events):
                rec.ev(f"{inst}.{name}", 1010 + after, row=row if event_row is None else event_row)

        return simple(build)

    limit = sc.event_after_row_time("RowWaitExceeded", 1, 9.5, 11.5)
    assert holds(limit(case(9.5)))
    assert holds(limit(case(11.5)))
    assert not holds(limit(case(9.4)))  # early: before the limit
    assert not holds(limit(case(11.6)))  # late
    assert not holds(limit(case(10, events=0)))
    assert not holds(limit(case(10, events=2)))
    assert not holds(limit(case(10, row=3)))  # another row's event
    assert not holds(limit(case(10, event_row=2)))  # the row is set; the event names another row
    assert not holds(limit(case(10, name="RowWaiting")))  # another event
    assert not holds(limit(case(10, inst="seqSchedB")))  # the other instance
    open_low = sc.event_after_row_time("RowWaitExceeded", 1, 11.5, 14, low_open=True, inst="seqSchedB")
    assert not holds(open_low(case(11.5, inst="seqSchedB")))  # more than, not at least
    assert holds(open_low(case(11.6, inst="seqSchedB")))
    assert not holds(open_low(case(12)))
    waiting = sc.event_after_row_time("RowWaiting", 1, 0, 2)
    assert holds(waiting(case(0, name="RowWaiting")))
    assert not holds(waiting(case(-0.1, name="RowWaiting")))  # before the row's time
    assert not holds(waiting(case(2.1, name="RowWaiting")))


def test_param_set_ok():
    OPCODE = 0x10000A0E

    def case(raw="['10']", done=T0 + 2, run=T0 + 20, error=False, sets=1, other=None, name="MAX_WAIT_SEC", dones=1):
        def build(rec):
            for _ in range(sets):
                rec.cmd(f"seqSched.{name}_PRM_SET", OPCODE, raw=raw)
            if other:
                rec.ev("cmdDisp.OpCodeCompleted", T0 + 2, f"Opcode 0x{other:x} completed")
            if done is not None:
                for _ in range(dones):
                    rec.ev("cmdDisp.OpCodeCompleted", done, "Opcode 0x10000a0e completed")
            if error:
                rec.ev("cmdDisp.OpCodeError", T0 + 3, "Opcode 0x10000a0e completed with error EXECUTION_ERROR")
            if run is not None:
                rec.ev("seqSched.SeqRun", run, row=0)

        return simple(build)

    before = sc.param_set_ok("seqSched", "MAX_WAIT_SEC", 10, before_run=0)
    assert holds(before(case()))
    assert not holds(before(case(raw="['12']")))  # another value
    assert not holds(before(case(raw="['10', '10']")))
    assert not holds(before(case(raw="not a list")))
    assert not holds(before(case(done=None)))  # not reported complete
    assert not holds(before(case(done=None, other=0x10000A0)))  # another opcode completed
    assert not holds(before(case(error=True)))
    assert not holds(before(case(sets=2)))
    assert not holds(before(case(sets=0)))
    assert not holds(before(case(done=T0 + 21)))  # completed after the run
    assert not holds(before(case(done=T0 + 20)))  # at the time tag of the run: not before
    assert not holds(before(case(dones=2)))  # reported complete twice
    assert not holds(before(case(run=None)))
    assert not holds(before(case(name="LATE_TOLERANCE_SEC")))  # another parameter
    assert not holds(sc.param_set_ok("seqSchedB", "MAX_WAIT_SEC", 10, before_run=0)(case()))
    restored = sc.param_set_ok("seqSched", "MAX_WAIT_SEC", 0)
    assert holds(restored(case(raw="['0']", run=None)))
    assert not holds(restored(case(run=None)))  # left at 10
