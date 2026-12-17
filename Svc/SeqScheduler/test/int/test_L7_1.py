"""SeqScheduler system test L7-1 (plan.json)."""
import pytest

from seqsched_common import *  # noqa: F401,F403


@pytest.mark.req(*reqs("032 035 027 025 056 023 031 028 029 005 002 070"))
def test_L7_1(window, send, bench, check, require):
    with window(700, 701):
        require("STD")
        standard_requires(require, fresh=True)
        bench.action("write_T_BASE")
        send("Ref.seqSched.LOAD_TABLE")
        bench.action("count_dp")
        send("Ref.seqSched.SET_ROW_ENABLED", [5, "ENABLED"])
        send(
            "Ref.seqSched.SET_ROW",
            [
                5,
                time_value("TB_WORKSTATION_TIME", YEAR_2100),
                "ABSOLUTE",
                "short2.bin",
                "SKIP_WHEN_RUNNING",
            ],
        )
        send("Ref.seqSched.SET_ROW_ENABLED", [6, "ENABLED"])
        send("Ref.seqSched.SET_ROW_ENABLED", [7, "ENABLED"])
        base = fsw_now(
            bench
        )  # one reading for the rows below: their spacing does not depend on the commands
        send(
            "Ref.seqSched.SET_ROW",
            [8, row_time(base, 14), "ABSOLUTE", "short.bin", "WAIT_FOR_RUNNING"],
        )
        send("Ref.seqSched.SET_ROW_ENABLED", [8, "DISABLED"])
        send(
            "Ref.seqSched.SET_ROW",
            [6, row_time(base, 14), "ABSOLUTE", "short.bin", "WAIT_FOR_RUNNING"],
        )
        send(
            "Ref.seqSched.SET_ROW",
            [7, row_time(base, 17), "ABSOLUTE", "short.bin", "WAIT_FOR_RUNNING"],
        )
        bench.wait(22)
        send("Ref.seqSched.SET_ROW_ENABLED", [6, "DISABLED"])
        send("Ref.seqSched.SET_ROW_ENABLED", [6, "ENABLED"])
        send(
            "Ref.seqSched.SET_ROW",
            [
                7,
                time_value("TB_WORKSTATION_TIME", YEAR_2100),
                "ABSOLUTE",
                "short.bin",
                "WAIT_FOR_RUNNING",
            ],
        )
        send("Ref.seqSched.DUMP_TABLE")
        bench.wait_event("dpWriter.FileWritten")
        bench.action("read_dp")
        send("Ref.seqSched.SAVE_TABLE")
        send("Ref.seqSched.SET_ROW_ENABLED", [4, "ENABLED"])
        send("Ref.seqSched.LOAD_TABLE")
        bench.wait(3)
        send("Ref.seqSched.DUMP_TABLE")
        bench.wait_event("dpWriter.FileWritten")
        bracket(bench)
        bench.action("read_table")
        bench.action("read_dp")
        require(SET_AHEAD, rows_set_ahead)
        check("ABS")
        check("event seqSched.SeqRun(row=6, fileName=short.bin) count == 1")
        check("event seqSched.SeqRun(row=7, fileName=short.bin) count == 1")
        check("event seqSched.TableSaved count == 1")
        check("event seqSched.TableDumped count == 2")
        check("event seqSched.TableLoaded count == 2")
        check("event seqSched.RowLate count == 0")
        check("event seqSched.RowEnabledSet(row=8, enabled=DISABLED) count == 1")
        check("event seqSched.RowSkippedDisabled(row=8) count == 1")
        check("event seqSched.RowSkippedDisabled count == 1")
        check("last(seqSched.RowsExecuted) == 0")
        check("last(seqSched.RowsSkipped) == 2")
        check("last(seqSched.RowsPending) == 14")
        check(
            "table file on the bench file system reads as T-FINAL with the table script and the bench's dictionary, "
            "the script writes the rows read as the bytes of the file, and the file has the size of 16 rows "
            "without padding",
            table_is_script_final,
        )
        check(
            "table file on the bench file system == T-FINAL: valid checksum; row 5 short2.bin SKIP_WHEN_RUNNING "
            "enabled, rows 6 and 7 enabled, row 8 disabled, every other row and field as T-BASE, no row state",
            table_is_final,
        )
        require(NEW_PRODUCTS, new_products(2))
        check(
            "the data product file dumped before the save decodes to row 6 EXECUTED, row 7 PENDING, row 8 SKIPPED and "
            "every other row PENDING",
            product_states(0, 2, {6: "EXECUTED", 7: "PENDING", 8: "SKIPPED"}),
        )
        states = ["PENDING"] * 16
        states[6] = states[8] = "SKIPPED"
        check(
            "the data product file dumped after the load decodes to T-FINAL with row states: rows 6 and 8 SKIPPED, "
            "every other row PENDING",
            product_n(1, 2, t_final(), states, PAST_TIMES),
        )
