"""SeqScheduler system test L2-25 (plan.json)."""
import pytest

from seqsched_common import *  # noqa: F401,F403


@pytest.mark.req(*reqs("075 074 077 042"))
def test_L2_25(window, send, bench, check, require):
    try:
        with window(430, 431):
            require("STD")
            standard_requires(require, fresh=True)
            bench.action("write_T_BASE_B")
            send("Ref.seqSchedB.LOAD_TABLE")
            send("Ref.seqSchedB.MAX_WAIT_SEC_PRM_SET", [12])
            send("Ref.seqSchedB.SET_ROW_ENABLED", [0, "ENABLED"])
            send("Ref.seqSchedB.SET_ROW_ENABLED", [1, "ENABLED"])
            send("Ref.seqSchedB.SET_ROW_ENABLED", [2, "ENABLED"])
            base = fsw_now(bench)  # one reading for the three rows
            send(
                "Ref.seqSchedB.SET_ROW",
                [2, row_time(base, 35), "ABSOLUTE", "short2.bin", "WAIT_FOR_RUNNING"],
            )
            send(
                "Ref.seqSchedB.SET_ROW",
                [1, row_time(base, 20), "ABSOLUTE", "short.bin", "WAIT_FOR_RUNNING"],
            )
            send(
                "Ref.seqSchedB.SET_ROW",
                [0, row_time(base, 18), "ABSOLUTE", "long.bin", "WAIT_FOR_RUNNING"],
            )
            bench.wait(50)
            bench.action("count_dp")
            send("Ref.seqSchedB.DUMP_TABLE")
            bench.wait_event("dpWriter.FileWritten")
            bench.action("read_dp")
            bracket_both(bench)
            require(SET_AHEAD, rows_set_ahead)
            check("event seqSchedB.SeqRun(row=0, fileName=long.bin) count == 1")
            check("event seqSchedB.RowWaiting(row=1, runningRow=0) count == 1")
            check("event seqSchedB.RowWaiting(row=2, runningRow=0) count == 1")
            check("event seqSchedB.RowWaiting count == 2")
            check("event seqSchedB.RowWaitExceeded(row=1) count == 1")
            check("event seqSchedB.RowWaitExceeded count == 1")
            check(
                "event seqSchedB.RowWaitExceeded(row=1) is time-tagged more than 11.5 s and at most 14 s after the time "
                "set in row 1",
                event_after_row_time("RowWaitExceeded", 1, 11.5, 14, low_open=True, inst="seqSchedB"),
            )
            check(
                "event seqSchedB.RowWaiting(row=1) precedes event seqSchedB.RowWaitExceeded(row=1)"
            )
            check(
                "event seqSchedB.RowWaitExceeded(row=1) precedes event seqSchedB.SeqCompleted(row=0)"
            )
            check("event seqSchedB.SeqRun(row=1) count == 0")
            check("event seqSchedB.SeqCompleted(row=0, response=OK) count == 1")
            check("event seqSchedB.SeqRun(row=2, fileName=short2.bin) count == 1")
            check(
                "event seqSchedB.SeqCompleted(row=0) precedes event seqSchedB.SeqRun(row=2)"
            )
            check("event seqSchedB.SeqCompleted(row=2, response=OK) count == 1")
            check(
                "lateMs of seqSchedB.SeqRun(row=2) is at least 2000, below 12000 and within 1500 of the FSW time "
                "tag of that event less the time set in row 2",
                late_ms_matches(2, 2000, 12000, inst="seqSchedB"),
            )
            check("event seqSchedB.SeqRun count == 2")
            check("event seqSchedB.RowLate count == 0")
            check("event seqSchedB.SeqFailed count == 0")
            check("last(seqSchedB.RowsSkipped) == 1")
            check("last(seqSchedB.RowsWaiting) == 0")
            check("event seqSchedB.SeqCompleted(row=2) precedes event seqSchedB.TableDumped")
            require(NEW_PRODUCTS, new_products(1))
            check(
                "the data product file of seqSchedB dumped after short2.bin completed decodes to rows 0 and 2 EXECUTED, "
                "row 1 SKIPPED and every other row PENDING",
                product_states(0, 1, {0: "EXECUTED", 1: "SKIPPED", 2: "EXECUTED"}),
            )
            check(
                "the command Ref.seqSchedB.MAX_WAIT_SEC_PRM_SET(12) completed with OK before SeqRun(row=0)",
                param_set_ok("seqSchedB", "MAX_WAIT_SEC", 12, before_run=0),
            )
            check("event seqSched.SeqRun count == 0")
            check(
                "event seqSchedB.RowWaiting(row=1) is time-tagged no earlier than the time set in row 1 and at most "
                "2 s after it",
                event_after_row_time("RowWaiting", 1, 0, 2, inst="seqSchedB"),
            )
            check(
                "event seqSchedB.RowWaiting(row=2) is time-tagged no earlier than the time set in row 2 and at most "
                "2 s after it",
                event_after_row_time("RowWaiting", 2, 0, 2, inst="seqSchedB"),
            )
            check(
                "event seqSchedB.RowWaiting(row=2) precedes event seqSchedB.SeqCompleted(row=0)"
            )
    finally:
        with window(431, 432):
            require("both markers present")
            send("Ref.seqSchedB.MAX_WAIT_SEC_PRM_SET", [0])
            bench.action("write_T_BASE_B")
            send("Ref.seqSchedB.LOAD_TABLE")
            bracket_both(bench)
            check(
                "the command Ref.seqSchedB.MAX_WAIT_SEC_PRM_SET(0) completed with OK",
                param_set_ok("seqSchedB", "MAX_WAIT_SEC", 0),
            )
            check("event seqSchedB.TableLoaded(rows=16) count == 1")
