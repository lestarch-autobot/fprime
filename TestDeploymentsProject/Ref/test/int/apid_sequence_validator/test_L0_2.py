"""APIDVAL system test L0-2 (plan.json)."""
import pytest

from apidval_common import *  # noqa: F401,F403


@pytest.mark.req(*reqs("ApidSequenceValidator", "003 014 017"))
def test_L0_2(window, send, bench, check, require):
    with window(12, 13):
        require("STD")
        require(sentinels_done(3))
        send("Ref.apidSequenceTester.VALIDATE", ["FW_PACKET_LOG", 0, 1])
        send("Ref.apidSequenceTester.VALIDATE", ["FW_PACKET_LOG", 0, 1])
        bracket(bench)
        send("Ref.apidSequenceTester.VALIDATE", ["FW_PACKET_LOG", 0, 1])
        bracket(bench)
        link_rows(bench)
        check("ABS")
        check("event apidSequenceTester.ValidateDone count == 3")
        check("event ComCcsds.apidSequenceValidator.SequenceCountMismatch(apid=FW_PACKET_LOG, received=0, "
              "expected=1) count == 2")
        check("event ComCcsds.apidSequenceValidator.SequenceCountMismatch count == 2")
        check("event ComCcsds.apidSequenceValidator.ReportingSet count == 0")
        check(FIRST_IS_ONE, first_sample_is_one)
        check(rise(0), mismatch_rise(0))
        check(UPLINK_CONSECUTIVE, link_counts.consecutive("up", link_counts.COMMAND))
