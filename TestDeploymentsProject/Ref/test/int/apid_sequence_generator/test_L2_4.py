"""APIDGEN system test L2-4 (plan.json)."""
import pytest

from apidgen_common import *  # noqa: F401,F403


@pytest.mark.req(*reqs("ApidSequenceGenerator", "002 008"))
def test_L2_4(window, send, bench, check, require):
    with window(26, 27):
        require("STD")
        send("Ref.apidSequenceTester.REQUEST", ["FW_PACKET_IDLE", 16383])
        send("Ref.apidSequenceTester.REQUEST", ["FW_PACKET_IDLE", 3])
        bracket(bench, 2)
        link_rows(bench)
        check("ABS")
        check("event apidSequenceTester.RequestDone(apid=FW_PACKET_IDLE, length=16383, first=0, last=16382, "
              "breaks=0) count == 1")
        check("event apidSequenceTester.RequestDone(apid=FW_PACKET_IDLE, length=3, first=16383, last=1, "
              "breaks=0) count == 1")
