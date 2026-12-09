"""The copies of the shared modules in the two plan directories are the source, byte for byte."""
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent.parent))
import sync_common  # noqa: E402


def test_copies_identical():
    different = [str(copy) for source, copy in sync_common.copies()
                 if not copy.is_file() or copy.read_bytes() != source.read_bytes()]
    assert not different, f"run apid_sequence_common/sync_common.py: {different}"


def test_no_other_file_in_the_copies():
    for plan in sync_common.PLAN_DIRS:
        names = {p.name for p in (sync_common.HERE.parent / plan / sync_common.HERE.name).iterdir()}
        assert names - {"__pycache__"} == set(sync_common.COPIED)
