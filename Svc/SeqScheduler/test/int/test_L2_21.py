"""SeqScheduler system test L2-21 (plan.json)."""
import pytest

from seqsched_common import *  # noqa: F401,F403


@pytest.mark.req(*reqs("037 038 039"))
def test_L2_21(window, send, bench, check, require):
    with window(370, 371):
        require("STD")
        standard_requires(require)
        bench.action("write_T_BASE")
        send("Ref.seqSched.LOAD_TABLE")
        send(
            "Ref.seqSched.SET_ROW",
            [
                4,
                time_value("TB_WORKSTATION_TIME", YEAR_2100 + 200),
                "ABSOLUTE",
                "short.bin",
                "WAIT_FOR_RUNNING",
            ],
        )
        send(
            "Ref.seqSched.SET_ROW",
            [
                7,
                time_value("TB_WORKSTATION_TIME", YEAR_2100 + 100),
                "ABSOLUTE",
                "long.bin",
                "WAIT_FOR_RUNNING",
            ],
        )
        send(
            "Ref.seqSched.SET_ROW",
            [
                2,
                time_value("TB_WORKSTATION_TIME", YEAR_2100 + 100),
                "ABSOLUTE",
                "short2.bin",
                "WAIT_FOR_RUNNING",
            ],
        )
        send(
            "Ref.seqSched.SET_ROW",
            [
                9,
                time_value("TB_WORKSTATION_TIME", YEAR_2100 + 50),
                "ABSOLUTE",
                "long.bin",
                "WAIT_FOR_RUNNING",
            ],
        )
        send("Ref.seqSched.SET_ROW_ENABLED", [9, "DISABLED"])
        send(
            "Ref.seqSched.SET_ROW",
            [
                11,
                time_value("TB_SC_TIME", YEAR_2100 + 10),
                "ABSOLUTE",
                "short.bin",
                "WAIT_FOR_RUNNING",
            ],
        )
        send("Ref.seqQuery.QUERY_UPCOMING", [8])
        send("Ref.seqQuery.QUERY_UPCOMING", [2])
        send("Ref.seqQuery.QUERY_UPCOMING", [0])
        bracket(bench)
        check("ABS")
        check("event seqSched.RowSet count == 5")
        check("event seqSched.RowEnabledSet(row=9, enabled=DISABLED) count == 1")
        check(
            "event seqQuery.UpcomingRow(position=0, seconds=4102444900, fileName=short2.bin) count == 2"
        )
        check(
            "event seqQuery.UpcomingRow(position=1, seconds=4102444900, fileName=long.bin) count == 2"
        )
        check(
            "event seqQuery.UpcomingRow(position=2, seconds=4102445000, fileName=short.bin) count == 1"
        )
        check("event seqQuery.UpcomingRow(timeBase=TB_WORKSTATION_TIME) count == 5")
        check("event seqQuery.UpcomingRow count == 5")
        check("event seqQuery.QueryDone(found=3, requested=8) count == 1")
        check("event seqQuery.QueryDone(found=2, requested=2) count == 1")
        check("event seqQuery.QueryDone(found=0, requested=0) count == 1")
        check("event seqQuery.QueryDone count == 3")
        check("event seqQueryB.UpcomingRow count == 0")
        check("event seqQueryB.QueryDone count == 0")
        check("event seqSched.SeqRun count == 0")
        check("last(seqSched.NextRow) == 2")
        check("last(seqSched.RowsPending) == 16")
