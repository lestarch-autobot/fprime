"""APIDGEN system test L6-1 (plan.json)."""
import pytest

from apidgen_common import *  # noqa: F401,F403


@pytest.mark.req(*reqs("ApidSequenceGenerator", "002 003"))
def test_L6_1(window, send, bench, check, require):
    with window(60, 61):
        require("STD")
        send("Ref.apidSequenceTester.REQUEST", ["FW_PACKET_UNKNOWN", 2])
        send("Ref.apidSequenceTester.VALIDATE", ["FW_PACKET_UNKNOWN", 700, 10])
        send("Ref.apidSequenceTester.REQUEST", ["FW_PACKET_UNKNOWN", 2])
        bracket(bench, 2)
        link_rows(bench)
        check("ABS")
        check("event apidSequenceTester.ValidateDone count == 1")
        check("event apidSequenceTester.RequestDone(apid=FW_PACKET_UNKNOWN, length=2, breaks=0) count == 2")
        check(JOIN, counts_join)
