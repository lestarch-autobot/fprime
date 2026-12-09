#!/usr/bin/env python3
"""Copy the shared test modules into each plan directory.

The test tool pins and delivers only the Python files below a plan's own test directory (`fth manifest
--tests`), so a module the tests of both plans import must lie in both. This directory is the one source;
run this script after changing a module named in `COPIED`. `kat/test_copies_identical.py` fails when a copy
differs from its source.
"""
import shutil
from pathlib import Path

HERE = Path(__file__).resolve().parent
COPIED = ("__init__.py", "names.py", "link_counts.py")
PLAN_DIRS = ("apid_sequence_validator", "apid_sequence_generator")


def copies():
    """(source, copy) of every copied module in every plan directory."""
    return [(HERE / name, HERE.parent / plan / HERE.name / name) for plan in PLAN_DIRS for name in COPIED]


if __name__ == "__main__":
    for source, copy in copies():
        copy.parent.mkdir(exist_ok=True)
        shutil.copyfile(source, copy)
        print(f"{copy.relative_to(HERE.parent)}")
