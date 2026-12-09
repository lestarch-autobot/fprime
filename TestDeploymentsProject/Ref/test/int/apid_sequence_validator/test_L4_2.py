"""APIDVAL system test L4-2 (plan.json)."""
import pytest

from apidval_common import *  # noqa: F401,F403


@pytest.mark.req(*reqs("014 015 016 018"))
def test_L4_2(window, send, bench, check, require):
    with window(44, 45):
        require("STD")
        send("Ref.apidSequenceTester.VALIDATE", ["FW_PACKET_TELEM", 200, 1])
        send("ComCcsds.apidSequenceValidator.SET_REPORTING", ["DISABLED"])
        send("Ref.apidSequenceTester.VALIDATE", ["FW_PACKET_TELEM", 210, 2])
        send("Ref.apidSequenceTester.VALIDATE", ["FW_PACKET_TELEM", 300, 1])
        bracket(bench)
        check("ABS")
        check("event apidSequenceTester.ValidateDone count == 3")
        check("event ComCcsds.apidSequenceValidator.SequenceCountMismatch count == 0")
        check("delta(ComCcsds.apidSequenceValidator.MismatchCount) == 2")
        check("last(ComCcsds.apidSequenceValidator.ReportingEnabled) == DISABLED")
    with window(45, 46):
        require("STD")
        send("ComCcsds.apidSequenceValidator.SET_REPORTING", ["ENABLED"])
        send("Ref.apidSequenceTester.VALIDATE", ["FW_PACKET_TELEM", 301, 1])
        send("Ref.apidSequenceTester.VALIDATE", ["FW_PACKET_TELEM", 400, 1])
        bracket(bench)
        check("ABS")
        check("event apidSequenceTester.ValidateDone count == 2")
        check("event ComCcsds.apidSequenceValidator.SequenceCountMismatch(apid=FW_PACKET_TELEM, received=400, "
              "expected=302) count == 1")
        check("event ComCcsds.apidSequenceValidator.SequenceCountMismatch count == 1")
        check("delta(ComCcsds.apidSequenceValidator.MismatchCount) == 1")
        check("last(ComCcsds.apidSequenceValidator.ReportingEnabled) == ENABLED")
