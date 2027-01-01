"""Planted faults and the final-image helper of QUAL-FCS (helpers module of plan.json).

Command arguments are integers (plan decision 5).
"""

import struct
import zlib

from fth.registry import helper, planted_fault

T = "storeTester"
S = "fileComponentStore"


def _ld(c, r, size, seed):
    return (
        f"event {T}.LoadDone(client={c}, record={r}, status=OK, size={size}, "
        f"seed=0x{seed:X}, mismatches=0) count == 1"
    )


@planted_fault(
    "load_wrong_seed",
    applies_to=["L2-1", "L3-1"],
    fails={"L2-1": [_ld(0, 1, 64, 0x1001)], "L3-1": [_ld(0, 1, 64, 0x5002)]},
    cls="harness-expectation",
    mechanism="LOAD is sent with seed+1: the tester compares against another pattern and reports that seed",
)
def load_wrong_seed(test_id, command_name, args):
    if command_name == f"{T}.LOAD":
        return list(args[:4]) + [int(args[4]) + 1]
    return None


_ERASE_FIRST = {
    "L2-2": [0, 2, 0x2222, 4096, 0x2002],
    "L5-1": [1, 1, 0x5555, 64, 0x8001],
}


@planted_fault(
    "erase_before_load",
    applies_to=["L2-2", "L5-1"],
    kind="insert",
    fails={
        "L2-2": [_ld(0, 2, 4096, 0x2002)],
        "L5-1": [
            _ld(1, 1, 64, 0x8001),
            f"event {S}.RecordCopyInvalid(client=1, record=1, copy=A, defect=CRC) count == 1",
        ],
    },
    cls="uut-state",
    mechanism="ERASE_RECORD of the record is inserted before its first LOAD",
)
def erase_before_load(test_id, command_name, args):
    if command_name == f"{T}.LOAD" and [int(a) for a in args] == _ERASE_FIRST.get(
        test_id
    ):
        return [
            (f"{S}.ERASE_RECORD", [int(args[0]), int(args[1])]),
            (command_name, list(args)),
        ]
    return None


_SHORT = {"L2-3": [0, 4], "L6-2": [1, 4]}


@planted_fault(
    "load_short",
    applies_to=["L2-3", "L6-2"],
    fails={
        "L2-3": [_ld(0, 4, 128, 0x3001), f"delta({S}.LoadsCompleted) == 2"],
        "L6-2": [_ld(1, 4, 128, 0x3002)],
    },
    cls="stimulus",
    mechanism="the LOAD capacity is one byte short, so the load completes BUFFER_TOO_SMALL",
)
def load_short(test_id, command_name, args):
    if command_name == f"{T}.LOAD" and [int(a) for a in args[:2]] == _SHORT.get(
        test_id
    ):
        return list(args[:3]) + [int(args[3]) - 1, args[4]]
    return None


HEADER = struct.Struct(
    ">IBHHIII"
)  # Svc.FileComponentStore.RecordHeader, serialized (SDD section 4)
FIELDS = (
    "magic",
    "version",
    "client",
    "recordNumber",
    "typeTag",
    "generation",
    "dataSize",
)
SEEDS = {(0, 0): 0xF1F1, (1, 0): 0xF2F2}  # (client, record): seed stored by L7-1
TAG, SIZE = 0x7777, 256


def pattern(seed, size):
    """Data of a record (plan decision 3)."""
    data = bytearray()
    for i in range(size):
        x = (seed ^ ((i + 1) * 0x9E3779B9)) & 0xFFFFFFFF or 0xFFFFFFFF
        x ^= (x << 13) & 0xFFFFFFFF
        x ^= x >> 17
        x ^= (x << 5) & 0xFFFFFFFF
        data.append(x & 0xFF)
    return bytes(data)


def file_defects(content, client, record):
    """What is wrong with the content of one file of a record, by name; empty when the file is as the SDD says."""
    if len(content) != HEADER.size + SIZE + 4:
        return [f"size {len(content)}"]
    header = HEADER.unpack_from(content)
    want = (0x46435331, 1, client, record, TAG, 1, SIZE)
    defects = [
        f"{n} {got:#x}" for n, got, exp in zip(FIELDS, header, want) if got != exp
    ]
    if content[HEADER.size : -4] != pattern(SEEDS[client, record], SIZE):
        defects.append("data")
    if struct.pack(">I", zlib.crc32(content[:-4])) != content[-4:]:
        defects.append("CRC")
    return defects


@helper("final_image")
def final_image(h, **_):
    """L7-1: the files of the record directory, as the bench read them, against the SDD file format and the seeds."""
    read = h.evidence("read_store_files")
    rows = [row for row in read if "name" in row]
    if {"entries": len(rows)} not in read:  # the action did not run or was cut short
        return False, f"incomplete read: {len(rows)} files", [], True
    names = sorted(row["name"] for row in rows)
    want = {f"c{c}_r{r}.{copy}": (c, r) for c, r in SEEDS for copy in "ab"}
    if names != sorted(want):
        return False, f"files {names}"
    found = {
        row["name"]: file_defects(bytes.fromhex(row["hex"]), *want[row["name"]])
        for row in rows
    }
    wrong = {name: defects for name, defects in found.items() if defects}
    return not wrong, f"{len(rows)} files, defects {wrong}"
