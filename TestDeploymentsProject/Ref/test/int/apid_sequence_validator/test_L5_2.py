"""APIDVAL system test L5-2 (plan.json)."""
import pytest

from apidval_common import *  # noqa: F401,F403


@pytest.mark.req(*reqs("ApidSequenceValidator", "005 007 012"))
def test_L5_2(window, send, bench, check, require):
    with window(52, 53):
        require("STD")
        require(sentinels_done(2))
        send("Ref.apidSequenceTester.VALIDATE", ["FW_PACKET_LOG", 0, 1])
        bracket(bench)
        send("FileHandling.fileDownlink.SendFile", ["apidseq_16m.bin", "apidseq_l52.bin"], wait_completion=False)
        send("Ref.apidSequenceTester.VALIDATE", ["FW_PACKET_FILE", 4000, 10], wait_completion=False)
        send("Ref.apidSequenceTester.VALIDATE", ["FW_PACKET_FILE", 4020, 10], wait_completion=False)
        bench.wait(40)
        send("Ref.apidSequenceTester.VALIDATE", ["FW_PACKET_LOG", 0, 1])
        bracket(bench)
        link_rows(bench)
        require(FILE_OVERLAP, link_counts.commands_during_file_downlink(VALIDATE, VALIDATE_DONE, "FW_PACKET_FILE"))
        check("ABS")
        check("event fileDownlink.FileSent count == 1")
        check("event apidSequenceValidator.SequenceCountMismatch(apid=FW_PACKET_FILE, received=4020, "
              "expected=4010) count == 1")
        check("event apidSequenceValidator.SequenceCountMismatch(apid=FW_PACKET_FILE) count == 2")
        check("event apidSequenceValidator.SequenceCountMismatch(apid=FW_PACKET_COMMAND) count == 0")
        check("event apidSequenceValidator.SequenceCountMismatch(apid=FW_PACKET_LOG, received=0, "
              "expected=1) count == 2")
        check("event apidSequenceValidator.SequenceCountMismatch count == 4")
        check(rise(2), mismatch_rise(2))
