"""APIDVAL system test L0-2 (plan.json)."""
import pytest

from apidval_common import *  # noqa: F401,F403


@pytest.mark.req(*reqs("003 014 017 018"))
def test_L0_2(window, send, bench, check, require):
    with window(12, 13):
        require("STD")
        bracket(bench)
        check("ABS")
        check("event ComCcsds.apidSequenceValidator.SequenceCountMismatch count == 0")
        check("last(ComCcsds.apidSequenceValidator.MismatchCount) == 0")
        check("last(ComCcsds.apidSequenceValidator.ReportingEnabled) == ENABLED")
        check(UPLINK_CONSECUTIVE, link_counts.consecutive("up", link_counts.COMMAND))
