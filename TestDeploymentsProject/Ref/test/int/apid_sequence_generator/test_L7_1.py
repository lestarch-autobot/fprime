"""APIDGEN system test L7-1 (plan.json)."""
import pytest

from apidgen_common import *  # noqa: F401,F403


@pytest.mark.req(*reqs("ApidSequenceGenerator", "002 003 004"))
def test_L7_1(window, send, bench, check, require):
    with window(80, 81):
        require("STD")
        send("Ref.apidSequenceTester.REQUEST", ["FW_PACKET_HAND", 1])
        send("Ref.apidSequenceTester.REQUEST", ["FW_PACKET_PARAM", 1])
        send("Ref.apidSequenceTester.REQUEST", ["FW_PACKET_COMMAND", 1])
        send("Ref.apidSequenceTester.REQUEST", ["FW_PACKET_IDLE", 1])
        send("Ref.apidSequenceTester.REQUEST", ["FW_PACKET_UNKNOWN", 1])
        send("Ref.apidSequenceTester.REQUEST", ["SPP_IDLE_PACKET", 1])
        send("Ref.apidSequenceTester.REQUEST", ["INVALID_UNINITIALIZED", 1])
        bracket(bench, 2)
        link_rows(bench)
        check("ABS")
        check("event apidSequenceTester.RequestDone(length=1, breaks=0) count == 7")
        check(SUMS, firsts_are_sums)
        check(ALL_CONSECUTIVE, link_counts.consecutive("down"))
