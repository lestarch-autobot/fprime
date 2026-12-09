"""Test code shared by the APIDVAL and APIDGEN plans.

This directory is the one source. `sync_common.py` copies the modules the tests import (`COPIED` there) into
`apid_sequence_common/` inside each plan directory, because the test tool pins and delivers only files below a
plan's own test directory. `kat/test_copies_identical.py` fails when a copy differs from the source.
"""
