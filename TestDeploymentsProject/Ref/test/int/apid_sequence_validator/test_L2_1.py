"""APIDVAL system test L2-1 (plan.json)."""
import pytest

from apidval_common import *  # noqa: F401,F403


@pytest.mark.req(*reqs("003 004"))
def test_L2_1(window, send, bench, check, require):
    with window(20, 21):
        require("STD")
        send("CdhCore.cmdDisp.CMD_NO_OP")
        send("CdhCore.cmdDisp.CMD_NO_OP")
        send("CdhCore.cmdDisp.CMD_NO_OP")
        send("CdhCore.cmdDisp.CMD_NO_OP")
        send("CdhCore.cmdDisp.CMD_NO_OP")
        send("CdhCore.cmdDisp.CMD_NO_OP_STRING", ["APIDVAL"])
        send("CdhCore.cmdDisp.CMD_NO_OP")
        send("CdhCore.cmdDisp.CMD_NO_OP")
        send("CdhCore.cmdDisp.CMD_NO_OP")
        send("CdhCore.cmdDisp.CMD_NO_OP")
        bracket(bench)
        check("ABS")
        check("event CdhCore.cmdDisp.NoOpReceived count == 9")
        check("event CdhCore.cmdDisp.NoOpStringReceived(message=APIDVAL) count == 1")
        check("event ComCcsds.apidSequenceValidator.SequenceCountMismatch count == 0")
        check("delta(ComCcsds.apidSequenceValidator.MismatchCount) == 0")
        check(UPLINK_CONSECUTIVE, link_counts.consecutive("up", link_counts.COMMAND))
