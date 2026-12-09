"""APIDGEN system test L5-2 (plan.json)."""
import pytest

from apidgen_common import *  # noqa: F401,F403


@pytest.mark.req(*reqs("ApidSequenceGenerator", "003 007 008"))
def test_L5_2(window, send, bench, check, require):
    with window(52, 53):
        require("STD")
        send("FileHandling.fileDownlink.SendFile", ["apidseq_16m.bin", "apidseq_g52.bin"], wait_completion=False)
        send("Ref.apidSequenceTester.VALIDATE", ["FW_PACKET_FILE", 100, 5])
        send("Ref.apidSequenceTester.VALIDATE", ["FW_PACKET_FILE", 9000, 5])
        send("Ref.apidSequenceTester.VALIDATE", ["FW_PACKET_FILE", 16383, 2])
        send("CdhCore.cmdDisp.CMD_NO_OP")
        send("CdhCore.cmdDisp.CMD_NO_OP")
        send("CdhCore.cmdDisp.CMD_NO_OP")
        send("CdhCore.cmdDisp.CMD_NO_OP")
        send("CdhCore.cmdDisp.CMD_NO_OP")
        bench.wait(40)
        bracket(bench, 2)
        link_rows(bench)
        check("ABS")
        check("event FileHandling.fileDownlink.FileSent count == 1")
        check("event apidSequenceTester.ValidateDone count == 3")
        check("event CdhCore.cmdDisp.NoOpReceived count == 5")
        check(FILE_OVERLAP, link_counts.file_packets_between("apidSequenceTester.ValidateDone"))
        check(FILE_AFTER, link_counts.file_packets_after("apidSequenceTester.ValidateDone"))
        check(FILE_CONSECUTIVE, link_counts.consecutive("down", link_counts.FILE))
        check(ALL_CONSECUTIVE, link_counts.consecutive("down"))
