"""SeqScheduler system test L2-8 (plan.json)."""
import pytest

from seqsched_common import *  # noqa: F401,F403


@pytest.mark.req(*reqs("016 013 012 019 020"))
def test_L2_8(window, send, bench, check, require):
    with window(262, 263):
        require("STD")
        standard_requires(require, fresh=True)
        bench.action("write_T_BASE")
        send("Ref.seqSched.LOAD_TABLE")
        send("Ref.seqSched.SET_ROW_ENABLED", [0, "ENABLED"])
        send("Ref.seqSched.SET_ROW_ENABLED", [1, "ENABLED"])
        send("Ref.seqSched.SET_ROW_ENABLED", [2, "ENABLED"])
        base = fsw_now(
            bench
        )  # one reading for the rows below: their spacing does not depend on the commands
        send(
            "Ref.seqSched.SET_ROW",
            [2, row_time(base, 42), "ABSOLUTE", "short2.bin", "SKIP_WHEN_RUNNING"],
        )
        send(
            "Ref.seqSched.SET_ROW",
            [1, row_time(base, 20), "ABSOLUTE", "short.bin", "SKIP_WHEN_RUNNING"],
        )
        send(
            "Ref.seqSched.SET_ROW",
            [0, row_time(base, 14), "ABSOLUTE", "long.bin", "WAIT_FOR_RUNNING"],
        )
        bench.wait(16)
        bench.action("count_dp")
        send("Ref.seqSched.DUMP_TABLE")
        bench.wait_event("dpWriter.FileWritten")
        bench.action("read_dp")
        bench.wait(34)
        send("Ref.seqSched.DUMP_TABLE")
        bench.wait_event("dpWriter.FileWritten")
        bench.action("read_dp")
        bracket(bench)
        require(SET_AHEAD, rows_set_ahead)
        check("ABS")
        check("event seqSched.SeqRun(row=0, fileName=long.bin) count == 1")
        check("event seqSched.RowSkippedBusy(row=1, runningRow=0) count == 1")
        check("event seqSched.SeqRun(row=1) count == 0")
        check("event schedSeq.CS_SequenceLoaded(fileName=short.bin) count == 0")
        check("event schedSeq.CS_SequenceComplete(fileName=long.bin) count == 1")
        check("event schedSeq.CS_SequenceCanceled count == 0")
        check("event seqSched.SeqCompleted(row=0, response=OK) count == 1")
        check("event seqSched.SeqRun(row=2, fileName=short2.bin) count == 1")
        check("event schedSeq.CS_SequenceComplete(fileName=short2.bin) count == 1")
        check("event seqSched.RowSkippedBusy count == 1")
        check("event seqSched.RowLate count == 0")
        check("last(seqSched.RowsSkipped) == 1")
        check("last(seqSched.RowsExecuted) == 2")
        check(
            "a SeqSched sample time-tagged between SeqRun(row=0) and SeqCompleted(row=0) holds RowsWaiting == 0 "
            "and RunningRow == 0",
            sample_while_running(0, 0),
        )
        check("event seqSched.TableDumped count == 2")
        require(NEW_PRODUCTS, new_products(2))
        check(
            "the first seqSched.TableDumped event lies between SeqRun(row=0) and SeqCompleted(row=0)",
            dump_while_running(0),
        )
        check(
            "the data product file dumped while long.bin runs decodes to row 0 EXECUTING and row 2 PENDING",
            product_states(0, 2, {0: "EXECUTING", 2: "PENDING"}, None),
        )
        check(
            "the data product file dumped after the last completion decodes to rows 0 and 2 EXECUTED, row 1 SKIPPED "
            "and every other row PENDING",
            product_states(1, 2, {0: "EXECUTED", 1: "SKIPPED", 2: "EXECUTED"}),
        )
