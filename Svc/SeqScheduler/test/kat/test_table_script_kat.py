"""Known-answer tests of scripts/seq_schedule_table.py.

They need the JSON dictionary of the built Ref deployment: the script takes the file layout from it.
The expected bytes are written out here by hand for the default configuration, not taken from the dictionary.
"""
import pathlib
import struct
import sys
import zlib

import pytest

ROOT = pathlib.Path(__file__).resolve().parents[4]
sys.path.insert(0, str(ROOT / "Svc" / "SeqScheduler" / "scripts"))
import seq_schedule_table as table  # noqa: E402

DICTIONARY = (
    ROOT
    / "TestDeploymentsProject"
    / "build-artifacts"
    / "Linux"
    / "Ref"
    / "dict"
    / "RefTopologyDictionary.json"
)
ROW = {
    "timeBase": "TB_WORKSTATION_TIME",
    "seconds": 1800000000,
    "useconds": 5,
    "mode": "ABSOLUTE",
    "busyPolicy": "CANCEL_RUNNING",
    "enabled": "ENABLED",
    "fileName": "/seq/a.bin",
}
EMPTY = {
    "timeBase": "TB_NONE",
    "seconds": 0,
    "useconds": 0,
    "mode": "ABSOLUTE",
    "busyPolicy": "WAIT_FOR_RUNNING",
    "enabled": "DISABLED",
    "fileName": "",
}
# ROW in the default configuration: time base, context, seconds, microseconds, mode, name length, name, policy, enabled
ROW_BYTES = (
    struct.pack(">HBIIBQ", 2, 0, 1800000000, 5, 0, 10) + b"/seq/a.bin" + bytes([1, 1])
)
NAME_AT = 3 + 20


@pytest.fixture(scope="module")
def model():
    assert DICTIONARY.is_file(), f"build Ref first: {DICTIONARY} is missing"
    return table.Model(str(DICTIONARY))


def resealed(data):
    body = bytes(data[:-4])
    return body + struct.pack(">I", zlib.crc32(body) & 0xFFFFFFFF)


def test_round_trip_and_defaults(model):
    data = table.pack_table(
        model, [ROW, {}, {"seconds": 7, "mode": "START_RELATIVE", "fileName": "b.bin"}]
    )
    rows = table.unpack_table(model, data)
    assert rows[0] == ROW
    assert rows[1] == EMPTY
    # "enabled" defaults to "has a file name"
    assert rows[2] == {
        "timeBase": "TB_NONE",
        "seconds": 7,
        "useconds": 0,
        "mode": "START_RELATIVE",
        "busyPolicy": "WAIT_FOR_RUNNING",
        "enabled": "ENABLED",
        "fileName": "b.bin",
    }
    # A row is 22 bytes and its name; nothing is padded
    assert len(data) == 3 + (22 + 10) + 22 + (22 + 5) + 4


def test_bytes_are_those_of_the_sdd(model):
    data = table.pack_table(model, [ROW])
    body = bytes([2, 0, 1]) + ROW_BYTES
    assert data == body + struct.pack(">I", zlib.crc32(body) & 0xFFFFFFFF)
    assert table.pack_table(model, []) == resealed(bytes([2, 0, 0]) + bytes(4))


def test_longest_name_is_held_whole(model):
    name = "n" * 240
    data = table.pack_table(model, [dict(ROW, fileName=name)])
    assert len(data) == 3 + 22 + 240 + 4
    assert table.unpack_table(model, data)[0]["fileName"] == name


@pytest.mark.parametrize(
    "offset, value",
    [
        (3 + 7, struct.pack(">I", 1000000)),  # microseconds
        (3, struct.pack(">H", 4)),  # time base that is no member
        (3 + 11, b"\x03"),  # mode
        (NAME_AT + 10, b"\x03"),  # busy policy
        (NAME_AT + 11, b"\x02"),  # enabled value that is no member of Fw.Enabled
        (NAME_AT + 11, b"\xff"),  # the serialized true of a bool
        (NAME_AT + 2, b"\0"),  # NUL inside the name
        (NAME_AT + 2, b"\xff"),  # not ASCII
        (3 + 12, struct.pack(">Q", 241)),  # name longer than a row holds
        (3 + 12, struct.pack(">Q", 12)),  # name ending past the start of the checksum
        (3 + 12, struct.pack(">Q", 9)),  # row ending before the checksum
        (1, struct.pack(">H", 2)),  # one row fewer than the header counts
        (0, b"\x01"),
        (0, b"\x03"),  # another version
    ],
)
def test_read_rejects_what_the_component_rejects(model, offset, value):
    data = bytearray(table.pack_table(model, [ROW]))
    data[offset : offset + len(value)] = value
    with pytest.raises(table.TableError):
        table.unpack_table(model, resealed(data))


def test_read_rejects_an_enabled_row_with_no_name(model):
    body = bytes([2, 0, 1]) + struct.pack(">HBIIBQ", 2, 0, 5, 0, 0, 0) + bytes([0, 1])
    with pytest.raises(table.TableError):
        table.unpack_table(model, resealed(body + bytes(4)))


def test_read_rejects_a_damaged_file(model):
    data = table.pack_table(model, [ROW])
    for bad in (
        data[:-1],
        data + b"\0",
        bytes([1]) + data[1:],
        data[:20] + bytes([data[20] ^ 1]) + data[21:],
        b"",
        data[:6],
    ):
        with pytest.raises(table.TableError):
            table.unpack_table(model, bad)


@pytest.mark.parametrize(
    "row",
    [
        dict(ROW, useconds=1000000),
        dict(ROW, mode="NEVER"),
        dict(ROW, fileName=""),
        dict(ROW, fileName="x" * 241),
        dict(ROW, extra=1),
        dict(ROW, enabled=True),
        dict(ROW, enabled="ON"),
        dict(ROW, fileName="a\0b"),
        dict(ROW, timeBase="TB_OTHER"),
        dict(ROW, seconds=-1),
        dict(ROW, seconds=2 ** 32),
        dict(ROW, busyPolicy=7),
        "row",
        dict(ROW, fileName=5),
    ],
)
def test_write_rejects_an_invalid_row(model, row):
    with pytest.raises(table.TableError):
        table.pack_table(model, [row])


def test_write_rejects_more_rows_than_the_header_counts(model):
    with pytest.raises(table.TableError):
        table.pack_table(model, [{}] * 65536)
    with pytest.raises(table.TableError):
        table.pack_table(model, {})


def test_command_line(model, tmp_path, capsys):
    source = tmp_path / "rows.json"
    target = tmp_path / "t.tbl"
    source.write_text('[{"seconds": 7, "mode": "START_RELATIVE", "fileName": "b.bin"}]')
    assert table.main(["--dictionary", str(DICTIONARY), str(source), str(target)]) == 0
    assert table.main(["--dictionary", str(DICTIONARY), "--read", str(target)]) == 0
    assert '"fileName": "b.bin"' in capsys.readouterr().out
    target.write_bytes(target.read_bytes()[:-1])
    assert table.main(["--dictionary", str(DICTIONARY), "--read", str(target)]) == 1
    assert (
        table.main(["--dictionary", str(tmp_path / "none.json"), "--read", str(target)])
        == 1
    )
