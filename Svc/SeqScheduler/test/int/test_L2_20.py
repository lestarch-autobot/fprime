"""SeqScheduler system test L2-20 (plan.json)."""
import pytest

from seqsched_common import *  # noqa: F401,F403


@pytest.mark.req(*reqs("063 051 032 042 072 005 031"))
def test_L2_20(window, send, bench, check, require):
    try:
        with window(360, 361):
            require("STD")
            standard_requires(require, fresh=True)
            bench.action("write_T_BASE")
            send("Ref.seqSched.LOAD_TABLE")
            bench.action("write_T_BASE_B")
            send("Ref.seqSchedB.LOAD_TABLE")
            send(
                "Ref.seqSchedB.SET_ROW",
                [0, abs_time(bench, 12), "ABSOLUTE", "short.bin", "WAIT_FOR_RUNNING"],
            )
            send("Ref.seqSchedB.CLEAR_TABLE")
            bench.action("count_dp")
            send("Ref.seqSchedB.DUMP_TABLE")
            bench.wait_event("dpWriter.FileWritten")
            bench.action("read_dp")
            bench.action("compare_b_cleared")
            bench.wait(16)
            send("Ref.seqSchedB.SAVE_TABLE")
            bench.action("read_table_b")
            send(
                "Ref.seqSchedB.SET_ROW",
                [3, abs_time(bench, 14), "ABSOLUTE", "short.bin", "WAIT_FOR_RUNNING"],
            )
            bench.wait(5)
            send("Ref.seqSchedB.LOAD_TABLE")
            send("Ref.seqSchedB.DUMP_TABLE")
            bench.wait_event("dpWriter.FileWritten")
            bench.action("read_dp")
            bench.wait(18)
            send(
                "Ref.seqSchedB.SET_ROW",
                [
                    2,
                    time_value("TB_WORKSTATION_TIME", YEAR_2100),
                    "ABSOLUTE",
                    "short2.bin",
                    "WAIT_FOR_RUNNING",
                ],
            )
            send("Ref.seqSchedB.SAVE_TABLE")
            bench.action("read_table_b_last")
            bracket_both(bench)
            require(SET_AHEAD, rows_set_ahead)
            check("event seqSchedB.TableCleared(rows=16) count == 1")
            check("event seqSchedB.TableCleared count == 1")
            check("event seqSchedB.RowSet(row=0) precedes event seqSchedB.TableCleared")
            check(
                "every sample of seqSchedB.RowsPending between event seqSchedB.TableCleared and event "
                "seqSchedB.TableSaved == 0, and at least 10 samples lie between them",
                samples_between(
                    ("seqSchedB.RowsPending",),
                    ("seqSchedB.TableCleared", {}),
                    ("seqSchedB.TableSaved", {}),
                    0,
                    10,
                ),
            )
            check("event seqSchedB.SeqRun count == 0")
            check("event schedSeqB.CS_SequenceLoaded count == 0")
            check("event seqSchedB.RowLate count == 0")
            check("event seqSchedB.RowSkippedDisabled count == 0")
            check("event seqSchedB.TableSaved(rows=0) count == 1")
            check("event seqSchedB.TableSaved(rows=3) count == 1")
            check("event seqSchedB.TableSaved count == 2")
            check(
                "event seqSchedB.TableSaved(rows=0) precedes event seqSchedB.TableSaved(rows=3)"
            )
            check(
                "table file of Ref.seqSchedB on the bench file system after the first SAVE_TABLE: valid checksum, "
                "zero rows",
                table_file_rows("read_table_b", 0),
            )
            check(
                "table file of Ref.seqSchedB on the bench file system after the second SAVE_TABLE: valid checksum, "
                "83 bytes, three rows: rows 0 and 1 empty, row 2 as set",
                table_ends_at_row_2,
            )
            check(
                "every sample of seqSchedB.RowsPending between the last event seqSchedB.TableLoaded and event "
                "seqSchedB.RowSet(row=2) == 0, and at least 5 samples lie between them",
                samples_after_last(
                    ("seqSchedB.RowsPending",),
                    ("seqSchedB.TableLoaded", {}),
                    ("seqSchedB.RowSet", {"row": 2}),
                    0,
                    5,
                ),
            )
            require(
                "at least 2 SeqSchedB samples lie between event seqSchedB.RowSet(row=3) and the last event "
                "seqSchedB.TableLoaded",
                enough_samples_between(
                    "seqSchedB.RowsPending",
                    ("seqSchedB.RowSet", {"row": 3}),
                    ("seqSchedB.TableLoaded", {}),
                    2,
                ),
            )
            check(
                "every sample of seqSchedB.RowsPending between event seqSchedB.RowSet(row=3) and the last event "
                "seqSchedB.TableLoaded == 1",
                samples_between(
                    ("seqSchedB.RowsPending",),
                    ("seqSchedB.RowSet", {"row": 3}),
                    ("seqSchedB.TableLoaded", {}),
                    1,
                    0,
                    last_of=True,
                ),
            )
            check("event seqSchedB.TableLoaded(rows=0) count == 1")
            check("event seqSchedB.TableDumped count == 2")
            require(NEW_PRODUCTS, new_products(2))
            check(
                "first data product file of seqSchedB, dumped after the clear, decodes to 16 empty rows: empty file "
                "name, not enabled, PENDING, zero time, ABSOLUTE, WAIT_FOR_RUNNING",
                product_n(0, 2, empty_rows(), ALL_PENDING),
            )
            check(
                "table file of Ref.seqSchedB after the clear and before the save == T-BASE-B, byte for byte",
                compared("compare_b_cleared", ["T-BASE-B"]),
            )
            check(
                "second data product file of seqSchedB, dumped after the load of the file of zero rows, decodes to 16 "
                "empty rows, all PENDING",
                product_n(1, 2, empty_rows(), ALL_PENDING),
            )
            check("event seqSchedB.TableLoaded count == 2")
            check("event seqSchedB.TableLoadFailed count == 0")
            check("event seqSchedB.CmdRejected count == 0")
            check("last(seqSchedB.RowsPending) == 1")
            check("last(seqSchedB.RowsExecuted) == 0")
            check("last(seqSchedB.RowsSkipped) == 0")
            check("last(seqSchedB.NextRow) == 2")
            check("event seqSched.TableLoaded(rows=16) count == 1")
            check("event seqSched.TableCleared count == 0")
            check("last(seqSched.RowsPending) == 16")
            check("event seqSched.SeqRun count == 0")
            check("last(seqSched.Enabled) == ENABLED")
            require("SeqSchedB samples >= 2", samples_b)
    finally:
        with window(361, 362):
            require("both markers present")
            require(RECEIVED, received_in_time)
            require(NOT_STALLED, not_stalled)
            bench.action("write_T_BASE_B")
            send("Ref.seqSchedB.LOAD_TABLE")
            bracket_both(bench)
            check("event seqSchedB.TableLoaded(rows=16) count == 1")
