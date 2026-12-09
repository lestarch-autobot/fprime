"""APIDGEN system test L2-1 (plan.json)."""
import pytest

from apidgen_common import *  # noqa: F401,F403


@pytest.mark.req(*reqs("ApidSequenceGenerator", "001 002"))
def test_L2_1(window, send, bench, check, require):
    with window(20, 21):
        require("STD")
        send("Ref.apidSequenceTester.REQUEST", ["FW_PACKET_HAND", 1])
        send("Ref.apidSequenceTester.REQUEST", ["FW_PACKET_HAND", 4])
        bracket(bench, 2)
        link_rows(bench)
        check("ABS")
        check("event apidSequenceTester.RequestDone(apid=FW_PACKET_HAND, length=1, first=0, last=0, breaks=0) "
              "count == 1")
        check("event apidSequenceTester.RequestDone(apid=FW_PACKET_HAND, length=4, first=1, last=4, breaks=0) "
              "count == 1")
        check("event apidSequenceTester.RequestDone count == 2")
