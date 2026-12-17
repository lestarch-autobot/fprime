"""SeqScheduler system test L2-23 (plan.json)."""
import pytest

from seqsched_common import *  # noqa: F401,F403


@pytest.mark.req(*reqs("007 021 042"))
def test_L2_23(window, send, bench, check, require):
    with window(390, 391):
        require("STD")
        standard_requires(require, fresh=True)
        bench.action("write_T_BASE")
        send("Ref.seqSched.LOAD_TABLE")
        bench.action("write_T_BASE_B")
        send("Ref.seqSchedB.LOAD_TABLE")
        send("Ref.seqSchedB.SET_ROW_ENABLED", [0, "ENABLED"])
        send("Ref.seqSchedB.SET_ROW_ENABLED", [1, "ENABLED"])
        send(
            "Ref.seqSchedB.SET_ROW",
            [
                0,
                time_value("TB_SC_TIME", fsw_now(bench) + 11),
                "ABSOLUTE",
                "short.bin",
                "WAIT_FOR_RUNNING",
            ],
        )
        send(
            "Ref.seqSchedB.SET_ROW",
            [
                1,
                time_value("TB_SC_TIME", fsw_now(bench) + 40),
                "ABSOLUTE",
                "short.bin",
                "WAIT_FOR_RUNNING",
            ],
        )
        bench.wait(14)
        bench.action("count_dp")
        send("Ref.seqSchedB.DUMP_TABLE")
        bench.wait_event("dpWriter.FileWritten")
        bench.action("read_dp")
        bracket_both(bench)
        check("event seqSchedB.SeqRun count == 0")
        check("event seqSchedB.RowLate count == 0")
        check("last(seqSchedB.RowsPending) == 16")
        check("last(seqSchedB.NextRow) == 16")
        check("event seqSchedB.TableDumped count == 1")
        require(NEW_PRODUCTS, new_products((1, 2)))
        check(HELD_ROWS.format(table="T-BASE-B"), held_rows(t_base_b, "seqSchedB"))
    with window(391, 392):
        require("STD")
        send("Ref.timeBaseSetter.SET_TIME_BASE", ["TB_SC_TIME"])
        try:
            bench.wait(34)
            send("Ref.seqSchedB.DUMP_TABLE")
            bench.wait_event("dpWriter.FileWritten")
            bench.action("read_dp")
            bracket_both(bench)
        finally:
            send("Ref.timeBaseSetter.CLEAR_TIME_BASE")  # also after a failed procedure
        check("event seqSchedB.RowLate(row=0) count == 1")
        check("event seqSchedB.SeqRun(row=0) count == 0")
        check("event seqSchedB.SeqRun(row=1, fileName=short.bin) count == 1")
        check("event schedSeqB.CS_SequenceComplete(fileName=short.bin) count == 1")
        check("last(seqSchedB.RowsSkipped) == 1")
        check("event timeBaseSetter.TimeBaseSet(timeBase=TB_SC_TIME) count == 1")
        check("event timeBaseSetter.TimeBaseCleared count == 1")
        check(
            "row 1 run within 3 s after the time its SET_ROW carries",
            row1_after_its_set_row_b,
        )
        check("event seqSchedB.TableDumped count == 1")
        require(NEW_PRODUCTS, new_products(2))
        check(RELEASED_ROWS, product_states(1, 2, {0: "SKIPPED", 1: "EXECUTED"}))
        check("event seqSched.SeqRun count == 0")
        check("last(seqSched.RowsPending) == 16")
        require("SeqSchedB samples >= 2", samples_b)
