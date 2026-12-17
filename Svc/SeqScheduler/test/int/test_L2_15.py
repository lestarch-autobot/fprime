"""SeqScheduler system test L2-15 (plan.json)."""
import pytest

from seqsched_common import *  # noqa: F401,F403


@pytest.mark.req(*reqs("057 058 025 041"))
def test_L2_15(window, send, bench, check, require):
    try:
        with window(310, 311):
            require("STD")
            standard_requires(require, fresh=True)
            require("first(seqSched.Enabled) == ENABLED")
            bench.action("write_T_BASE")
            send("Ref.seqSched.LOAD_TABLE")
            send("Ref.seqSched.SET_ROW_ENABLED", [0, "ENABLED"])
            send("Ref.seqSched.SET_ROW_ENABLED", [1, "ENABLED"])
            bench.action("count_dp")
            send("Ref.seqSched.DUMP_TABLE")
            bench.wait_event("dpWriter.FileWritten")
            bench.action("read_dp")
            send(
                "Ref.seqSched.SET_ROW",
                [0, abs_time(bench, 12), "ABSOLUTE", "short.bin", "WAIT_FOR_RUNNING"],
            )
            send("Ref.seqSched.SET_ENABLED", ["DISABLED"])
            send("Ref.seqSched.REPORT_ACTIVE_ROW")
            bench.wait(18)
            send("Ref.seqSched.DUMP_TABLE")
            bench.wait_event("dpWriter.FileWritten")
            bench.action("read_dp")
            send("Ref.seqSched.SET_ENABLED", ["ENABLED"])
            send("Ref.seqSched.DUMP_TABLE")
            bench.wait_event("dpWriter.FileWritten")
            bench.action("read_dp")
            send(
                "Ref.seqSched.SET_ROW",
                [1, abs_time(bench, 10), "ABSOLUTE", "short.bin", "WAIT_FOR_RUNNING"],
            )
            send("Ref.seqSched.REPORT_ACTIVE_ROW")
            bench.wait(16)
            bracket(bench)
            require(SET_AHEAD, rows_set_ahead)
            check("event seqSched.EnabledSet(enabled=DISABLED) count == 1")
            check("event seqSched.EnabledSet(enabled=ENABLED) count == 1")
            check("event seqSched.NoActiveRow count == 1")
            check("event seqSched.ActiveRow(row=1) count == 1")
            check("event seqSched.ActiveRow count == 1")
            check(
                ACTIVE_ROW.format("seqSched"), active_row_is("seqSched", 1, "short.bin")
            )
            check("event seqSched.TableDumped count == 3")
            check(
                "of the three seqSched.TableDumped events one precedes EnabledSet(enabled=DISABLED), one lies between "
                "RowSkippedDisabled(row=0) and EnabledSet(enabled=ENABLED), and one follows EnabledSet(enabled=ENABLED)",
                dumps_around_disable,
            )
            require(NEW_PRODUCTS, new_products(3))
            check(
                "each of the three data product files, dumped before the disable, while disabled and after the "
                "enable, decodes to rows 0 and 1 enabled and rows 2 to 15 not enabled",
                flags_in_products(3, (0, 1)),
            )
            states = ["PENDING"] * 16
            states[0] = "SKIPPED"
            want = t_base()
            want[0]["enabled"] = want[1]["enabled"] = "ENABLED"
            check(
                "the data product file dumped while disabled decodes to row 0 SKIPPED and every other row PENDING",
                product_n(1, 3, want, states, ((0, "seconds"),)),
            )
            check("event seqSched.RowSkippedDisabled(row=0) count == 1")
            check("event seqSched.SeqRun(row=0) count == 0")
            check("event seqSched.SeqRun(row=1) count == 1")
            check("event seqSched.SeqRun count == 1")
            check("event schedSeq.CS_SequenceComplete count == 1")
            check("event seqSched.RowLate count == 0")
            check(
                "event seqSched.NoActiveRow precedes event seqSched.RowSkippedDisabled(row=0)"
            )
            check(
                "every sample of seqSched.Enabled between event seqSched.EnabledSet(enabled=DISABLED) and event "
                "seqSched.EnabledSet(enabled=ENABLED) == DISABLED, and at least 5 samples lie between them",
                samples_between(
                    ("seqSched.Enabled",),
                    ("seqSched.EnabledSet", {"enabled": "DISABLED"}),
                    ("seqSched.EnabledSet", {"enabled": "ENABLED"}),
                    "DISABLED",
                    5,
                ),
            )
            check("last(seqSched.Enabled) == ENABLED")
            check("last(seqSched.RowsSkipped) == 1")
            check("last(seqSched.RowsExecuted) == 1")
            check("last(seqSched.LastExecutedRow) == 1")
    finally:
        # clean-up window: a failed procedure must not leave the scheduler disabled for the next test
        with window(311, 312):
            require("both markers present")
            require(RECEIVED, received_in_time)
            require(NOT_STALLED, not_stalled)
            send("Ref.seqSched.SET_ENABLED", ["ENABLED"])
            bracket(bench)
            check("last(seqSched.Enabled) == ENABLED")
