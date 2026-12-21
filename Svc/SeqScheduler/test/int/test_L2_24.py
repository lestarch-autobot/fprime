"""SeqScheduler system test L2-24 (plan.json)."""
import pytest

from seqsched_common import *  # noqa: F401,F403


@pytest.mark.req(*reqs("075 074 077 014 019"))
def test_L2_24(window, send, bench, check, require):
    try:
        with window(420, 421):
            require("STD")
            standard_requires(require, fresh=True)
            bench.action("write_T_BASE")
            send("Ref.seqSched.LOAD_TABLE")
            send("Ref.seqSched.MAX_WAIT_SEC_PRM_SET", [10])
            send("Ref.seqSched.SET_ROW_ENABLED", [0, "ENABLED"])
            send("Ref.seqSched.SET_ROW_ENABLED", [1, "ENABLED"])
            send("Ref.seqSched.SET_ROW_ENABLED", [2, "ENABLED"])
            base = fsw_now(bench)  # one reading for the three rows
            send(
                "Ref.seqSched.SET_ROW",
                [2, row_time(base, 35), "ABSOLUTE", "short2.bin", "WAIT_FOR_RUNNING"],
            )
            send(
                "Ref.seqSched.SET_ROW",
                [1, row_time(base, 20), "ABSOLUTE", "short.bin", "WAIT_FOR_RUNNING"],
            )
            send(
                "Ref.seqSched.SET_ROW",
                [0, row_time(base, 18), "ABSOLUTE", "long.bin", "WAIT_FOR_RUNNING"],
            )
            bench.wait(50)
            bench.action("count_dp")
            send("Ref.seqSched.DUMP_TABLE")
            bench.wait_event("dpWriter.FileWritten")
            bench.action("read_dp")
            bracket_both(bench)
            require(SET_AHEAD, rows_set_ahead)
            check("event seqSched.SeqRun(row=0, fileName=long.bin) count == 1")
            check("event seqSched.RowWaiting(row=1, runningRow=0) count == 1")
            check("event seqSched.RowWaiting(row=2, runningRow=0) count == 1")
            check("event seqSched.RowWaiting count == 2")
            check("event seqSched.RowWaitExceeded(row=1) count == 1")
            check("event seqSched.RowWaitExceeded count == 1")
            check(
                "event seqSched.RowWaitExceeded(row=1) is time-tagged at least 9.5 s and at most 11.5 s after the time "
                "set in row 1",
                event_after_row_time("RowWaitExceeded", 1, 9.5, 11.5, low_open=False),
            )
            check(
                "event seqSched.RowWaiting(row=1) precedes event seqSched.RowWaitExceeded(row=1)"
            )
            check(
                "event seqSched.RowWaitExceeded(row=1) precedes event seqSched.SeqCompleted(row=0)"
            )
            check("event seqSched.SeqRun(row=1) count == 0")
            check("event seqSched.SeqCompleted(row=0, response=OK) count == 1")
            check("event seqSched.SeqRun(row=2, fileName=short2.bin) count == 1")
            check(
                "event seqSched.SeqCompleted(row=0) precedes event seqSched.SeqRun(row=2)"
            )
            check("event seqSched.SeqCompleted(row=2, response=OK) count == 1")
            check(
                "lateMs of seqSched.SeqRun(row=2) is at least 2000, below 10000 and within 1500 of the FSW time "
                "tag of that event less the time set in row 2",
                late_ms_matches(2, 2000, 10000),
            )
            check("event seqSched.SeqRun count == 2")
            check("event seqSched.RowLate count == 0")
            check("event seqSched.SeqFailed count == 0")
            check("last(seqSched.RowsSkipped) == 1")
            check("last(seqSched.RowsWaiting) == 0")
            check("event seqSched.SeqCompleted(row=2) precedes event seqSched.TableDumped")
            require(NEW_PRODUCTS, new_products(1))
            check(
                "the data product file dumped after short2.bin completed decodes to rows 0 and 2 EXECUTED, "
                "row 1 SKIPPED and every other row PENDING",
                product_states(0, 1, {0: "EXECUTED", 1: "SKIPPED", 2: "EXECUTED"}),
            )
            check(
                "the command Ref.seqSched.MAX_WAIT_SEC_PRM_SET(10) completed with OK before SeqRun(row=0)",
                param_set_ok("seqSched", "MAX_WAIT_SEC", 10, before_run=0),
            )
            check("event seqSchedB.SeqRun count == 0")
            check(
                "event seqSched.RowWaiting(row=1) is time-tagged no earlier than the time set in row 1 and at most "
                "2 s after it",
                event_after_row_time("RowWaiting", 1, 0, 2),
            )
            check(
                "event seqSched.RowWaiting(row=2) is time-tagged no earlier than the time set in row 2 and at most "
                "2 s after it",
                event_after_row_time("RowWaiting", 2, 0, 2),
            )
            check(
                "event seqSched.RowWaiting(row=2) precedes event seqSched.SeqCompleted(row=0)"
            )
    finally:
        with window(421, 422):
            require("both markers present")
            send("Ref.seqSched.MAX_WAIT_SEC_PRM_SET", [0])
            bench.action("write_T_BASE")
            send("Ref.seqSched.LOAD_TABLE")
            bracket_both(bench)
            check(
                "the command Ref.seqSched.MAX_WAIT_SEC_PRM_SET(0) completed with OK",
                param_set_ok("seqSched", "MAX_WAIT_SEC", 0),
            )
            check("event seqSched.TableLoaded(rows=16) count == 1")
