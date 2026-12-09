"""APIDVAL system test L4-1 (plan.json)."""
import pytest

from apidval_common import *  # noqa: F401,F403


@pytest.mark.req(*reqs("ApidSequenceValidator", "006 014"))
def test_L4_1(window, send, bench, check, require):
    with window(40, 41):
        require("STD")
        require(sentinels_done(2))
        send("Ref.apidSequenceTester.VALIDATE", ["FW_PACKET_LOG", 0, 1])
        bracket(bench)
        send("Ref.apidSequenceTester.VALIDATE", ["FW_PACKET_IDLE", 0, 1])
        send("Ref.apidSequenceTester.VALIDATE_STEP", ["FW_PACKET_IDLE", 10, 10, 7])
        send("Ref.apidSequenceTester.VALIDATE", ["FW_PACKET_LOG", 0, 1])
        bracket(bench)
        check("ABS")
        check("event apidSequenceTester.ValidateDone count == 4")
        check("event ComCcsds.apidSequenceValidator.SequenceCountMismatch(apid=FW_PACKET_IDLE) count == 5")
        check("event ComCcsds.apidSequenceValidator.SequenceCountMismatch(apid=FW_PACKET_IDLE, received=10, "
              "expected=1) count == 1")
        check("event ComCcsds.apidSequenceValidator.SequenceCountMismatch(apid=FW_PACKET_IDLE, received=50, "
              "expected=41) count == 1")
        check("event ComCcsds.apidSequenceValidator.SequenceCountMismatch(apid=FW_PACKET_IDLE, received=60) count "
              "== 0")
        check("event ComCcsds.apidSequenceValidator.SequenceCountMismatch(apid=FW_PACKET_IDLE, received=70) count "
              "== 0")
        check("event ComCcsds.apidSequenceValidator.SequenceCountMismatch(apid=FW_PACKET_LOG, received=0, "
              "expected=1) count == 2")
        check("event ComCcsds.apidSequenceValidator.SequenceCountMismatch count == 7")
        check(rise(7), mismatch_rise(7))
    with window(41, 42):
        require("STD")
        require(sentinels_done(2))
        send("Ref.apidSequenceTester.VALIDATE", ["FW_PACKET_LOG", 0, 1])
        bracket(bench)
        send("Ref.apidSequenceTester.VALIDATE", ["FW_PACKET_IDLE", 100, 1])
        send("Ref.apidSequenceTester.VALIDATE", ["FW_PACKET_IDLE", 110, 1])
        send("Ref.apidSequenceTester.VALIDATE", ["FW_PACKET_IDLE", 120, 1])
        send("Ref.apidSequenceTester.VALIDATE", ["FW_PACKET_IDLE", 130, 1])
        send("Ref.apidSequenceTester.VALIDATE", ["FW_PACKET_IDLE", 140, 1])
        send("Ref.apidSequenceTester.VALIDATE", ["FW_PACKET_IDLE", 150, 1])
        send("Ref.apidSequenceTester.VALIDATE", ["FW_PACKET_IDLE", 160, 1])
        send("Ref.apidSequenceTester.VALIDATE", ["FW_PACKET_LOG", 0, 1])
        bracket(bench)
        check("ABS")
        check("event apidSequenceTester.ValidateDone count == 9")
        check("event ComCcsds.apidSequenceValidator.SequenceCountMismatch(apid=FW_PACKET_IDLE) count == 7")
        check("event ComCcsds.apidSequenceValidator.SequenceCountMismatch(apid=FW_PACKET_IDLE, received=100, "
              "expected=71) count == 1")
        check("event ComCcsds.apidSequenceValidator.SequenceCountMismatch(apid=FW_PACKET_IDLE, received=160, "
              "expected=151) count == 1")
        check("event ComCcsds.apidSequenceValidator.SequenceCountMismatch(apid=FW_PACKET_LOG, received=0, "
              "expected=1) count == 2")
        check("event ComCcsds.apidSequenceValidator.SequenceCountMismatch count == 9")
        check(rise(7), mismatch_rise(7))
