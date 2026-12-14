"""SeqScheduler system test L5-7 (plan.json)."""
import pytest

from seqsched_common import *  # noqa: F401,F403


@pytest.mark.req(*reqs("065 066 068 064 042 071"))
def test_L5_7(window, send, bench, check, require):
    bench.action("remove_files")
    with window(560, 561):
        require("STD-ERR")
        standard_requires(require, fresh=True)
        bench.action("write_T_BASE_B")
        bench.action("write_T_OVER")
        bench.action("write_T_BADMODE")
        bench.action("check_sealed")
        require(
            "file t_badmode.tbl has a checksum that matches its bytes",
            badmode_file_sealed,
        )
        send("Ref.seqSchedB.LOAD_TABLE")
        send(
            "Ref.seqSchedB.SET_ROW",
            [0, abs_time(bench, 14), "ABSOLUTE", "short2.bin", "WAIT_FOR_RUNNING"],
        )
        send("Ref.seqSchedB.VALIDATE_TABLE", ["missing.tbl"])
        send("Ref.seqSchedB.VALIDATE_TABLE", ["t_over.tbl"])
        send("Ref.seqSchedB.VALIDATE_TABLE", ["t_badmode.tbl"])
        send("Ref.seqSchedB.VALIDATE_TABLE", [""])
        bench.wait(18)
        bracket_both(bench)
        require(SET_AHEAD, rows_set_ahead)
        check("event cmdDisp.OpCodeError count == 3")
        check(
            "event seqSchedB.TableValidationFailed(fileName=missing.tbl, reason=OPEN) count == 1"
        )
        check(
            "event seqSchedB.TableValidationFailed(fileName=t_badmode.tbl, reason=ROW_CONTENT) count == 1"
        )
        check("event seqSchedB.TableValidationFailed count == 2")
        check(
            "event seqSchedB.TableValidationRowsOver(fileName=t_over.tbl, fileRows=17, tableRows=16) count == 1"
        )
        check("event seqSchedB.TableValidationRowsOver count == 1")
        check("event seqSchedB.TableValidationSeqFileNotOpened count == 0")
        check("event seqSchedB.TableValidationSeqFilesNotReported count == 0")
        check(
            "event seqSchedB.TableValidated(fileName=seq_sched_b.tbl, rows=16) count == 1"
        )
        check("event seqSchedB.TableValidated count == 1")
        check("event seqSchedB.TableLoaded count == 1")
        check("event seqSchedB.TableLoadFailed count == 0")
        check("event seqSchedB.TableFileRowsDropped count == 0")
        check("event seqSchedB.SeqRun(row=0, fileName=short2.bin) count == 1")
        check("event seqSchedB.SeqRun count == 1")
        check("event schedSeqB.CS_SequenceComplete(fileName=short2.bin) count == 1")
        check("last(seqSchedB.RowsExecuted) == 1")
        check("last(seqSchedB.RowsPending) == 15")
        check("no event of seqSched lies in the window", no_event_of("seqSched"))
        check("event schedSeq.CS_SequenceLoaded count == 0")
