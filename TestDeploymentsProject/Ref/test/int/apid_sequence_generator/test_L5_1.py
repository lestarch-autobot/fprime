"""APIDGEN system test L5-1 (plan.json)."""
import pytest

from apidgen_common import *  # noqa: F401,F403


@pytest.mark.req(*reqs("ApidSequenceGenerator", "002 007"))
def test_L5_1(window, send, bench, check, require):
    with window(50, 51):
        require("STD")
        send("FileHandling.fileDownlink.SendFile", ["apidseq_16m.bin", "apidseq_g51.bin"], wait_completion=False)
        send("Ref.apidSequenceTester.VALIDATE", ["FW_PACKET_FILE", 3000, 50], wait_completion=False)
        send("Ref.apidSequenceTester.VALIDATE", ["FW_PACKET_FILE", 3050, 50], wait_completion=False)
        send("Ref.apidSequenceTester.VALIDATE", ["FW_PACKET_FILE", 3100, 50], wait_completion=False)
        send("Ref.apidSequenceTester.VALIDATE", ["FW_PACKET_FILE", 3150, 50], wait_completion=False)
        bench.wait(40)
        bracket(bench, 2)
        link_rows(bench)
        require(FILE_OVERLAP, link_counts.commands_during_file_downlink(VALIDATE, VALIDATE_DONE, "FW_PACKET_FILE"))
        check("ABS")
        check("event fileDownlink.FileSent count == 1")
        check("event apidSequenceTester.ValidateDone count == 4")
        check(FILE_CONSECUTIVE, link_counts.consecutive("down", link_counts.FILE))
        check(ALL_CONSECUTIVE, link_counts.consecutive("down"))
