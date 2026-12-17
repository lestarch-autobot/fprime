"""SeqScheduler system test L5-8 (plan.json)."""
import pytest

from seqsched_common import *  # noqa: F401,F403


@pytest.mark.req(*reqs("071 003 065"))
def test_L5_8(window, send, bench, check, require):
    for table in ("LONGNAME", "BADMODE", "BADENABLED", "EXTRA", "V1"):
        bench.action("write_T_" + table)
    bench.action("check_sealed")
    try:
        with window(580, 581):
            require(
                "each of the five faulty files has a checksum that matches its bytes at the opening marker",
                sealed_files,
            )
            require("STD-ERR")
            standard_requires(require, fresh=True)
            bench.action("write_T_BASE")
            send("Ref.seqSched.LOAD_TABLE")
            send(
                "Ref.seqSched.SET_ROW",
                [0, abs_time(bench, 30), "ABSOLUTE", "short.bin", "WAIT_FOR_RUNNING"],
            )
            send("Ref.seqSched.VALIDATE_TABLE", ["t_longname.tbl"])
            send("Ref.seqSched.TABLE_FILE_PRM_SET", ["t_longname.tbl"])
            send("Ref.seqSched.LOAD_TABLE")
            send("Ref.seqSched.TABLE_FILE_PRM_SET", ["t_badmode.tbl"])
            send("Ref.seqSched.LOAD_TABLE")
            send("Ref.seqSched.TABLE_FILE_PRM_SET", ["t_badenabled.tbl"])
            send("Ref.seqSched.LOAD_TABLE")
            send("Ref.seqSched.TABLE_FILE_PRM_SET", ["t_extra.tbl"])
            send("Ref.seqSched.LOAD_TABLE")
            send("Ref.seqSched.TABLE_FILE_PRM_SET", ["t_v1.tbl"])
            send("Ref.seqSched.LOAD_TABLE")
            bench.wait(35)
            bracket(bench)
            require(SET_AHEAD, rows_set_ahead)
            check("event cmdDisp.OpCodeError count == 6")
            check(
                "event seqSched.TableValidationFailed(fileName=t_longname.tbl, reason=ROW_CONTENT) count == 1"
            )
            check("event seqSched.TableValidationFailed count == 1")
            check(
                "event seqSched.TableLoadFailed(fileName=t_longname.tbl, reason=ROW_CONTENT) count == 1"
            )
            check(
                "event seqSched.TableLoadFailed(fileName=t_badmode.tbl, reason=ROW_CONTENT) count == 1"
            )
            check(
                "event seqSched.TableLoadFailed(fileName=t_badenabled.tbl, reason=ROW_CONTENT) count == 1"
            )
            check(
                "event seqSched.TableLoadFailed(fileName=t_extra.tbl, reason=SIZE) count == 1"
            )
            check(
                "event seqSched.TableLoadFailed(fileName=t_v1.tbl, reason=VERSION) count == 1"
            )
            check("event seqSched.TableLoadFailed count == 5")
            check("event seqSched.TableLoaded count == 1")
            check("event seqSched.TableFileRowsDropped count == 0")
            check("event seqSched.SeqRun(row=0, fileName=short.bin) count == 1")
            check("event seqSched.SeqRun count == 1")
            check("event schedSeq.CS_SequenceComplete(fileName=short.bin) count == 1")
            check("last(seqSched.TableLoaded) == True")
            check("last(seqSched.RowsPending) == 15")
            check("last(seqSched.RowsExecuted) == 1")
    finally:
        # clean-up window: TABLE_FILE back to the plan value and T-BASE loaded
        with window(581, 582):
            require("both markers present")
            require(RECEIVED, received_in_time)
            require(NOT_STALLED, not_stalled)
            send("Ref.seqSched.TABLE_FILE_PRM_SET", ["seq_sched.tbl"])
            send("Ref.seqSched.LOAD_TABLE")
            bracket(bench)
            check(
                "event seqSched.TableLoaded(fileName=seq_sched.tbl, rows=16) count == 1"
            )
