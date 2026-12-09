"""APIDGEN system test L3-1 (plan.json)."""
import pytest

from apidgen_common import *  # noqa: F401,F403


@pytest.mark.req(*reqs("ApidSequenceGenerator", "001"))
def test_L3_1(window, send, bench, check, require):
    with window(30, 31):
        require("STD")
        send("Ref.apidSequenceTester.REQUEST", ["FW_PACKET_HAND", 1])
        bracket(bench, 2)
        link_rows(bench)
        check("ABS")
        check("event apidSequenceTester.RequestDone(apid=FW_PACKET_HAND, length=1) count == 1")
    with window(31, 32):
        require("both markers present")
        require("link samples >= 2")
        bench.reset()
        bracket(bench, 2)
        link_rows(bench)
        check(ZERO_AFTER_RESTART, link_counts.first_down_counts_zero(in_window=True))
    with window(32, 33):
        require("STD")
        send("Ref.apidSequenceTester.REQUEST", ["FW_PACKET_HAND", 2])
        bracket(bench, 2)
        link_rows(bench)
        check("ABS")
        check("event apidSequenceTester.RequestDone(apid=FW_PACKET_HAND, length=2, first=0, last=1, breaks=0) "
              "count == 1")
        check(ZERO_AFTER_RESTART, link_counts.first_down_counts_zero())
        check(ALL_CONSECUTIVE, link_counts.consecutive("down"))
