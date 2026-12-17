"""Known-answer tests of the faulty table files the bench builds (plan L5-7, L5-8).

The expected bytes are built here by hand for the default configuration (a string length of 8 bytes), with the
byte positions written out; nothing is taken from the dictionary or from the table script.
They need fprime-gds and the JSON dictionary of the built Ref deployment, as the bench does.
"""
import pathlib
import struct
import sys
import zlib

import pytest

ROOT = pathlib.Path(__file__).resolve().parents[4]
sys.path.insert(0, str(ROOT / "Svc" / "SeqScheduler" / "test" / "bench"))
import seqsched_bench as bench  # noqa: E402

DICTIONARY = (
    ROOT
    / "TestDeploymentsProject"
    / "build-artifacts"
    / "Linux"
    / "Ref"
    / "dict"
    / "RefTopologyDictionary.json"
)
YEAR_2100 = 4102444800
# A row of T-BASE: time base 2, context 0, seconds, microseconds 0, mode 0, name length 9, name, policy 0, false
ROW = struct.pack(">HBIIBQ", 2, 0, YEAR_2100, 0, 0, 9) + b"short.bin" + bytes([0, 0])
ROW_3_AT = 3 + 3 * 31


def seal(body):
    return bytes(body) + struct.pack(">I", zlib.crc32(bytes(body)) & 0xFFFFFFFF)


def base():
    """T-BASE less its checksum."""
    return bytearray(struct.pack(">BH", 2, 16) + ROW * 16)


@pytest.fixture(scope="module")
def dictionary():
    assert DICTIONARY.is_file(), f"build Ref first: {DICTIONARY} is missing"
    return str(DICTIONARY)


def test_row_positions():
    assert len(ROW) == 31 and ROW_3_AT == 96
    assert len(seal(base())) == 503


def test_bad_mode_file(dictionary):
    want = base()
    assert want[107] == 0
    want[107] = 3
    assert bench.resealed_bytes("T-BADMODE", dictionary) == seal(want)


def test_bad_enabled_file(dictionary):
    want = base()
    assert want[126] == 0
    want[126] = 0xFF
    assert bench.resealed_bytes("T-BADENABLED", dictionary) == seal(want)


def test_long_name_file(dictionary):
    want = base()
    assert want[108:116] == (9).to_bytes(8, "big") and want[116:125] == b"short.bin"
    want[108:125] = (241).to_bytes(8, "big") + b"n" * 241
    got = bench.resealed_bytes("T-LONGNAME", dictionary)
    assert got == seal(want)
    assert len(got) == 735


def test_extra_byte_file(dictionary):
    got = bench.resealed_bytes("T-EXTRA", dictionary)
    assert got == seal(base() + b"\0")
    assert len(got) == 504


def test_version_1_file(dictionary):
    row = (
        struct.pack(">HBIIBBB", 2, 0, YEAR_2100, 0, 0, 0, 0)
        + b"short.bin"
        + bytes(241 - 9)
    )
    assert len(row) == 255
    got = bench.resealed_bytes("T-V1", dictionary)
    assert got == seal(struct.pack(">BH", 1, 16) + row * 16)
    assert len(got) == 4087


def test_sealed():
    assert bench.sealed(seal(b"abc"))
    assert not bench.sealed(seal(b"abc")[:-1] + b"\0")
    assert not bench.sealed(b"abc")


def test_product_row_is_flat():
    """A record as fprime-dp decodes it (struct RowStatus: the row, then its state) becomes one flat row."""

    def field(value):
        return {"format": "{}", "description": "text", "value": value, "type": "T"}

    record = {
        "Record": {"record_name": "Ref.seqSched.RowRecord"},
        "Data": {
            "row": {
                "format": "{}",
                "description": "text",
                "time": {
                    "format": "{}",
                    "description": "text",
                    "timeBase": field("TB_WORKSTATION_TIME"),
                    "timeContext": field(0),
                    "seconds": field(YEAR_2100),
                    "useconds": field(7),
                },
                "mode": field("ABSOLUTE"),
                "fileName": field("short.bin"),
                "busyPolicy": field("WAIT_FOR_RUNNING"),
                "enabled": field("DISABLED"),
            },
            "state": field("PENDING"),
        },
    }
    assert bench.product_row(record) == {
        "mode": "ABSOLUTE",
        "fileName": "short.bin",
        "busyPolicy": "WAIT_FOR_RUNNING",
        "enabled": "DISABLED",
        "timeBase": "TB_WORKSTATION_TIME",
        "seconds": YEAR_2100,
        "useconds": 7,
        "state": "PENDING",
        "record": "Ref.seqSched.RowRecord",
    }


def test_over_table_17th_row_names_another_file():
    """T-OVER: 17 rows; the 16 that fit name short2.bin, the 17th short.bin, so a load of other rows shows."""
    name, rows = bench.tables()["T-OVER"]
    assert name == "t_over.tbl" and len(rows) == 17
    assert all(r["fileName"] == "short2.bin" for r in rows[:16]) and rows[16]["fileName"] == "short.bin"
