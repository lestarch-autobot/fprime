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
        send("Ref.apidSequenceTester.VALIDATE", ["FW_PACKET_FILE", 4000, 10])
        send("Ref.apidSequenceTester.VALIDATE", ["FW_PACKET_FILE", 4020, 10])
        bench.wait(40)
        send("Ref.apidSequenceTester.VALIDATE", ["FW_PACKET_LOG", 0, 1])
        bracket(bench)
        link_rows(bench)
        check("ABS")
        check("event FileHandling.fileDownlink.FileSent count == 1")
        check("event ComCcsds.apidSequenceValidator.SequenceCountMismatch(apid=FW_PACKET_FILE, received=4020, "
              "expected=4010) count == 1")
        check("event ComCcsds.apidSequenceValidator.SequenceCountMismatch(apid=FW_PACKET_FILE) count == 2")
        check("event ComCcsds.apidSequenceValidator.SequenceCountMismatch(apid=FW_PACKET_COMMAND) count == 0")
        check("event ComCcsds.apidSequenceValidator.SequenceCountMismatch(apid=FW_PACKET_LOG, received=0, "
              "expected=1) count == 2")
        check("event ComCcsds.apidSequenceValidator.SequenceCountMismatch count == 4")
        check(rise(2), mismatch_rise(2))
        check(FILE_OVERLAP_FILE,
              link_counts.file_packets_between("apidSequenceTester.ValidateDone", apid="FW_PACKET_FILE"))
