"""APIDVAL system test L3-1 (plan.json)."""
import pytest

from apidval_common import *  # noqa: F401,F403


@pytest.mark.req(*reqs("ApidSequenceValidator", "002 003 014 017 018 019"))
def test_L3_1(window, send, bench, check, require):
    with window(30, 31):
        require("STD")
        require(sentinels_done(2))
        send("Ref.apidSequenceTester.VALIDATE", ["FW_PACKET_LOG", 0, 1])
        bracket(bench)
        send("CdhCore.cmdDisp.CMD_NO_OP")
        send("ComCcsds.apidSequenceValidator.SET_REPORTING", ["DISABLED"])
        send("Ref.apidSequenceTester.VALIDATE", ["FW_PACKET_LOG", 0, 1])
        bracket(bench)
        check("ABS")
        check("event ComCcsds.apidSequenceValidator.ReportingSet(enabled=DISABLED) count == 1")
        check("event ComCcsds.apidSequenceValidator.ReportingSet count == 1")
        check("event ComCcsds.apidSequenceValidator.SequenceCountMismatch(apid=FW_PACKET_LOG, received=0, "
              "expected=1) count == 1")
        check("event ComCcsds.apidSequenceValidator.SequenceCountMismatch count == 1")
        check(rise(0), mismatch_rise(0))
        check(reporting("DISABLED"), reporting_sample("DISABLED"))
    with window(31, 32):
        require("both markers present")
        require("link samples >= 2")
        bench.reset()
        send("CdhCore.cmdDisp.CMD_NO_OP")
        bracket(bench)
        check("last(ComCcsds.apidSequenceValidator.MismatchCount) == 0")
        check("last(ComCcsds.apidSequenceValidator.ReportingEnabled) == ENABLED")
    with window(32, 33):
        require("STD")
        require(sentinels_done(3))
        send("CdhCore.cmdDisp.CMD_NO_OP")
        send("CdhCore.cmdDisp.CMD_NO_OP")
        send("CdhCore.cmdDisp.CMD_NO_OP")
        send("CdhCore.cmdDisp.CMD_NO_OP")
        send("CdhCore.cmdDisp.CMD_NO_OP")
        send("Ref.apidSequenceTester.VALIDATE", ["FW_PACKET_LOG", 0, 1])
        send("Ref.apidSequenceTester.VALIDATE", ["FW_PACKET_LOG", 0, 1])
        bracket(bench)
        send("Ref.apidSequenceTester.VALIDATE", ["FW_PACKET_HAND", 500, 2])
        send("Ref.apidSequenceTester.VALIDATE", ["FW_PACKET_LOG", 0, 1])
        bracket(bench)
        link_rows(bench)
        check("ABS")
        check("event CdhCore.cmdDisp.NoOpReceived count == 5")
        check("event apidSequenceTester.ValidateDone count == 4")
        check("event ComCcsds.apidSequenceValidator.ReportingSet count == 0")
        check("event ComCcsds.apidSequenceValidator.SequenceCountMismatch(apid=FW_PACKET_LOG, received=0, "
              "expected=1) count == 2")
        check("event ComCcsds.apidSequenceValidator.SequenceCountMismatch count == 2")
        check(FIRST_IS_ONE, first_sample_is_one)
        check(rise(0), mismatch_rise(0))
        check(AFTER_RESTART, link_counts.first_up_count_not_zero)
        check(UPLINK_CONSECUTIVE, link_counts.consecutive("up", link_counts.COMMAND))
