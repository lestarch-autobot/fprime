"""SeqScheduler system test L2-20 (plan.json)."""
import pytest

from seqsched_common import *  # noqa: F401,F403


@pytest.mark.req(*reqs("063 051 032 042"))
def test_L2_20(window, send, bench, check, require):
    try:
        with window(360, 361):
            require("STD")
            standard_requires(require, fresh=True)
            bench.action("write_T_BASE")
            send("Ref.seqSched.LOAD_TABLE")
            bench.action("write_T_BASE_B")
            send("Ref.seqSchedB.LOAD_TABLE")
            send("Ref.seqSchedB.SET_ROW", [0, abs_time(bench, 12), "ABSOLUTE", "short.bin", "WAIT_FOR_RUNNING"])
            send("Ref.seqSchedB.CLEAR_TABLE")
            bench.wait(16)
            send("Ref.seqSchedB.SAVE_TABLE")
            bench.action("read_table_b")
            send("Ref.seqSchedB.SET_ROW", [3, abs_time(bench, 10), "ABSOLUTE", "short.bin", "WAIT_FOR_RUNNING"])
            bench.wait(3)
            send("Ref.seqSchedB.LOAD_TABLE")
            bench.wait(14)
            bracket_both(bench)
            require(SET_AHEAD, rows_set_ahead)
            check("event seqSchedB.TableCleared(rows=16) count == 1")
            check("event seqSchedB.TableCleared count == 1")
            check("event seqSchedB.RowSet(row=0) precedes event seqSchedB.TableCleared")
            check("every sample of seqSchedB.RowsPending between event seqSchedB.TableCleared and event "
                  "seqSchedB.TableSaved == 0, and at least 10 samples lie between them",
                  samples_between(("seqSchedB.RowsPending",), ("seqSchedB.TableCleared", {}),
                                  ("seqSchedB.TableSaved", {}), 0, 10))
            check("event seqSchedB.SeqRun count == 0")
            check("event schedSeqB.CS_SequenceLoaded count == 0")
            check("event seqSchedB.RowLate count == 0")
            check("event seqSchedB.RowSkippedDisabled count == 0")
            check("event seqSchedB.TableSaved(rows=0) count == 1")
            check("table file of Ref.seqSchedB on the bench file system after SAVE_TABLE: valid checksum, zero rows",
                  table_file_rows("read_table_b", 0))
            require("at least 2 SeqSchedB samples lie between event seqSchedB.RowSet(row=3) and the last event "
                    "seqSchedB.TableLoaded",
                    enough_samples_between("seqSchedB.RowsPending", ("seqSchedB.RowSet", {"row": 3}),
                                           ("seqSchedB.TableLoaded", {}), 2))
            check("every sample of seqSchedB.RowsPending between event seqSchedB.RowSet(row=3) and the last event "
                  "seqSchedB.TableLoaded == 1",
                  samples_between(("seqSchedB.RowsPending",), ("seqSchedB.RowSet", {"row": 3}),
                                  ("seqSchedB.TableLoaded", {}), 1, 0, last_of=True))
            check("event seqSchedB.TableLoaded(rows=0) count == 1")
            check("event seqSchedB.TableLoaded count == 2")
            check("event seqSchedB.TableLoadFailed count == 0")
            check("event seqSchedB.CmdRejected count == 0")
            check("last(seqSchedB.RowsPending) == 0")
            check("last(seqSchedB.RowsExecuted) == 0")
            check("last(seqSchedB.RowsSkipped) == 0")
            check("last(seqSchedB.NextRow) == 16")
            check("event seqSched.TableLoaded(rows=16) count == 1")
            check("event seqSched.TableCleared count == 0")
            check("last(seqSched.RowsPending) == 16")
            check("event seqSched.SeqRun count == 0")
            check("last(seqSched.Enabled) == True")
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
