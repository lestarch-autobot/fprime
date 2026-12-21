"""SeqScheduler system test L2-13 (plan.json)."""
import pytest

from seqsched_common import *  # noqa: F401,F403


@pytest.mark.req(*reqs("015 042 060 045 013 073"))
def test_L2_13(window, send, bench, check, require):
    with window(295, 296):
        require("STD")
        standard_requires(require, fresh=True)
        bench.action("write_T_BASE_B")
        send("Ref.seqSchedB.LOAD_TABLE")
        send("Ref.seqSchedB.SET_ROW_ENABLED", [0, "ENABLED"])
        send("Ref.seqSchedB.SET_ROW_ENABLED", [1, "ENABLED"])
        send("Ref.seqSchedB.SET_ROW_ENABLED", [2, "ENABLED"])
        send("Ref.seqSchedB.SET_ROW_ENABLED", [3, "ENABLED"])
        send("Ref.seqSchedB.SET_ROW_ENABLED", [4, "ENABLED"])
        base = fsw_now(
            bench
        )  # one reading for the five rows: their spacing does not depend on the commands
        send(
            "Ref.seqSchedB.SET_ROW",
            [4, row_time(base, 30), "ABSOLUTE", "short2.bin", "WAIT_FOR_RUNNING"],
        )
        send(
            "Ref.seqSchedB.SET_ROW",
            [2, row_time(base, 26), "ABSOLUTE", "short.bin", "CANCEL_RUNNING"],
        )
        send(
            "Ref.seqSchedB.SET_ROW",
            [3, row_time(base, 23), "ABSOLUTE", "short.bin", "WAIT_FOR_RUNNING"],
        )
        send(
            "Ref.seqSchedB.SET_ROW",
            [1, row_time(base, 21), "ABSOLUTE", "short.bin", "WAIT_FOR_RUNNING"],
        )
        send(
            "Ref.seqSchedB.SET_ROW",
            [0, row_time(base, 18), "ABSOLUTE", "long.bin", "WAIT_FOR_RUNNING"],
        )
        bench.wait(37)
        bench.action("count_dp")
        send("Ref.seqSchedB.DUMP_TABLE")
        bench.wait_event("dpWriter.FileWritten")
        bench.action("read_dp")
        bracket_both(bench)
        require(SET_AHEAD, rows_set_ahead)
        check("event seqSchedB.SeqRun(row=0, fileName=long.bin) count == 1")
        check("event seqSchedB.SeqCancelled(cancelledRow=0, row=2) count == 1")
        check("event schedSeqB.CS_SequenceCanceled(fileName=long.bin) count == 1")
        check("event schedSeqB.CS_SequenceComplete(fileName=long.bin) count == 0")
        check("event seqSchedB.RowSkippedByCancel(row=1, cancelRow=2) count == 1")
        check("event seqSchedB.RowSkippedByCancel(row=3, cancelRow=2) count == 1")
        check("event seqSchedB.RowSkippedByCancel count == 2")
        check("event seqSchedB.SeqRun(row=1) count == 0")
        check("event seqSchedB.SeqRun(row=3) count == 0")
        check("event seqSchedB.SeqRun(row=2, fileName=short.bin) count == 1")
        check("event seqSchedB.SeqRun(row=4, fileName=short2.bin) count == 1")
        check("event schedSeqB.CS_SequenceComplete(fileName=short.bin) count == 1")
        check("event schedSeqB.CS_SequenceComplete(fileName=short2.bin) count == 1")
        check(
            "event seqSchedB.SeqCancelled(row=2) precedes event seqSchedB.SeqRun(row=2)"
        )
        check(
            "event seqSchedB.SeqCompleted(row=2) precedes event seqSchedB.SeqRun(row=4)"
        )
        check("event seqSchedB.SeqCompleted(row=2, response=OK) count == 1")
        check("event seqSchedB.SeqCompleted(row=4, response=OK) count == 1")
        check("event seqSchedB.SeqCancelled count == 1")
        check("last(seqSchedB.RowsSkipped) == 2")
        check("last(seqSchedB.RowsExecuted) == 2")
        check("last(seqSchedB.RowsWaiting) == 0")
        check(
            "event seqSchedB.SeqCompleted(row=0, response=EXECUTION_ERROR) count == 1"
        )
        check(
            "event seqSchedB.SeqCompleted(row=0) precedes event seqSchedB.SeqRun(row=2)"
        )
        check("event seqSched.SeqRun count == 0")
        check("event seqSched.SeqCancelled count == 0")
        check("event seqSched.RowSkippedByCancel count == 0")
        check("event schedSeq.CS_SequenceCanceled count == 0")
        check("event seqSchedB.TableDumped count == 1")
        check(
            "event seqSchedB.SeqCompleted(row=4) precedes event seqSchedB.TableDumped"
        )
        require(NEW_PRODUCTS, new_products(1))
        check(
            "the data product file of seqSchedB dumped after short2.bin completed decodes to row 0 FAILED, rows 2 and 4 "
            "EXECUTED, rows 1 and 3 SKIPPED and every other row PENDING",
            product_states(0, 1, {0: "FAILED", 1: "SKIPPED", 2: "EXECUTED", 3: "SKIPPED", 4: "EXECUTED"}),
        )
        require("SeqSchedB samples >= 2", samples_b)
        check("event seqSchedB.SeqFailed(row=0, response=EXECUTION_ERROR) count == 1")
        check("event seqSchedB.SeqFailed count == 1")
        check("last(seqSchedB.RowsFailed) == 1")
        check("event seqSched.SeqFailed count == 0")
        check("event seqSchedB.RowWaiting(row=1, runningRow=0) count == 1")
        check("event seqSchedB.RowWaiting(row=3, runningRow=0) count == 1")
