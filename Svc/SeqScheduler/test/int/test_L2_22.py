"""SeqScheduler system test L2-22 (plan.json)."""
import pytest

from seqsched_common import *  # noqa: F401,F403


@pytest.mark.req(*reqs("037 038 039 042"))
def test_L2_22(window, send, bench, check, require):
    with window(380, 381):
        require("STD")
        standard_requires(require, fresh=True)
        bench.action("write_T_BASE")
        send("Ref.seqSched.LOAD_TABLE")
        bench.action("write_T_BASE_B")
        send("Ref.seqSchedB.LOAD_TABLE")
        send("Ref.seqQueryB.QUERY_UPCOMING", [3])
        send(
            "Ref.seqSchedB.SET_ROW",
            [
                1,
                time_value("TB_WORKSTATION_TIME", YEAR_2100),
                "ABSOLUTE",
                "short2.bin",
                "WAIT_FOR_RUNNING",
            ],
        )
        send(
            "Ref.seqSchedB.SET_ROW",
            [3, abs_time(bench, 16), "ABSOLUTE", "short.bin", "WAIT_FOR_RUNNING"],
        )
        send("Ref.seqQueryB.QUERY_UPCOMING", [4])
        send("Ref.seqQuery.QUERY_UPCOMING", [4])
        bench.wait(24)
        send("Ref.seqQueryB.QUERY_UPCOMING", [4])
        bracket(bench)
        bench.wait_samples(SAMPLE_B, 2)
        require(SET_AHEAD, rows_set_ahead)
        check("ABS")
        check("event seqQueryB.QueryDone(found=0, requested=3) count == 1")
        check(
            "event seqQueryB.UpcomingRow(position=0, timeBase=TB_WORKSTATION_TIME, fileName=short.bin) count == 1"
        )
        check(QUERY_ROW, query_row_is("seqQueryB", "seqSchedB", 0, 3, "short.bin"))
        check(
            "event seqQueryB.UpcomingRow(position=1, seconds=4102444800, fileName=short2.bin) count == 1"
        )
        check("event seqQueryB.QueryDone(found=2, requested=4) count == 1")
        check("event seqSchedB.SeqRun(row=3, fileName=short.bin) count == 1")
        check("event schedSeqB.CS_SequenceComplete(fileName=short.bin) count == 1")
        check(
            "event seqQueryB.UpcomingRow(position=0, seconds=4102444800, fileName=short2.bin) count == 1"
        )
        check("event seqQueryB.QueryDone(found=1, requested=4) count == 1")
        check(
            "event seqQueryB.QueryDone(found=2) precedes event seqSchedB.SeqRun(row=3)"
        )
        check(
            "event seqSchedB.SeqRun(row=3) precedes event seqQueryB.QueryDone(found=1)"
        )
        check("event seqQueryB.UpcomingRow(timeBase=TB_WORKSTATION_TIME) count == 3")
        check("event seqQueryB.UpcomingRow count == 3")
        check("event seqQueryB.QueryDone count == 3")
        check("event seqQuery.UpcomingRow count == 0")
        check("event seqQuery.QueryDone(found=0, requested=4) count == 1")
        check("event seqQuery.QueryDone count == 1")
        check("event seqSched.SeqRun count == 0")
        check("last(seqSchedB.RowsExecuted) == 1")
        check("last(seqSchedB.RowsPending) == 15")
        require("SeqSchedB samples >= 2", samples_b)
