"""APIDGEN system test L0-2 (plan.json)."""
import pytest

from apidgen_common import *  # noqa: F401,F403


@pytest.mark.req(*reqs("ApidSequenceGenerator", "002 003"))
def test_L0_2(window, send, bench, check, require):
    with window(12, 13):
        require("STD")
        bench.wait(5)
        bracket(bench, 2)
        link_rows(bench)
        check("ABS")
        check(ALL_CONSECUTIVE, link_counts.consecutive("down"))
        check(TWO_APIDS, link_counts.apids_downlinked(2))
