"""SeqScheduler system test L2-18 (plan.json)."""
import pytest

from seqsched_common import *  # noqa: F401,F403


@pytest.mark.req(*reqs("063 032 051 030 031 005"))
def test_L2_18(window, send, bench, check, require):
    bench.action("remove_files")
    try:
        with window(340, 341):
            require("STD")
            standard_requires(require, fresh=True)
            bench.action("write_T_BASE")
            send("Ref.seqSched.LOAD_TABLE")
            bench.action("count_dp")
            send(
                "Ref.seqSched.SET_ROW",
                [1, abs_time(bench, 45), "ABSOLUTE", "short.bin", "WAIT_FOR_RUNNING"],
            )
            send(
                "Ref.seqSched.SET_ROW",
                [0, abs_time(bench, 12), "ABSOLUTE", "long.bin", "WAIT_FOR_RUNNING"],
            )
            bench.wait(17)
            send("Ref.seqSched.CLEAR_TABLE")
            send("Ref.seqSched.DUMP_TABLE")
            bench.wait_event("dpWriter.FileWritten")
            bench.action("read_dp")
            bench.action("copy_table")
            bench.action("compare_after_clear")
            bench.wait(35)
            send("Ref.seqSched.DUMP_TABLE")
            bench.wait_event("dpWriter.FileWritten")
            bench.action("read_dp")
            send("Ref.seqSched.SAVE_TABLE")
            bench.action("read_table")
            send(
                "Ref.seqSched.SET_ROW",
                [3, abs_time(bench, 10), "ABSOLUTE", "short.bin", "WAIT_FOR_RUNNING"],
            )
            send("Ref.seqSched.LOAD_TABLE")
            bench.wait(14)
            send("Ref.seqSched.DUMP_TABLE")
            bench.wait_event("dpWriter.FileWritten")
            bench.action("read_dp")
            bracket(bench)
            require(SET_AHEAD, rows_set_ahead)
            check("event seqSched.SeqRun(row=0, fileName=long.bin) count == 1")
            require(CLEAR_WHILE_RUNNING, clear_step_while_running)
            check("event seqSched.TableCleared(rows=16) count == 1")
            check("event seqSched.TableCleared count == 1")
            check("event seqSched.SeqCancelled count == 0")
            check("event schedSeq.CS_SequenceCanceled count == 0")
            check("event schedSeq.CS_SequenceComplete(fileName=long.bin) count == 1")
            check("event seqSched.SeqCompleted(row=0, response=OK) count == 1")
            check(
                "event seqSched.TableCleared precedes event seqSched.SeqCompleted(row=0)"
            )
            check("event seqSched.SeqDoneUnexpected count == 0")
            check(
                "every sample of seqSched.RowsExecuted, seqSched.RowsPending and seqSched.RowsSkipped between "
                "event seqSched.SeqCompleted(row=0) and event seqSched.TableSaved == 0, and at least 5 samples lie "
                "between them",
                samples_between(
                    (
                        "seqSched.RowsPending",
                        "seqSched.RowsExecuted",
                        "seqSched.RowsSkipped",
                    ),
                    ("seqSched.SeqCompleted", {"row": 0}),
                    ("seqSched.TableSaved", {}),
                    0,
                    5,
                ),
            )
            require(NEW_PRODUCTS, new_products(3))
            check(
                "first data product file decodes to 16 empty rows: empty file name, not enabled, PENDING, zero "
                "time, ABSOLUTE, WAIT_FOR_RUNNING",
                product_n(0, 3, empty_rows(), ALL_PENDING),
            )
            check(
                "the data product file dumped after long.bin completed and before the save decodes to 16 empty "
                "rows, all PENDING",
                product_n(1, 3, empty_rows(), ALL_PENDING),
            )
            check(
                "the second seqSched.TableDumped event lies between event seqSched.SeqCompleted(row=0) and event "
                "seqSched.TableSaved",
                dump_between(1, 3, ("seqSched.SeqCompleted", {"row": 0}), ("seqSched.TableSaved", {})),
            )
            check(
                "file seq_sched.after_clear == T-BASE, byte for byte",
                compared("compare_after_clear", ["T-BASE"]),
            )
            check("event seqSched.SeqRun(row=1) count == 0")
            check("event seqSched.SeqRun count == 1")
            check("event seqSched.RowLate count == 0")
            check("event seqSched.RowSkippedDisabled count == 0")
            check("event seqSched.TableSaved(rows=0) count == 1")
            check("event seqSched.TableSaved count == 1")
            check(
                "table file on the bench file system after SAVE_TABLE: valid checksum, zero rows",
                table_file_rows("read_table", 0),
            )
            check("event seqSched.TableLoaded(rows=0) count == 1")
            check(
                "event seqSched.RowSet(row=3) precedes event seqSched.TableLoaded(rows=0)"
            )
            check("event seqSched.SeqRun(row=3) count == 0")
            check(
                "last data product file decodes to 16 empty rows, all PENDING",
                product_n(2, 3, empty_rows(), ALL_PENDING),
            )
            check("event seqSched.TableDumped count == 3")
            check("event seqSched.TableLoaded count == 2")
            check("event seqSched.TableLoadFailed count == 0")
            check("event seqSched.CmdRejected count == 0")
            check("last(seqSched.RowsPending) == 0")
            check("last(seqSched.RowsExecuted) == 0")
            check("last(seqSched.RowsSkipped) == 0")
            check("last(seqSched.NextRow) == 16")
            check("last(seqSched.TableLoaded) == True")
    finally:
        with window(341, 342):
            require("both markers present")
            require(RECEIVED, received_in_time)
            require(NOT_STALLED, not_stalled)
            bench.action("write_T_BASE")
            send("Ref.seqSched.LOAD_TABLE")
            bracket(bench)
            check("event seqSched.TableLoaded(rows=16) count == 1")
