"""APIDVAL system test L3-1 (plan.json)."""
import pytest

from apidval_common import *  # noqa: F401,F403


@pytest.mark.req(*reqs("002 003 017 018"))
def test_L3_1(window, send, bench, check, require):
    with window(30, 31):
        require("STD")
        send("CdhCore.cmdDisp.CMD_NO_OP")
        send("ComCcsds.apidSequenceValidator.SET_REPORTING", ["DISABLED"])
        bracket(bench)
        check("ABS")
        check("event ComCcsds.apidSequenceValidator.SequenceCountMismatch count == 0")
        check("last(ComCcsds.apidSequenceValidator.ReportingEnabled) == DISABLED")
    with window(31, 32):
        require("both markers present")
        bench.reset()
    with window(32, 33):
        require("STD")
        send("CdhCore.cmdDisp.CMD_NO_OP")
        send("CdhCore.cmdDisp.CMD_NO_OP")
        send("CdhCore.cmdDisp.CMD_NO_OP")
        send("CdhCore.cmdDisp.CMD_NO_OP")
        send("CdhCore.cmdDisp.CMD_NO_OP")
        send("Ref.apidSequenceTester.VALIDATE", ["FW_PACKET_HAND", 500, 2])
        bracket(bench)
        check("ABS")
        check("event CdhCore.cmdDisp.NoOpReceived count == 5")
        check("event ComCcsds.apidSequenceValidator.SequenceCountMismatch count == 0")
        check("last(ComCcsds.apidSequenceValidator.MismatchCount) == 0")
        check("last(ComCcsds.apidSequenceValidator.ReportingEnabled) == ENABLED")
        check(AFTER_RESTART, link_counts.first_up_count_not_zero)
        check(UPLINK_CONSECUTIVE, link_counts.consecutive("up", link_counts.COMMAND))
