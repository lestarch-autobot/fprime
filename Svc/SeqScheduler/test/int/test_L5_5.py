"""SeqScheduler system test L5-5 (plan.json)."""
import pytest

from seqsched_common import *  # noqa: F401,F403


@pytest.mark.req(*reqs("065 066 067 064 052 031"))
def test_L5_5(window, send, bench, check, require):
    bench.action("remove_files")
    try:
        with window(540, 541):
            require("STD-ERR")
            standard_requires(require)
            bench.action("write_T_BASE")
            bench.action("write_T_TRUNC")
            bench.action("write_T_BADSUM")
            bench.action("write_T_OVER")
            bench.action("write_T_NOSEQ")
            send("Ref.seqSched.LOAD_TABLE")
            bench.action("count_dp")
            send(
                "Ref.seqSched.SET_ROW",
                [
                    2,
                    time_value("TB_WORKSTATION_TIME", YEAR_2100),
                    "ABSOLUTE",
                    "short2.bin",
                    "SKIP_WHEN_RUNNING",
                ],
            )
            send("Ref.seqSched.VALIDATE_TABLE", ["missing.tbl"])
            send("Ref.seqSched.VALIDATE_TABLE", ["t_trunc.tbl"])
            send("Ref.seqSched.VALIDATE_TABLE", ["t_badsum.tbl"])
            send("Ref.seqSched.VALIDATE_TABLE", ["t_over.tbl"])
            send("Ref.seqSched.VALIDATE_TABLE", ["t_noseq.tbl"])
            send("Ref.seqSched.DUMP_TABLE")
            bench.wait_event("dpWriter.FileWritten")
            bench.action("read_dp")
            send("Ref.seqSched.TABLE_FILE_PRM_SET", ["t_over.tbl"])
            send("Ref.seqSched.LOAD_TABLE")
            send("Ref.seqSched.DUMP_TABLE")
            bench.wait_event("dpWriter.FileWritten")
            bench.action("read_dp")
            bracket(bench)
            bench.action("compare_faulty")
            require(SET_AHEAD, rows_set_ahead)
            check("event cmdDisp.OpCodeError count == 5")
            check(
                "event seqSched.TableValidationFailed(fileName=missing.tbl, reason=OPEN) count == 1"
            )
            check(
                "event seqSched.TableValidationFailed(fileName=t_trunc.tbl, reason=CHECKSUM) count == 1"
            )
            check(
                "event seqSched.TableValidationFailed(fileName=t_badsum.tbl, reason=CHECKSUM) count == 1"
            )
            check("event seqSched.TableValidationFailed count == 3")
            check(
                "event seqSched.TableValidationRowsOver(fileName=t_over.tbl, fileRows=17, tableRows=16) count == 1"
            )
            check("event seqSched.TableValidationRowsOver count == 1")
            check(
                "event seqSched.TableValidationSeqFileNotOpened(row=0, fileName=nosuch0.bin, status=DOESNT_EXIST) count == 1"
            )
            check(
                "event seqSched.TableValidationSeqFileNotOpened(row=1, fileName=nosuch1.bin, status=DOESNT_EXIST) count == 1"
            )
            check(
                "event seqSched.TableValidationSeqFileNotOpened(row=2, fileName=nosuch2.bin, status=DOESNT_EXIST) count == 1"
            )
            check(
                "event seqSched.TableValidationSeqFileNotOpened(row=3, fileName=nosuch3.bin, status=DOESNT_EXIST) count == 1"
            )
            check("event seqSched.TableValidationSeqFileNotOpened(row=4) count == 0")
            check("event seqSched.TableValidationSeqFileNotOpened count == 4")
            check(
                "event seqSched.TableValidationSeqFilesNotReported(count=2) count == 1"
            )
            check("event seqSched.TableValidationSeqFilesNotReported count == 1")
            check("event seqSched.TableValidated count == 0")
            check("event seqSched.TableLoaded count == 2")
            check(
                "event seqSched.TableDumped precedes the last event seqSched.TableLoaded",
                precedes_last(
                    ("seqSched.TableDumped", {}), ("seqSched.TableLoaded", {})
                ),
            )
            check(
                "event seqSched.TableFileRowsDropped(fileRows=17, tableRows=16) count == 1"
            )
            check("event seqSched.TableLoaded(fileName=t_over.tbl, rows=16) count == 1")
            check("event seqSched.TableLoadFailed count == 0")
            check("event seqSched.TableFileMissing count == 0")
            check("event seqSched.CmdRejected count == 0")
            check("event seqSched.SeqRun count == 0")
            require(NEW_PRODUCTS, new_products(2))
            check(
                "first data product file decodes to T-BASE with row 2 as set by its SET_ROW command: short2.bin, "
                "SKIP_WHEN_RUNNING, enabled; all rows PENDING",
                product_n(0, 2, t_base_row2(), ALL_PENDING),
            )
            check("event seqSched.TableDumped count == 2")
            check(
                "the second seqSched.TableDumped event follows event seqSched.TableLoaded(fileName=t_over.tbl)",
                dump_between(1, 2, ("seqSched.TableLoaded", {"fileName": "t_over.tbl"})),
            )
            check(
                "the data product file dumped after the load of t_over.tbl decodes to the first 16 rows of "
                "T-OVER, each naming short2.bin, all PENDING; the 17th row of the file names short.bin",
                product_n(1, 2, t_over_rows(), ALL_PENDING),
            )
            check(
                "files seq_sched.tbl, t_trunc.tbl, t_badsum.tbl, t_over.tbl and t_noseq.tbl on the bench file "
                "system are byte for byte as written",
                compared(
                    "compare_faulty",
                    ["T-BASE", "T-TRUNC", "T-BADSUM", "T-OVER", "T-NOSEQ"],
                ),
            )
            check("last(seqSched.TableLoaded) == True")
            check("last(seqSched.RowsPending) == 16")
    finally:
        with window(541, 542):
            require("both markers present")
            require(RECEIVED, received_in_time)
            require(NOT_STALLED, not_stalled)
            send("Ref.seqSched.TABLE_FILE_PRM_SET", ["seq_sched.tbl"])
            send("Ref.seqSched.LOAD_TABLE")
            bracket(bench)
            check(
                "event seqSched.TableLoaded(fileName=seq_sched.tbl, rows=16) count == 1"
            )
