"""APIDVAL system test L2-3 (plan.json)."""
import pytest

from apidval_common import *  # noqa: F401,F403


@pytest.mark.req(*reqs("004 005 014"))
def test_L2_3(window, send, bench, check, require):
    with window(24, 25):
        require("STD")
        send("CdhCore.cmdDisp.CMD_NO_OP")
        send("Ref.apidSequenceTester.VALIDATE", ["FW_PACKET_COMMAND", 9000, 1])
        send("CdhCore.cmdDisp.CMD_NO_OP")
        send("CdhCore.cmdDisp.CMD_NO_OP")
        send("CdhCore.cmdDisp.CMD_NO_OP")
        bracket(bench)
        check("ABS")
        check("event CdhCore.cmdDisp.NoOpReceived count == 4")
        check("event ComCcsds.apidSequenceValidator.SequenceCountMismatch(apid=FW_PACKET_COMMAND, "
              "received=9000) count == 1")
        check("event ComCcsds.apidSequenceValidator.SequenceCountMismatch(apid=FW_PACKET_COMMAND, "
              "expected=9001) count == 1")
        check("event ComCcsds.apidSequenceValidator.SequenceCountMismatch count == 2")
        check("delta(ComCcsds.apidSequenceValidator.MismatchCount) == 2")
        check(UPLINK_CONSECUTIVE, link_counts.consecutive("up", link_counts.COMMAND))
        check(JOIN, mismatch_joins_link)
