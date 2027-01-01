"""Planted faults and the final-image helper of QUAL-FCS (helpers module of plan.json).

Command arguments are integers (plan decision 5).
"""
from fth.registry import helper, planted_fault

T = "storeTester"
S = "fileComponentStore"


def _ld(c, r, size, seed):
    return (f"event {T}.LoadDone(client={c}, record={r}, status=OK, size={size}, "
            f"seed=0x{seed:X}, mismatches=0) count == 1")


@planted_fault("load_wrong_seed", applies_to=["L2-1", "L3-1"],
               fails={"L2-1": [_ld(0, 1, 64, 0x1001)], "L3-1": [_ld(0, 1, 64, 0x5002)]},
               cls="harness-expectation",
               mechanism="LOAD is sent with seed+1: the tester compares against another pattern and reports that seed")
def load_wrong_seed(test_id, command_name, args):
    if command_name == f"{T}.LOAD":
        return list(args[:4]) + [int(args[4]) + 1]
    return None


_ERASE_FIRST = {"L2-2": [0, 2, 0x2222, 4096, 0x2002], "L5-1": [1, 1, 0x5555, 64, 0x8001]}


@planted_fault("erase_before_load", applies_to=["L2-2", "L5-1"], kind="insert",
               fails={"L2-2": [_ld(0, 2, 4096, 0x2002)],
                      "L5-1": [_ld(1, 1, 64, 0x8001),
                               f"event {S}.RecordCopyInvalid(client=1, record=1, copy=A, defect=CRC) count == 1"]},
               cls="uut-state", mechanism="ERASE_RECORD of the record is inserted before its first LOAD")
def erase_before_load(test_id, command_name, args):
    if command_name == f"{T}.LOAD" and [int(a) for a in args] == _ERASE_FIRST.get(test_id):
        return [(f"{S}.ERASE_RECORD", [int(args[0]), int(args[1])]), (command_name, list(args))]
    return None


_SHORT = {"L2-3": [0, 4], "L6-2": [1, 4]}


@planted_fault("load_short", applies_to=["L2-3", "L6-2"],
               fails={"L2-3": [_ld(0, 4, 128, 0x3001), f"delta({S}.LoadsCompleted) == 2"],
                      "L6-2": [_ld(1, 4, 128, 0x3002)]},
               cls="stimulus", mechanism="the LOAD capacity is one byte short, so the load completes BUFFER_TOO_SMALL")
def load_short(test_id, command_name, args):
    if command_name == f"{T}.LOAD" and [int(a) for a in args[:2]] == _SHORT.get(test_id):
        return list(args[:3]) + [int(args[3]) - 1, args[4]]
    return None


@helper("final_image")
def final_image(h, **_):
    """L7-1: parse the bench's read of the record directory. Built with the harness (DEVELOPMENT lane)."""
    raise NotImplementedError("built with the harness after gate 1")
