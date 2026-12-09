"""APIDVAL system test L2-5 (plan.json)."""
import pytest

from apidval_common import *  # noqa: F401,F403


@pytest.mark.req(*reqs("ApidSequenceValidator", "004 005 008"))
def test_L2_5(window, send, bench, check, require):
    with window(28, 29):
        require("STD")
        require(sentinels_done(2))
        send("Ref.apidSequenceTester.VALIDATE", ["FW_PACKET_LOG", 0, 1])
        bracket(bench)
        send("Ref.apidSequenceTester.VALIDATE", ["FW_PACKET_DP", 16382, 3])
        send("Ref.apidSequenceTester.VALIDATE", ["FW_PACKET_DP", 32769, 1])
        send("Ref.apidSequenceTester.VALIDATE", ["FW_PACKET_DP", 16389, 1])
        send("Ref.apidSequenceTester.VALIDATE", ["FW_PACKET_LOG", 0, 1])
        bracket(bench)
        check("ABS")
        check("event ComCcsds.apidSequenceValidator.SequenceCountMismatch(apid=FW_PACKET_DP, received=5, "
              "expected=2) count == 1")
        check("event ComCcsds.apidSequenceValidator.SequenceCountMismatch(apid=FW_PACKET_LOG, received=0, "
              "expected=1) count == 2")
        check("event ComCcsds.apidSequenceValidator.SequenceCountMismatch count == 3")
        check(rise(1), mismatch_rise(1))
        check("event apidSequenceTester.ValidateDone(first=32769, lastReturned=1) count == 1")
