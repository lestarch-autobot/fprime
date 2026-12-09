"""APIDVAL system test L4-2 (plan.json)."""
import pytest

from apidval_common import *  # noqa: F401,F403


@pytest.mark.req(*reqs("ApidSequenceValidator", "014 015 016 018 019"))
def test_L4_2(window, send, bench, check, require):
    with window(44, 45):
        require("STD")
        require(sentinels_done(2))
        send("Ref.apidSequenceTester.VALIDATE", ["FW_PACKET_LOG", 0, 1])
        bracket(bench)
        send("Ref.apidSequenceTester.VALIDATE", ["FW_PACKET_TELEM", 200, 1])
        send("ComCcsds.apidSequenceValidator.SET_REPORTING", ["DISABLED"])
        send("Ref.apidSequenceTester.VALIDATE", ["FW_PACKET_TELEM", 210, 2])
        send("Ref.apidSequenceTester.VALIDATE", ["FW_PACKET_TELEM", 300, 1])
        send("Ref.apidSequenceTester.VALIDATE", ["FW_PACKET_LOG", 0, 1])
        bracket(bench)
        check("ABS")
        check("event apidSequenceTester.ValidateDone count == 5")
        check("event ComCcsds.apidSequenceValidator.ReportingSet(enabled=DISABLED) count == 1")
        check("event ComCcsds.apidSequenceValidator.ReportingSet count == 1")
        check("event ComCcsds.apidSequenceValidator.SequenceCountMismatch(apid=FW_PACKET_LOG, received=0, "
              "expected=1) count == 1")
        check("event ComCcsds.apidSequenceValidator.SequenceCountMismatch count == 1")
        check(rise(2), mismatch_rise(2))
        check(reporting("DISABLED"), reporting_sample("DISABLED"))
    with window(45, 46):
        require("STD")
        require(sentinels_done(2))
        send("Ref.apidSequenceTester.VALIDATE", ["FW_PACKET_LOG", 0, 1])
        bracket(bench)
        send("ComCcsds.apidSequenceValidator.SET_REPORTING", ["ENABLED"])
        send("Ref.apidSequenceTester.VALIDATE", ["FW_PACKET_TELEM", 301, 1])
        send("Ref.apidSequenceTester.VALIDATE", ["FW_PACKET_TELEM", 400, 1])
        send("Ref.apidSequenceTester.VALIDATE", ["FW_PACKET_LOG", 0, 1])
        bracket(bench)
        check("ABS")
        check("event apidSequenceTester.ValidateDone count == 4")
        check("event ComCcsds.apidSequenceValidator.ReportingSet(enabled=ENABLED) count == 1")
        check("event ComCcsds.apidSequenceValidator.ReportingSet count == 1")
        check("event ComCcsds.apidSequenceValidator.SequenceCountMismatch(apid=FW_PACKET_TELEM, received=400, "
              "expected=302) count == 1")
        check("event ComCcsds.apidSequenceValidator.SequenceCountMismatch(apid=FW_PACKET_LOG, received=0, "
              "expected=1) count == 1")
        check("event ComCcsds.apidSequenceValidator.SequenceCountMismatch count == 2")
        check(rise(1), mismatch_rise(1))
        check(reporting("ENABLED"), reporting_sample("ENABLED"))
