"""APIDVAL system test L5-1 (plan.json)."""
import pytest

from apidval_common import *  # noqa: F401,F403


@pytest.mark.req(*reqs("012"))
def test_L5_1(window, send, bench, check, require):
    with window(50, 51):
        require("STD")
        send("FileHandling.fileDownlink.SendFile", ["apidseq_512k.bin", "apidseq_l51.bin"], wait_completion=False)
        send("Ref.apidSequenceTester.VALIDATE", ["FW_PACKET_FILE", 3000, 50])
        send("Ref.apidSequenceTester.VALIDATE", ["FW_PACKET_FILE", 3050, 50])
        send("Ref.apidSequenceTester.VALIDATE", ["FW_PACKET_FILE", 3100, 50])
        send("Ref.apidSequenceTester.VALIDATE", ["FW_PACKET_FILE", 3150, 50])
        bench.wait(20)
        bracket(bench)
        check("ABS")
        check("event FileHandling.fileDownlink.FileSent count == 1")
        check("event apidSequenceTester.ValidateDone count == 4")
        check("event ComCcsds.apidSequenceValidator.SequenceCountMismatch count == 0")
        check("delta(ComCcsds.apidSequenceValidator.MismatchCount) == 0")
        check(FILE_OVERLAP, link_counts.file_packets_between("apidSequenceTester.ValidateDone"))
