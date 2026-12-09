"""APIDGEN system test L5-1 (plan.json)."""
import pytest

from apidgen_common import *  # noqa: F401,F403


@pytest.mark.req(*reqs("ApidSequenceGenerator", "002 007"))
def test_L5_1(window, send, bench, check, require):
    with window(50, 51):
        require("STD")
        send("FileHandling.fileDownlink.SendFile", ["apidseq_16m.bin", "apidseq_g51.bin"], wait_completion=False)
        send("Ref.apidSequenceTester.VALIDATE", ["FW_PACKET_FILE", 3000, 50])
        send("Ref.apidSequenceTester.VALIDATE", ["FW_PACKET_FILE", 3050, 50])
        send("Ref.apidSequenceTester.VALIDATE", ["FW_PACKET_FILE", 3100, 50])
        send("Ref.apidSequenceTester.VALIDATE", ["FW_PACKET_FILE", 3150, 50])
        bench.wait(40)
        bracket(bench, 2)
        link_rows(bench)
        check("ABS")
        check("event FileHandling.fileDownlink.FileSent count == 1")
        check("event apidSequenceTester.ValidateDone count == 4")
        check(FILE_OVERLAP, link_counts.file_packets_between("apidSequenceTester.ValidateDone"))
        check(FILE_AFTER, link_counts.file_packets_after("apidSequenceTester.ValidateDone"))
        check(FILE_CONSECUTIVE, link_counts.consecutive("down", link_counts.FILE))
        check(ALL_CONSECUTIVE, link_counts.consecutive("down"))
