"""APIDVAL system test L2-2 (plan.json)."""
import pytest

from apidval_common import *  # noqa: F401,F403


@pytest.mark.req(*reqs("ApidSequenceValidator", "002 004 005 014 017"))
def test_L2_2(window, send, bench, check, require):
    with window(22, 23):
        require("STD")
        require(sentinels_done(2))
        send("Ref.apidSequenceTester.VALIDATE", ["FW_PACKET_LOG", 0, 1])
        bracket(bench)
        send("Ref.apidSequenceTester.VALIDATE", ["FW_PACKET_HAND", 100, 3])
        send("Ref.apidSequenceTester.VALIDATE", ["FW_PACKET_HAND", 105, 2])
        send("Ref.apidSequenceTester.VALIDATE", ["FW_PACKET_HAND", 107, 1])
        send("Ref.apidSequenceTester.VALIDATE", ["FW_PACKET_LOG", 0, 1])
        bracket(bench)
        check("ABS")
        check("event apidSequenceTester.ValidateDone count == 5")
        check("event ComCcsds.apidSequenceValidator.SequenceCountMismatch(apid=FW_PACKET_HAND, received=105, "
              "expected=103) count == 1")
        check("event ComCcsds.apidSequenceValidator.SequenceCountMismatch(apid=FW_PACKET_LOG, received=0, "
              "expected=1) count == 2")
        check("event ComCcsds.apidSequenceValidator.SequenceCountMismatch count == 3")
        check(rise(1), mismatch_rise(1))
