"""APIDGEN system test L2-3 (plan.json)."""
import pytest

from apidgen_common import *  # noqa: F401,F403


@pytest.mark.req(*reqs("ApidSequenceGenerator", "004"))
def test_L2_3(window, send, bench, check, require):
    with window(24, 25):
        require("STD")
        send("Ref.apidSequenceTester.REQUEST", ["SPP_IDLE_PACKET", 2])
        send("Ref.apidSequenceTester.REQUEST", ["INVALID_UNINITIALIZED", 3])
        send("Ref.apidSequenceTester.REQUEST", ["SPP_IDLE_PACKET", 1])
        bracket(bench, 2)
        link_rows(bench)
        check("ABS")
        check("event apidSequenceTester.RequestDone(apid=SPP_IDLE_PACKET, length=2, first=0, last=1, "
              "breaks=0) count == 1")
        check("event apidSequenceTester.RequestDone(apid=INVALID_UNINITIALIZED, length=3, first=0, last=2, "
              "breaks=0) count == 1")
        check("event apidSequenceTester.RequestDone(apid=SPP_IDLE_PACKET, length=1, first=2, last=2, "
              "breaks=0) count == 1")
