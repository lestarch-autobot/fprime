"""APIDVAL system test L2-4 (plan.json)."""
import pytest

from apidval_common import *  # noqa: F401,F403


@pytest.mark.req(*reqs("ApidSequenceValidator", "001 002 007"))
def test_L2_4(window, send, bench, check, require):
    with window(26, 27):
        require("STD")
        require(sentinels_done(2))
        send("Ref.apidSequenceTester.VALIDATE", ["FW_PACKET_LOG", 0, 1])
        bracket(bench)
        send("Ref.apidSequenceTester.VALIDATE", ["FW_PACKET_PARAM", 10, 2])
        send("Ref.apidSequenceTester.VALIDATE", ["FW_PACKET_UNKNOWN", 500, 2])
        send("Ref.apidSequenceTester.VALIDATE", ["FW_PACKET_PARAM", 20, 1])
        send("Ref.apidSequenceTester.VALIDATE", ["FW_PACKET_UNKNOWN", 502, 2])
        send("Ref.apidSequenceTester.VALIDATE", ["FW_PACKET_PARAM", 21, 1])
        send("Ref.apidSequenceTester.VALIDATE", ["FW_PACKET_LOG", 0, 1])
        bracket(bench)
        check("ABS")
        check("event ComCcsds.apidSequenceValidator.SequenceCountMismatch(apid=FW_PACKET_PARAM, received=20, "
              "expected=12) count == 1")
        check("event ComCcsds.apidSequenceValidator.SequenceCountMismatch(apid=FW_PACKET_UNKNOWN) count == 0")
        check("event ComCcsds.apidSequenceValidator.SequenceCountMismatch(apid=FW_PACKET_COMMAND) count == 0")
        check("event ComCcsds.apidSequenceValidator.SequenceCountMismatch(apid=FW_PACKET_LOG, received=0, "
              "expected=1) count == 2")
        check("event ComCcsds.apidSequenceValidator.SequenceCountMismatch count == 3")
        check(rise(1), mismatch_rise(1))
