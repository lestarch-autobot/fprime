"""APIDVAL system test L5-1 (plan.json)."""
import pytest

from apidval_common import *  # noqa: F401,F403


@pytest.mark.req(*reqs("ApidSequenceValidator", "012"))
def test_L5_1(window, send, bench, check, require):
    with window(50, 51):
        require("STD")
        require(sentinels_done(2))
        send("Ref.apidSequenceTester.VALIDATE", ["FW_PACKET_LOG", 0, 1])
        bracket(bench)
        send("FileHandling.fileDownlink.SendFile", ["apidseq_16m.bin", "apidseq_l51.bin"], wait_completion=False)
        send("Ref.apidSequenceTester.VALIDATE", ["FW_PACKET_FILE", 3000, 50])
        send("Ref.apidSequenceTester.VALIDATE", ["FW_PACKET_FILE", 3050, 50])
        send("Ref.apidSequenceTester.VALIDATE", ["FW_PACKET_FILE", 3100, 50])
        send("Ref.apidSequenceTester.VALIDATE", ["FW_PACKET_FILE", 3150, 50])
        bench.wait(40)
        send("Ref.apidSequenceTester.VALIDATE", ["FW_PACKET_LOG", 0, 1])
        bracket(bench)
        link_rows(bench)
        check("ABS")
        check("event FileHandling.fileDownlink.FileSent count == 1")
        check("event apidSequenceTester.ValidateDone(apid=FW_PACKET_FILE) count == 4")
        check("event ComCcsds.apidSequenceValidator.SequenceCountMismatch(apid=FW_PACKET_LOG, received=0, "
              "expected=1) count == 2")
        check("event ComCcsds.apidSequenceValidator.SequenceCountMismatch count == 2")
        check(rise(0), mismatch_rise(0))
        check(FILE_OVERLAP_FILE,
              link_counts.file_packets_between("apidSequenceTester.ValidateDone", apid="FW_PACKET_FILE"))
