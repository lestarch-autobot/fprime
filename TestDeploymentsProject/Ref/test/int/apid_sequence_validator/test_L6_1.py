"""APIDVAL system test L6-1 (plan.json)."""
import pytest

from apidval_common import *  # noqa: F401,F403


@pytest.mark.req(*reqs("009"))
def test_L6_1(window, send, bench, check, require):
    with window(60, 61):
        require("STD")
        send("Ref.apidSequenceTester.VALIDATE", ["SPP_IDLE_PACKET", 0, 1])
        send("Ref.apidSequenceTester.VALIDATE", ["SPP_IDLE_PACKET", 0, 1])
        send("Ref.apidSequenceTester.VALIDATE", ["SPP_IDLE_PACKET", 16391, 1])
        send("Ref.apidSequenceTester.VALIDATE", ["INVALID_UNINITIALIZED", 7, 1])
        send("Ref.apidSequenceTester.VALIDATE", ["INVALID_UNINITIALIZED", 3, 1])
        bracket(bench)
        check("ABS")
        check("event apidSequenceTester.ValidateDone count == 5")
        check("event ComCcsds.apidSequenceValidator.SequenceCountMismatch count == 0")
        check("delta(ComCcsds.apidSequenceValidator.MismatchCount) == 0")
        check("event apidSequenceTester.ValidateDone(apid=SPP_IDLE_PACKET, first=16391, lastReturned=7) count == 1")
