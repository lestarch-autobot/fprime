"""Known-answer tests of the `final_image` helper of ../int/planted_faults.py: the expected files hold, each defect fails.

Run: python -m pytest -p no:cacheprovider test/kat
"""

import zlib
from pathlib import Path
from types import SimpleNamespace

import pytest
from fth.registry import load_helpers_module

INT = Path(__file__).resolve().parent.parent / "int"
final_image = load_helpers_module(INT / "planted_faults.py").helpers["final_image"]

# Files of record 0 of clients 0 and 1, tag 0x7777, 256 bytes of seeds 0xF1F1 and 0xF2F2, generation 1, written out
# by a separate program from SDD section 4 and plan decision 3
CLIENT_0 = bytes.fromhex(
    "464353310100000000000077770000000100000100371cc44af0db03c72e92e3c4a55504fca40ff177a7b455fa1b19c9"
    "f9a07a84ab893a4b6c6ab10abd541df41ab3d8a186ce448e6109c12f80713293a7b65bb2052241510647e4b48bfb87ae"
    "1016669708b9da044810bba167ce141dc22b11b87e04cf17db1d6edfb08141cfd1d82c2c53b39041161675fa1d841ee0"
    "c4651627788e362ed12bf1e97e97fc459ba23b62454ea50b7c4d2eec73b57fd6be3e5c0d62730080c6705b43c3725273"
    "04d51138bc24cfb57b2348f6f6df058d71d80248af197a3bec9e7d02e5cc48f8ae8fcc7d120270bed159cdbfd041c263"
    "0ba20b22f56e352d521bf0587fc77f469842866748897a886f8893e5dbeab8195e0f1d7c8297934485"
)
CLIENT_1 = bytes.fromhex(
    "464353310100010000000077770000000100000100644f9719a38850947dc1b097f60657aff75ca224f4e706a9484a9a"
    "aaf329d7f8da69183f39e259ee074ea749e08bf2d59d17dd325a927cd32261c0f4e508e1567112025514b7e7d8a8d4fd"
    "434535c45bea89571b43e8f2349d474e917842eb2d579c44884e3d8ce3d2129c828b7f7f00e0c312454526a94ed74db3"
    "973645742bdd657d8278a2ba2dc4af16c8f16831161df6582f1e7dbf20e62c85ed6d0f5e312053d39523081090210120"
    "5786426bef779ce628701ba5a58c56de228b511bfc4a2968bfcd2e51b69f1babfddc9f2e415123ed820a9eec83129130"
    "58f15871a63d667e0148a30b2c942c15cb11d5341bda29db3cdbc0b688b9eb4a0d5c4e2fd158e15cb3"
)


def judge(files):
    """The helper's answer for a record directory with these files."""
    rows = [{"name": n, "size": len(d), "hex": d.hex()} for n, d in files.items()]
    return judge_rows([{"entries": len(files)}] + rows)


def judge_rows(rows):
    """The helper's answer for these evidence rows of the bench action."""
    return final_image(
        SimpleNamespace(
            evidence=lambda action: rows if action == "read_store_files" else []
        )
    )


def good():
    return {
        "c0_r0.a": CLIENT_0,
        "c0_r0.b": CLIENT_0,
        "c1_r0.a": CLIENT_1,
        "c1_r0.b": CLIENT_1,
    }


def changed(content, offset, value, seal=True):
    """The content with one byte set, and a checksum that matches unless `seal` is false."""
    data = bytearray(content)
    assert data[offset] != value
    data[offset] = value
    if seal:
        data[-4:] = zlib.crc32(data[:-4]).to_bytes(4, "big")
    return bytes(data)


def test_expected_files_hold():
    assert judge(good()) == (True, "4 files, defects {}")


@pytest.mark.parametrize(
    "offset, value, seal, defect",
    [
        (0, 0, True, "magic"),
        (4, 2, True, "version"),
        (6, 1, True, "client"),
        (8, 1, True, "recordNumber"),
        (12, 0x78, True, "typeTag"),
        (16, 2, True, "generation"),
        (20, 1, True, "dataSize"),
        (21, CLIENT_0[21] ^ 1, True, "data"),
        (276, CLIENT_0[276] ^ 1, True, "data"),
        (277, CLIENT_0[277] ^ 1, False, "CRC"),
        (280, CLIENT_0[280] ^ 1, False, "CRC"),
    ],
)
def test_one_wrong_byte_fails(offset, value, seal, defect):
    holds, seen = judge(good() | {"c0_r0.b": changed(CLIENT_0, offset, value, seal)})
    assert not holds
    assert defect in seen and "c0_r0.b" in seen


def test_crc_of_other_byte_order_fails():
    assert not judge(good() | {"c0_r0.a": CLIENT_0[:-4] + CLIENT_0[:-5:-1]})[0]


def test_file_of_the_other_client_fails():
    assert not judge(good() | {"c1_r0.a": CLIENT_0})[0]


@pytest.mark.parametrize("content", [b"", CLIENT_0[:-1], CLIENT_0 + b"\0"])
def test_wrong_size_fails(content):
    assert not judge(good() | {"c0_r0.a": content})[0]


def test_missing_or_extra_file_fails():
    files = good()
    del files["c1_r0.b"]
    assert not judge(files)[0]
    assert not judge(good() | {"c0_r0.tmp": CLIENT_0})[0]
    assert judge({}) == (False, "files []")


def test_incomplete_read_is_unverified():
    row = {"name": "c0_r0.a", "size": len(CLIENT_0), "hex": CLIENT_0.hex()}
    for rows in ([], [{"entries": 4}, row], [row]):
        holds, _, _, unverified = judge_rows(rows)
        assert not holds and unverified
