"""SeqScheduler system test L3-1 (plan.json)."""
import pytest

from seqsched_common import *  # noqa: F401,F403


@pytest.mark.req(*reqs("023 032 056 021 008 069 058"))
def test_L3_1(window, send, bench, check, require):
    bench.action("remove_files")
    with window(300, 301):
        require("STD")
        standard_requires(require, fresh=True)
        bench.action("ref_start")
        bench.action("write_T_BASE")
        send("Ref.seqSched.LOAD_TABLE")
        send("Ref.seqSched.SET_ROW_ENABLED", [0, "ENABLED"])
        send("Ref.seqSched.SET_ROW_ENABLED", [1, "ENABLED"])
        send(
            "Ref.seqSched.SET_ROW",
            [
                1,
                time_value("TB_NONE", 1),
                "START_RELATIVE",
                "short.bin",
                "WAIT_FOR_RUNNING",
            ],
        )
        send(
            "Ref.seqSched.SET_ROW",
            [0, abs_time(bench, 12), "ABSOLUTE", "short.bin", "WAIT_FOR_RUNNING"],
        )
        bench.wait(18)
        send("Ref.seqSched.LOAD_TABLE")
        bracket(bench)
        require(SET_AHEAD, rows_set_ahead)
        check("event seqSched.TableLoaded count == 2")
        check("event seqSched.SeqRun(row=0) count == 1")
        check("event seqSched.RowLate(row=1) count == 1")
        check("last(seqSched.RowsPending) == 16")
        check("last(seqSched.RowsExecuted) == 0")
    with window(301, 302):
        require("STD")
        standard_requires(require, fresh=True)
        require("Ref process up >= 70 s at marker 301", up_at_marker(70))
        send("Ref.seqSched.SET_ROW_ENABLED", [0, "ENABLED"])
        send(
            "Ref.seqSched.SET_ROW",
            [0, abs_time(bench, 12), "ABSOLUTE", "short.bin", "WAIT_FOR_RUNNING"],
        )
        bench.wait(18)
        send("Ref.seqSched.SET_ROW_ENABLED", [1, "ENABLED"])
        send(
            "Ref.seqSched.SET_ROW",
            [
                1,
                time_value("TB_NONE", 60),
                "START_RELATIVE",
                "short.bin",
                "WAIT_FOR_RUNNING",
            ],
        )
        bench.wait(3)
        send(
            "Ref.seqSched.SET_ROW",
            [
                2,
                time_value("TB_WORKSTATION_TIME", YEAR_2100),
                "ABSOLUTE",
                "notional.bin",
                "WAIT_FOR_RUNNING",
            ],
        )
        send("Ref.seqSched.SAVE_TABLE")
        bracket(bench)
        bench.action("read_table")
        bench.action("hash_notional")
        require(SET_AHEAD, rows_set_ahead)
        check("event seqSched.SeqRun(row=0, fileName=short.bin) count == 1")
        check("event seqSched.TableSaved count == 1")
        check(
            "table file on the bench file system after SAVE_TABLE holds row 2 naming notional.bin, and no file "
            "notional.bin exists on the bench",
            table_names_notional,
        )
        check("event seqSched.RowLate(row=1) count == 1")
        check("event seqSched.SeqRun(row=1) count == 0")
        check("last(seqSched.RowsSkipped) == 1")
        check("last(seqSched.RowsExecuted) == 1")
    with window(302, 303):
        bench.reset()
        bench.action("ref_start")
        require("both markers present")
        require(RECEIVED, received_in_time)
        check("event seqSched.TableLoaded count == 1")
        check("event seqSched.TableLoaded(rows=16) count == 1")
        check(
            "no event of seqSched of severity WARNING_LO or WARNING_HI lies in the window",
            no_warning("seqSched"),
        )
    with window(303, 304):
        require("STD")
        bench.wait(70)
        bench.action("count_dp")
        send("Ref.seqSched.DUMP_TABLE")
        bench.wait_event("dpWriter.FileWritten")
        bench.action("read_dp")
        bracket(bench)
        check("event seqSched.SeqRun(row=0) count == 0")
        check("event seqSched.SeqRun(row=1, fileName=short.bin) count == 1")
        check("event seqSched.RowLate count == 0")
        check("last(seqSched.TableLoaded) == True")
        check("last(seqSched.RowsExecuted) == 1")
        check("last(seqSched.RowsSkipped) == 1")
        check("last(seqSched.RowsPending) == 14")
        check("first(seqSched.Enabled) == ENABLED")
        check("event seqSched.TableDumped count == 1")
        require(NEW_PRODUCTS, new_products(1))
        check(
            "the data product file dumped after the restart decodes to row 0 SKIPPED, row 1 EXECUTED and every other "
            "row PENDING",
            product_states(0, 1, {0: "SKIPPED", 1: "EXECUTED"}),
        )
        check("event seqSched.RowSkippedDisabled count == 0")
        check(
            "row 1 run between 57 and 66 s after the bench-recorded start of the Ref process",
            run_after_restart(1, 57, 66),
        )
