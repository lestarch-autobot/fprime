"""APIDVAL system test L0-1 (plan.json)."""
import pytest

from apidval_common import *  # noqa: F401,F403


def test_L0_1(window, send, bench, check, require):
    with window(10, 11):
        require("STD")
        send("CdhCore.version.VERSION", ["ALL"])
        bracket(bench)
        bench.action("manifest_versions")
        check("ABS")
        check("event CdhCore.version.FrameworkVersion count == 1")
        check("event CdhCore.version.ProjectVersion count == 1")
        check(VERSIONS, link_counts.versions_match)
