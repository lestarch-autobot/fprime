#!/usr/bin/env python3
"""Write or read a Svc::SeqScheduler table file (SDD section 4.2).

  seq_schedule_table.py --dictionary dict.json rows.json schedule.tbl   write a table file from a JSON list of rows
  seq_schedule_table.py --dictionary dict.json --read schedule.tbl      print the rows of a table file as JSON

Each row is a JSON object:

  {"timeBase": "TB_WORKSTATION_TIME", "seconds": 1800000000, "useconds": 0,
   "mode": "ABSOLUTE", "busyPolicy": "WAIT_FOR_RUNNING", "enabled": "ENABLED",
   "fileName": "/seq/downlink.bin"}

"timeBase" and "useconds" default to TB_NONE and 0, "busyPolicy" to WAIT_FOR_RUNNING and
"enabled" to ENABLED when the row has a file name, else DISABLED. An empty object is an empty row.

The file is the serialized Svc.SeqScheduler.TableFileHeader, the serialized Svc.SeqScheduler.Row of each row and a
checksum. The header, the row and every size in them come from the JSON dictionary of the deployment the file is
for, read with fprime-gds; this script holds no layout of its own. The checksum is the default Utils::Hash, CRC-32.
"""
import argparse
import json
import struct
import sys
import zlib

from fprime_gds.common.models.dictionaries import Dictionaries
from fprime_gds.common.models.serialize.type_exceptions import TypeException

HEADER_TYPE = "Svc.SeqScheduler.TableFileHeader"
ROW_TYPE = "Svc.SeqScheduler.Row"
VERSION_CONSTANT = "Svc.SeqScheduler.TableFileVersion"
DIGEST = struct.Struct(">I")
FIELDS = {
    "timeBase",
    "seconds",
    "useconds",
    "mode",
    "busyPolicy",
    "enabled",
    "fileName",
}


class TableError(Exception):
    """A row, file or dictionary that does not give a valid table"""


class Model:
    """The table file types of one deployment dictionary"""

    def __init__(self, dictionary):
        with open(dictionary, encoding="utf-8"):
            pass  # a missing dictionary is reported as a file error
        try:
            loaded = Dictionaries.load_dictionaries_into_config(dictionary)
            self.header = loaded.typedefs_name[HEADER_TYPE]
            self.row = loaded.typedefs_name[ROW_TYPE]
            self.version = loaded.constant_name[VERSION_CONSTANT]
        except KeyError as error:
            raise TableError(f"the dictionary does not define {error}") from None


def checksum(body):
    """The checksum Utils::Hash gives the bytes of a file"""
    return DIGEST.pack(zlib.crc32(body) & 0xFFFFFFFF)


def check_row(row, index):
    """The checks the component makes on a deserialized row (SDD section 4.2)"""
    if not row["fileName"].isascii() or "\0" in row["fileName"]:
        raise TableError(f"row {index}: fileName must be ASCII with no NUL character")
    if not 0 <= row["time"]["useconds"] <= 999999:
        raise TableError(f"row {index}: useconds must be from 0 to 999999")
    if row["enabled"] == "ENABLED" and not row["fileName"]:
        raise TableError(f"row {index}: an enabled row needs a fileName")


def pack_row(model, row, index):
    """One serialized row of the file from its JSON object"""
    if not isinstance(row, dict):
        raise TableError(f"row {index}: not a JSON object")
    unknown = set(row) - FIELDS
    if unknown:
        raise TableError(f"row {index}: unknown field(s) {', '.join(sorted(unknown))}")
    file_name = row.get("fileName", "")
    value = {
        "time": {
            "timeBase": row.get("timeBase", "TB_NONE"),
            "timeContext": 0,
            "seconds": row.get("seconds", 0),
            "useconds": row.get("useconds", 0),
        },
        "mode": row.get("mode", "ABSOLUTE"),
        "fileName": file_name,
        "busyPolicy": row.get("busyPolicy", "WAIT_FOR_RUNNING"),
        "enabled": row.get("enabled", "ENABLED" if file_name else "DISABLED"),
    }
    try:
        serialized = model.row(value).serialize()
    except TypeException as error:
        raise TableError(f"row {index}: {error}") from None
    check_row(value, index)
    return serialized


def pack_table(model, rows):
    """The bytes of a table file"""
    if not isinstance(rows, list):
        raise TableError("the input must be a JSON list of rows")
    try:
        header = model.header(
            {"version": model.version, "rowCount": len(rows)}
        ).serialize()
    except TypeException as error:
        raise TableError(f"{len(rows)} rows: {error}") from None
    body = header + b"".join(pack_row(model, row, i) for i, row in enumerate(rows))
    return body + checksum(body)


def unpack_table(model, data):
    """The rows of a table file, checked in the order the component checks them"""
    header = model.header()
    if len(data) < header.getMaxSize() + DIGEST.size:
        raise TableError("file too short")
    end = len(data) - DIGEST.size
    if data[end:] != checksum(data[:end]):
        raise TableError("checksum mismatch")
    header.deserialize(data, 0)
    if header.val["version"] != model.version:
        raise TableError(f"version {header.val['version']} is not {model.version}")
    offset = header.getSize()
    rows = []
    for index in range(header.val["rowCount"]):
        row = model.row()
        try:
            row.deserialize(data[:end], offset)
        except (TypeException, UnicodeDecodeError) as error:
            raise TableError(f"row {index}: {error}") from None
        offset += row.getSize()
        value = row.val
        check_row(value, index)
        time = value.pop("time")
        rows.append(
            {
                "timeBase": time["timeBase"],
                "seconds": time["seconds"],
                "useconds": time["useconds"],
                "mode": value["mode"],
                "busyPolicy": value["busyPolicy"],
                "enabled": value["enabled"],
                "fileName": value["fileName"],
            }
        )
    if offset != end:
        raise TableError(f"{end - offset} bytes between the last row and the checksum")
    return rows


def main(argv=None):
    """Command line"""
    parser = argparse.ArgumentParser(
        description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter
    )
    parser.add_argument(
        "input", help="JSON list of rows, or the table file with --read"
    )
    parser.add_argument("output", nargs="?", help="table file to write")
    parser.add_argument(
        "--read", action="store_true", help="print the rows of a table file as JSON"
    )
    parser.add_argument(
        "--dictionary",
        required=True,
        help="JSON dictionary of the deployment the file is for",
    )
    args = parser.parse_args(argv)
    try:
        model = Model(args.dictionary)
        if args.read:
            with open(args.input, "rb") as handle:
                rows = unpack_table(model, handle.read())
            json.dump(rows, sys.stdout, indent=2)
            sys.stdout.write("\n")
            return 0
        if args.output is None:
            parser.error("an output file is required")
        with open(args.input, encoding="utf-8") as handle:
            data = pack_table(model, json.load(handle))
        with open(args.output, "wb") as handle:
            handle.write(data)
        return 0
    except (TableError, OSError, json.JSONDecodeError) as error:
        print(f"error: {error}", file=sys.stderr)
        return 1


if __name__ == "__main__":
    sys.exit(main())
