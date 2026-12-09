"""APIDVAL system test L6-1 (plan.json)."""
import pytest

from apidval_common import *  # noqa: F401,F403


@pytest.mark.req(*reqs("ApidSequenceValidator", "009"))
def test_L6_1(window, send, bench, check, require):
    with window(60, 61):
        require("STD")
        require(sentinels_done(2))
        send("Ref.apidSequenceTester.VALIDATE", ["FW_PACKET_LOG", 0, 1])
        bracket(bench)
        send("Ref.apidSequenceTester.VALIDATE", ["SPP_IDLE_PACKET", 0, 1])
        send("Ref.apidSequenceTester.VALIDATE", ["SPP_IDLE_PACKET", 0, 1])
        send("Ref.apidSequenceTester.VALIDATE", ["SPP_IDLE_PACKET", 16391, 1])
        send("Ref.apidSequenceTester.VALIDATE", ["INVALID_UNINITIALIZED", 7, 1])
        send("Ref.apidSequenceTester.VALIDATE", ["INVALID_UNINITIALIZED", 3, 1])
        send("Ref.apidSequenceTester.VALIDATE", ["FW_PACKET_LOG", 0, 1])
        bracket(bench)
        check("ABS")
        check("event apidSequenceTester.ValidateDone count == 7")
        check("event ComCcsds.apidSequenceValidator.SequenceCountMismatch(apid=FW_PACKET_LOG, received=0, "
              "expected=1) count == 2")
        check("event ComCcsds.apidSequenceValidator.SequenceCountMismatch count == 2")
        check(rise(0), mismatch_rise(0))
        check("event apidSequenceTester.ValidateDone(apid=SPP_IDLE_PACKET, first=16391, lastReturned=7) count == 1")
