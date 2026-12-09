"""APIDGEN system test L2-2 (plan.json)."""
import pytest

from apidgen_common import *  # noqa: F401,F403


@pytest.mark.req(*reqs("ApidSequenceGenerator", "003 004"))
def test_L2_2(window, send, bench, check, require):
    with window(22, 23):
        require("STD")
        send("Ref.apidSequenceTester.REQUEST", ["FW_PACKET_PARAM", 3])
        send("Ref.apidSequenceTester.REQUEST", ["FW_PACKET_COMMAND", 2])
        send("Ref.apidSequenceTester.REQUEST", ["FW_PACKET_PARAM", 2])
        send("Ref.apidSequenceTester.REQUEST", ["FW_PACKET_COMMAND", 1])
        bracket(bench, 2)
        link_rows(bench)
        check("ABS")
        check("event apidSequenceTester.RequestDone(apid=FW_PACKET_PARAM, length=3, first=0, last=2, "
              "breaks=0) count == 1")
        check("event apidSequenceTester.RequestDone(apid=FW_PACKET_COMMAND, length=2, first=0, last=1, "
              "breaks=0) count == 1")
        check("event apidSequenceTester.RequestDone(apid=FW_PACKET_PARAM, length=2, first=3, last=4, "
              "breaks=0) count == 1")
        check("event apidSequenceTester.RequestDone(apid=FW_PACKET_COMMAND, length=1, first=2, last=2, "
              "breaks=0) count == 1")
        check(ALL_CONSECUTIVE, link_counts.consecutive("down"))
