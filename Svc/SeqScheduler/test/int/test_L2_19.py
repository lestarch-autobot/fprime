"""SeqScheduler system test L2-19 (plan.json)."""
import pytest

from seqsched_common import *  # noqa: F401,F403


@pytest.mark.req(*reqs("064 068 031"))
def test_L2_19(window, send, bench, check, require):
    with window(350, 351):
        require("STD")
        standard_requires(require, fresh=True)
        bench.action("write_T_BASE")
        bench.action("write_T_OTHER")
        send("Ref.seqSched.LOAD_TABLE")
        bench.action("count_dp")
        send(
            "Ref.seqSched.SET_ROW",
            [2, abs_time(bench, 14), "ABSOLUTE", "short2.bin", "SKIP_WHEN_RUNNING"],
        )
        send("Ref.seqSched.VALIDATE_TABLE", [""])
        send("Ref.seqSched.VALIDATE_TABLE", ["t_other.tbl"])
        send("Ref.seqSched.DUMP_TABLE")
        bench.wait_event("dpWriter.FileWritten")
        bench.action("read_dp")
        bench.wait(18)
        send("Ref.seqSched.VALIDATE_TABLE", [""])
        bracket(bench)
        bench.action("compare_validated")
        require(SET_AHEAD, rows_set_ahead)
        check("ABS")
        check(
            "event seqSched.TableValidated(fileName=seq_sched.tbl, rows=16) count == 2"
        )
        check("event seqSched.TableValidated(fileName=t_other.tbl, rows=16) count == 1")
        check("event seqSched.TableValidated count == 3")
        check("event seqSched.TableValidationFailed count == 0")
        check("event seqSched.TableValidationRowsOver count == 0")
        check("event seqSched.TableValidationSeqFileNotOpened count == 0")
        check("event seqSched.TableValidationSeqFilesNotReported count == 0")
        check("event seqSched.TableLoaded count == 1")
        check("event seqSched.TableLoaded precedes event seqSched.TableValidated")
        require("the data product file decoded was written in this test", new_product)
        check(
            "data product file decodes to T-BASE with row 2 as set by its SET_ROW command: short2.bin, "
            "SKIP_WHEN_RUNNING, enabled; all rows PENDING",
            product_is(t_base_row2(), ALL_PENDING, ROW2_TIME),
        )
        check(
            "table file on the bench file system == T-BASE, and t_other.tbl == T-OTHER, byte for byte",
            compared("compare_validated", ["T-BASE", "T-OTHER"]),
        )
        check("event seqSched.SeqRun(row=2, fileName=short2.bin) count == 1")
        check("event seqSched.SeqRun count == 1")
        check(
            "event seqSched.SeqCompleted(row=2) precedes the last event seqSched.TableValidated",
            precedes_last(
                ("seqSched.SeqCompleted", {"row": 2}), ("seqSched.TableValidated", {})
            ),
        )
        check("event schedSeq.CS_SequenceComplete(fileName=short2.bin) count == 1")
        check("last(seqSched.RowsExecuted) == 1")
        check("last(seqSched.RowsPending) == 15")
        check("last(seqSched.TableLoaded) == True")
