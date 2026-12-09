"""APIDVAL system test L7-1 (plan.json)."""
import pytest

from apidval_common import *  # noqa: F401,F403


@pytest.mark.req(*reqs("ApidSequenceValidator", "001 004 008 014 017"))
def test_L7_1(window, send, bench, check, require):
    with window(80, 81):
        require("STD")
        require(sentinels_done(2))
        send("Ref.apidSequenceTester.VALIDATE", ["FW_PACKET_LOG", 0, 1])
        bracket(bench)
        send("Ref.apidSequenceTester.VALIDATE", ["FW_PACKET_HAND", 23384, 1])
        send("Ref.apidSequenceTester.VALIDATE", ["FW_PACKET_HAND", 23385, 1])
        send("Ref.apidSequenceTester.VALIDATE", ["FW_PACKET_FILE", 5000, 1])
        send("Ref.apidSequenceTester.VALIDATE", ["FW_PACKET_PARAM", 600, 1])
        send("Ref.apidSequenceTester.VALIDATE", ["FW_PACKET_PARAM", 700, 1])
        send("Ref.apidSequenceTester.VALIDATE", ["FW_PACKET_LOG", 0, 1])
        bracket(bench)
        link_rows(bench)
        check("ABS")
        check("event ComCcsds.apidSequenceValidator.SequenceCountMismatch(apid=FW_PACKET_HAND, received=7000, "
              "expected=502) count == 1")
        check("event ComCcsds.apidSequenceValidator.SequenceCountMismatch(apid=FW_PACKET_FILE, received=5000, "
              "expected=4030) count == 1")
        check("event ComCcsds.apidSequenceValidator.SequenceCountMismatch(apid=FW_PACKET_PARAM, received=700, "
              "expected=601) count == 1")
        check("event ComCcsds.apidSequenceValidator.SequenceCountMismatch(apid=FW_PACKET_LOG, received=0, "
              "expected=1) count == 2")
        check("event ComCcsds.apidSequenceValidator.SequenceCountMismatch count == 5")
        check(EXPECTED_MODEL, expected_counts_recomputed)
        check(COUNT_MODEL, mismatch_count_recomputed)
