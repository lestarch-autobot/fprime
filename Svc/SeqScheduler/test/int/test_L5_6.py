"""SeqScheduler system test L5-6 (plan.json)."""
import pytest

from seqsched_common import *  # noqa: F401,F403


@pytest.mark.req(*reqs("069 067 040 073 019 041"))
def test_L5_6(window, send, bench, check, require):
    bench.action("remove_files")
    try:
        with window(550, 551):
            require("STD-ERR")
            standard_requires(require)
            bench.action("write_T_NOTIONAL")
            send("Ref.seqSched.LOAD_TABLE")
            send("Ref.seqSched.VALIDATE_TABLE", [""])
            bench.wait(26)
            bench.action("count_dp")
            send("Ref.seqSched.DUMP_TABLE")
            bench.wait_event("dpWriter.FileWritten")
            bench.action("read_dp")
            bracket(bench)
            require(FILE_TIME_AHEAD, file_time_ahead)
            check("event cmdDisp.OpCodeError count == 1")
            check("event seqSched.TableLoaded(rows=16) count == 1")
            check("event seqSched.TableLoadFailed count == 0")
            check("event seqSched.TableFileRowsDropped count == 0")
            check(
                "no event of seqSched of severity WARNING_LO or WARNING_HI lies between the opening marker and "
                "the first event seqSched.TableValidationSeqFileNotOpened",
                no_warning("seqSched", "seqSched.TableValidationSeqFileNotOpened"),
            )
            check(
                "event seqSched.TableLoaded precedes event seqSched.TableValidationSeqFileNotOpened"
            )
            check(
                "event seqSched.TableValidationSeqFileNotOpened(row=0, fileName=notional.bin, status=DOESNT_EXIST) "
                "count == 1"
            )
            check("event seqSched.TableValidationSeqFileNotOpened count == 1")
            check("event seqSched.TableValidated count == 0")
            check("event seqSched.SeqRun(row=0, fileName=notional.bin) count == 1")
            check("event seqSched.SeqRun count == 1")
            check("event seqSched.RowSet count == 0")
            check(
                "row 0 run no earlier than the time written in the table file and no later than 3 s after it",
                run_at_file_time(0, 3),
            )
            check("event schedSeq.CS_FileNotFound(fileName=notional.bin) count == 1")
            check("event schedSeq.CS_SequenceLoaded count == 0")
            check(
                "event seqSched.SeqCompleted(row=0, response=EXECUTION_ERROR) count == 1"
            )
            check(
                "event seqSched.SeqRun(row=0) precedes event seqSched.SeqCompleted(row=0)"
            )
            check("event seqSched.SeqDoneUnexpected count == 0")
            check("event seqSched.RowLate count == 0")
            check("last(seqSched.RowsExecuted) == 0")
            check("last(seqSched.RowsPending) == 15")
            check("last(seqSched.RunningRow) == 16")
            check("event seqSched.TableDumped count == 1")
            require(NEW_PRODUCTS, new_products(1))
            check(
                "the data product file dumped after the completion report decodes to row 0 FAILED and every other "
                "row PENDING",
                product_states(0, 1, {0: "FAILED"}),
            )
            check("event seqSched.SeqFailed(row=0, response=EXECUTION_ERROR) count == 1")
            check("event seqSched.SeqFailed count == 1")
            check("event seqSched.SeqCompleted(row=0) precedes event seqSched.SeqFailed(row=0)")
            check("last(seqSched.RowsFailed) == 1")
            check("last(seqSched.LastExecutedRow) == 0")
            check("last(seqSched.TableLoaded) == True")
    finally:
        with window(551, 552):
            require("both markers present")
            require(RECEIVED, received_in_time)
            require(NOT_STALLED, not_stalled)
            bench.action("write_T_BASE")
            send("Ref.seqSched.LOAD_TABLE")
            bracket(bench)
            check("event seqSched.TableLoaded(rows=16) count == 1")
