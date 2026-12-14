"""Known-answer test: every event argument a check, a helper tuple or the menu names is a group of that event's pattern.

A check that names an argument of an event with no pattern, or one the pattern lacks, counts 0 on any record.
"""

import json
import pathlib
import re

HERE = pathlib.Path(__file__).resolve().parent
INT = HERE.parent / "int"
PATTERNS = json.loads((INT / "plan.json").read_text(encoding="utf-8"))["event_patterns"]

CHECK = re.compile(r"event (?P<name>\w+\.\w+)\((?P<args>[^)]*)\)")
TUPLE = re.compile(r"\(\s*\"(?P<name>\w+\.\w+)\"\s*,\s*\{(?P<args>[^}]*)\}")
KEY = re.compile(r"\"(\w+)\"\s*:")


def named_arguments(text):
    """Return the (event, argument) pairs the text names in checks and in helper tuples."""
    found = set()
    for match in CHECK.finditer(text):
        for part in filter(None, (part.strip() for part in match["args"].split(","))):
            found.add((match["name"], part.split("=")[0].strip()))
    for match in TUPLE.finditer(text):
        for key in KEY.findall(match["args"]):
            found.add((match["name"], key))
    return found


def groups(name):
    return set(re.compile(PATTERNS[name]).groupindex) if name in PATTERNS else set()


def test_the_scan_finds_both_forms():
    text = 'check("event a.B(x=1, y=two) count == 1")\nprecedes(("c.D", {"row": 2}), ("e.F", {}))'
    assert named_arguments(text) == {("a.B", "x"), ("a.B", "y"), ("c.D", "row")}


def test_every_named_argument_is_a_group_of_its_pattern():
    sources = sorted(INT.glob("*.py")) + [INT / "plan.json", INT / "faults-menu.json"]
    named = set()
    for source in sources:
        text = source.read_text(encoding="utf-8")
        named |= named_arguments(
            text.replace('\\"', '"') if source.suffix == ".json" else text
        )
    assert len(named) > 40  # the scan reads the harness, not nothing
    missing = sorted((name, arg) for name, arg in named if arg not in groups(name))
    assert missing == []


def test_the_fault_of_decision_53_is_caught():
    assert "fileRows" in groups("seqSched.TableFileRowsDropped")
    assert groups("seqSched.NoSuchEvent") == set()
