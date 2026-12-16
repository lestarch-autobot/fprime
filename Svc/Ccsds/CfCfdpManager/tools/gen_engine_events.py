#!/usr/bin/env python3
"""Generate the typed F Prime events of the CF engine events.

Reads every CFE_EVS_SendEvent call of the vendored engine sources (cf/fsw/src/*.c) and the event
identifiers and descriptions of cf/fsw/inc/cf_eventids.h, and writes:

  EngineEvents.fppi             one F Prime event per engine event, with typed arguments
  EngineEventDispatch.cpp       the event text each identifier is raised with, and the call of its event
  test/ut/EngineEventCases.cpp  one unit test per engine event
  test/ut/EngineEventAccessors.inc  the event histories the unit tests read
  docs/sdd.md                   the table of the events, between its two marker lines

Usage: gen_engine_events.py [--check]
  --check  write nothing; exit 1 when a generated file differs from what the sources give

Run it after the files of cf/ are replaced by another tag (SDD section 3.7), review the difference,
and commit the five files.
"""
import pathlib
import re
import sys

ROOT = pathlib.Path(__file__).resolve().parent.parent
SOURCES = ROOT / "cf" / "fsw" / "src"
EVENT_IDS = ROOT / "cf" / "fsw" / "inc" / "cf_eventids.h"

# F Prime event identifiers of the engine events start here; the engine identifier is added
ID_BASE = 0x100
ARGS_HEADER = ROOT / "EngineEventArgs.hpp"
# Number of events the engine sources of the vendored tag raise. A tag that raises another number changes
# it here, so that an event the tool no longer finds is an error and not a line of a difference.
EXPECTED_EVENTS = 60


def limit(name):
    """A limit of EngineEventArgs.hpp, which is what reads the arguments at run time."""
    match = re.search(
        r"static constexpr \w+ %s = (\d+);" % name,
        ARGS_HEADER.read_text(encoding="utf-8"),
    )
    if not match:
        fail("EngineEventArgs.hpp has no constant %s" % name)
    return int(match.group(1))


# Characters of a string argument of an event, most arguments of an event, and longest event text
STRING_SIZE = limit("MAX_TEXT_SIZE")
MAX_ARGUMENTS = limit("MAX_ARGS")
MAX_SPEC_SIZE = limit("MAX_SPEC_SIZE")

SEVERITY = {
    "CFE_EVS_EventType_DEBUG": ("diagnostic", "DIAGNOSTIC"),
    "CFE_EVS_EventType_INFORMATION": ("activity low", "ACTIVITY_LO"),
    "CFE_EVS_EventType_ERROR": ("warning low", "WARNING_LO"),
    "CFE_EVS_EventType_CRITICAL": ("warning low", "WARNING_LO"),
}

# Argument name and F Prime type by the C expression the engine passes; the first pattern that is found
# in the expression decides. A type of None is taken from the conversion (TYPE_OF_CONVERSION).
ARGUMENTS = [
    (r"GetPrintClass|cfdp_class", "cfdpClass", "U8"),
    (r"src_eid|source_eid", "srcEid", "Cfdp.EntityId"),
    (r"peer_eid", "peerEid", "Cfdp.EntityId"),
    (r"destination_eid|dest_id", "destEid", "Cfdp.EntityId"),
    (r"local_eid", "localEid", "Cfdp.EntityId"),
    (r"seq_num|sequence_num", "seqNum", "Cfdp.TransactionSeq"),
    (r"CF_CODEC_GET_SIZE", "pduSize", None),
    (r"txn_stat", "txnStatus", None),
    (r"sub_state", "subState", None),
    (r"directive_code", "directiveCode", None),
    (r"bad_sr", "badSegmentRequests", None),
    (r"filename\.length", "nameLength", None),
    (r"crc\.result", "computedCrc", None),
    (r"eof_crc", "eofCrc", None),
    (r"eof_size", "eofSize", None),
    (r"fsize", "fileSize", None),
    (r"read_size", "readSize", None),
    (r"actual_bytes", "actualBytes", None),
    (r"data_len", "dataLength", None),
    (r"offset|foffs", "fileOffset", None),
    (r"\blen\b", "dataLength", None),
    (r"mid_input", "messageId", None),
    (r"OS_ObjectIdToInteger", "fileId", None),
    (r"MoveDest", "moveDest", None),
    (r"SubjectFile", "subjectFile", None),
    (r"TempName", "tempFile", None),
    (r"nbuf", "pipeName", None),
    (r"sem_name", "semName", None),
    (r"dest_buf|dst_filename", "destFile", None),
    (r"src_filename", "srcFile", None),
    (r"\bret\b|\bfret\b|OsStatus|\bstatus\b", "osStatus", None),
]

# F Prime type and format of an argument by its conversion, unless ARGUMENTS names the type. The engine
# gives %lu and %lx only 32-bit values cast to unsigned long (entity IDs, sequence numbers, sizes, CRCs,
# cFE status), so they are U32; %ld carries OSAL status and file offsets, signed, and is I64.
TYPE_OF_CONVERSION = {
    "d": ("I32", "{}"),
    "u": ("U32", "{}"),
    "x": ("U32", "{x}"),
    "ld": ("I64", "{}"),
    "lu": ("U32", "{}"),
    "lx": ("U32", "{x}"),
    "s": ("string size %d" % STRING_SIZE, "{}"),
}

CONVERSION = re.compile(r"%([-0 ]*)(\d*)(\.\*)?(l?)([duxs])")


def fail(message):
    sys.exit("gen_engine_events.py: " + message)


def split_arguments(body):
    """Split the argument list of a call at its top-level commas."""
    parts, depth, current, quoted, k = [], 0, "", False, 0
    while k < len(body):
        c = body[k]
        if quoted:
            current += c
            if c == "\\":
                current += body[k + 1]
                k += 1
            elif c == '"':
                quoted = False
        elif c == '"':
            quoted = True
            current += c
        elif c in "([":
            depth += 1
            current += c
        elif c in ")]":
            depth -= 1
            current += c
        elif c == "," and depth == 0:
            parts.append(current.strip())
            current = ""
        else:
            current += c
        k += 1
    parts.append(current.strip())
    return parts


def call_sites():
    """Every CFE_EVS_SendEvent call: (file, line, [identifier names], type, C text of the format, [expressions])."""
    sites = []
    for path in sorted(SOURCES.glob("*.c")):
        text = path.read_text(encoding="utf-8")
        for match in re.finditer(r"CFE_EVS_SendEvent\s*\(", text):
            j, depth = match.end(), 1
            while depth:
                c = text[j]
                if c == '"':
                    j += 1
                    while text[j] != '"':
                        j += 2 if text[j] == "\\" else 1
                elif c == "(":
                    depth += 1
                elif c == ")":
                    depth -= 1
                j += 1
            parts = split_arguments(text[match.end() : j - 1])
            literals = re.findall(r'"((?:[^"\\]|\\.)*)"', parts[2])
            if not literals or re.sub(r'"(?:[^"\\]|\\.)*"|\s', "", parts[2]):
                fail(
                    "%s: the event text is not a string literal: %s"
                    % (path.name, parts[2])
                )
            line = text[: match.start()].count("\n") + 1
            if parts[0].endswith("_EID") or parts[0].startswith("CF_EID_"):
                names = [parts[0]]
            else:
                # a variable: the identifiers assigned to it in its function, before the call. A function
                # of the engine ends with a brace in the first column.
                before = text[: match.start()]
                before = before[before.rfind("\n}") + 1 :]
                names = re.findall(
                    r"\b%s\s*=\s*(CF_\w+)\s*;" % re.escape(parts[0]), before
                )
                if not names:
                    fail(
                        "%s:%d: no identifier found for '%s'"
                        % (path.name, line, parts[0])
                    )
            sites.append(
                (
                    path.name,
                    line,
                    names,
                    parts[1],
                    "".join(literals),
                    [re.sub(r"\s+", " ", p) for p in parts[3:]],
                )
            )
    return sites


def event_ids():
    """Number, brief and cause of each identifier of cf_eventids.h."""
    text = EVENT_IDS.read_text(encoding="utf-8")
    result = {}
    for match in re.finditer(
        r"/\*\*(.*?)\*/\s*#define\s+(CF_\w+)\s+\(?(\d+)\)?", text, re.S
    ):
        comment, name, number = match.group(1), match.group(2), int(match.group(3))
        lines = [re.sub(r"^\s*\*\s?", "", line).strip() for line in comment.split("\n")]
        brief = " ".join(lines)
        brief = re.search(r"\\brief\s+(.*?)(?:\\par|$)", brief)
        brief = (
            re.sub(r"\s+Event ID\s*$", "", brief.group(1).strip()) if brief else name
        )
        cause = re.search(r"\\par Cause:\s*(.*)$", " ".join(lines))
        cause = re.sub(r"\s+", " ", cause.group(1)).strip() if cause else ""
        result[name] = (number, brief, cause)
    return result


def event_name(identifier):
    tokens = [t for t in identifier.split("_") if t not in ("CF", "EID")]
    return "Cf" + "".join(t.capitalize() for t in tokens)


def c_unescape(text):
    return (
        text.replace("\\'", "'")
        .replace('\\"', '"')
        .replace("\\n", "\n")
        .replace("\\\\", "\\")
    )


def describe(site):
    """The arguments and the F Prime format of one call site."""
    path, line, _, _, spec, expressions = site
    where = "%s:%d" % (path, line)
    arguments, fpp_format, position, index, used = [], "", 0, 0, {}
    text = c_unescape(spec)
    for match in CONVERSION.finditer(text):
        literal = text[position : match.start()]
        if "%" in literal:
            fail("%s: conversion not supported in '%s'" % (where, spec))
        fpp_format += literal.replace("{", "{{").replace("}", "}}")
        position = match.end()
        star, conversion = match.group(3), match.group(4) + match.group(5)
        if star:
            if conversion != "s":
                fail("%s: '.*' is supported for %%s only" % where)
            index += 1
        if index >= len(expressions):
            fail("%s: fewer arguments than conversions" % where)
        expression = expressions[index]
        index += 1
        for pattern, name, fpp_type in ARGUMENTS:
            if re.search(pattern, expression):
                break
        else:
            fail(
                "%s: no argument name for '%s'; add it to ARGUMENTS"
                % (where, expression)
            )
        if conversion == "s" and fpp_type is not None:
            fail("%s: '%s' is given as a string" % (where, expression))
        if conversion == "s" and not re.search(r"File|Dest|Name", name):
            fail(
                "%s: '%s' is a string and its name '%s' is not one of a string"
                % (where, expression, name)
            )
        used[name] = used.get(name, 0) + 1
        if used[name] > 1:
            name += str(used[name])
        arguments.append(
            {
                "name": name,
                "type": fpp_type or TYPE_OF_CONVERSION[conversion][0],
                "conversion": conversion,
                "precision": bool(star),
                "expression": expression,
            }
        )
        fpp_format += TYPE_OF_CONVERSION[conversion][1]
    literal = text[position:]
    if "%" in literal:
        fail("%s: conversion not supported in '%s'" % (where, spec))
    fpp_format += literal.replace("{", "{{").replace("}", "}}")
    if index != len(expressions):
        fail("%s: more arguments than conversions" % where)
    if len(arguments) > MAX_ARGUMENTS:
        fail(
            "%s: more than %d arguments; raise EngineEventArgs::MAX_ARGS and MAX_ARGUMENTS"
            % (where, MAX_ARGUMENTS)
        )
    if len(text) >= MAX_SPEC_SIZE:
        fail("%s: text longer than EngineEventArgs::MAX_SPEC_SIZE" % where)
    return arguments, fpp_format.rstrip("\n").replace("\n", " ").replace('"', "'")


def events():
    ids = event_ids()
    result = {}
    for site in call_sites():
        arguments, fpp_format = describe(site)
        for identifier in site[2]:
            if identifier not in ids:
                fail(
                    "%s:%d: %s is not in cf_eventids.h" % (site[0], site[1], identifier)
                )
            number, brief, cause = ids[identifier]
            if number in result:
                fail(
                    "%s:%d: %s is raised at more than one place"
                    % (site[0], site[1], identifier)
                )
            if site[3] not in SEVERITY:
                fail("%s:%d: event type %s" % (site[0], site[1], site[3]))
            result[number] = {
                "identifier": identifier,
                "number": number,
                "name": event_name(identifier),
                "brief": brief,
                "cause": cause,
                "where": site[0],
                "type": site[3],
                "spec": site[4],
                "arguments": arguments,
                "format": fpp_format,
            }
    if len(result) != EXPECTED_EVENTS:
        fail(
            "%d events found and %d expected: an event call was added to or removed from the engine sources, "
            "or the tool no longer reads one; set EXPECTED_EVENTS when the number is right"
            % (len(result), EXPECTED_EVENTS)
        )
    names = [e["name"] for e in result.values()]
    if len(set(names)) != len(names):
        fail("two identifiers give one event name")
    return [result[n] for n in sorted(result)]


HEADER = "GENERATED by tools/gen_engine_events.py from the engine sources of cf/. Do not edit: run the tool."


def fppi(all_events):
    out = [
        "# " + HEADER,
        "#",
        "# One event per event of the CF engine (cf/fsw/inc/cf_eventids.h), raised when the engine raises it",
        "# with the text this tool read from the engine source. The identifier is 0x%X plus the CF identifier."
        % ID_BASE,
        "# File names come from the remote entity: octets outside 0x20 to 0x7E are replaced by '?'.",
        "",
    ]
    for e in all_events:
        out.append("@ %s (%s, %s)" % (e["brief"], e["identifier"], e["where"]))
        if e["cause"]:
            out.append("@ %s" % e["cause"])
        if e["arguments"]:
            out.append("event %s(" % e["name"])
            for a in e["arguments"]:
                out.append("    %s: %s @< %s" % (a["name"], a["type"], a["expression"]))
            out.append(") \\")
        else:
            out.append("event %s \\" % e["name"])
        out.append("    severity %s \\" % SEVERITY[e["type"]][0])
        out.append("    id 0x%X \\" % (ID_BASE + e["number"]))
        out.append('    format "%s"' % e["format"])
        out.append("")
    return "\n".join(out)


def cpp_value(argument):
    if argument["conversion"] == "s":
        return "args.text(index)"
    cpp_type = argument["type"].replace("Cfdp.", "")
    return "static_cast<%s>(args.integer(index))" % cpp_type


def cpp_type(argument):
    return (
        "Fw::String"
        if argument["conversion"] == "s"
        else argument["type"].replace("Cfdp.", "")
    )


def dispatch(all_events):
    out = [
        "// ======================================================================",
        "// \\title  EngineEventDispatch.cpp",
        "// \\brief  " + HEADER,
        "// ======================================================================",
        "// clang-format off",
        "#include <Svc/Ccsds/CfCfdpManager/cf/fsw/inc/cf_eventids.h>",
        "#include <Fw/Types/Assert.hpp>",
        "#include <Svc/Ccsds/CfCfdpManager/CfCfdpManager.hpp>",
        "#include <Svc/Ccsds/CfCfdpManager/EngineEventArgs.hpp>",
        "",
        "namespace Svc {",
        "namespace Ccsds {",
        "namespace Cfdp {",
        "",
        "namespace {",
        "",
        "//! An engine event and the text the engine raises it with",
        "struct EngineEventSpec {",
        "    U16 eventId;",
        "    const char* spec;",
        "};",
        "",
        "const EngineEventSpec ENGINE_EVENT_SPECS[] = {",
    ]
    for e in all_events:
        out.append('    {%s, "%s"},' % (e["identifier"], e["spec"]))
    out += [
        "};",
        "",
        "}  // namespace",
        "",
        "const char* CfCfdpManager ::engineEventSpec(U16 eventId) {",
        "    // nullptr: not an event of the engine sources this file was generated from",
        "    const char* spec = nullptr;",
        "    for (FwSizeType i = 0; (i < FW_NUM_ARRAY_ELEMENTS(ENGINE_EVENT_SPECS)) && (spec == nullptr); i++) {",
        "        if (ENGINE_EVENT_SPECS[i].eventId == eventId) {",
        "            spec = ENGINE_EVENT_SPECS[i].spec;",
        "        }",
        "    }",
        "    return spec;",
        "}",
        "",
        "void CfCfdpManager ::logEngineEvent(U16 eventId, const EngineEventArgs& args) {",
        "    // Position of the argument read next: the arguments are read in the order of the text",
        "    U8 index = 0;",
        "    switch (eventId) {",
    ]
    for e in all_events:
        out.append("        case %s: {" % e["identifier"])
        for a in e["arguments"]:
            out.append(
                "            const %s %s = %s;" % (cpp_type(a), a["name"], cpp_value(a))
            )
            out.append("            index++;")
        out.append(
            "            this->log_%s_%s(%s);"
            % (
                SEVERITY[e["type"]][1],
                e["name"],
                ", ".join(a["name"] for a in e["arguments"]),
            )
        )
        out.append("            break;")
        out.append("        }")
    out += [
        "        default:",
        "            // engineEventSpec() gave a text for it",
        "            FW_ASSERT(0, static_cast<FwAssertArgType>(eventId));",
        "            break;",
        "    }",
        "    FW_ASSERT(index == args.count(), static_cast<FwAssertArgType>(index),",
        "              static_cast<FwAssertArgType>(args.count()));",
        "}",
        "",
        "}  // namespace Cfdp",
        "}  // namespace Ccsds",
        "}  // namespace Svc",
        "",
    ]
    return "\n".join(out)


def sample(argument, index):
    """C argument the test passes, and the value the event must hold."""
    conversion = argument["conversion"]
    if conversion == "s":
        text = "name%d" % index
        if argument["precision"]:
            # the precision cuts the string
            return ["3", '"%sXYZ"' % text[:3]], '"%s"' % text[:3]
        return ['"%s"' % text], '"%s"' % text
    value = 3 + index if argument["type"] == "U8" else 1000 + index
    if conversion in ("d", "ld") and argument["type"] != "U8":
        value = -value
    suffix = {"d": "", "u": "U", "x": "U", "ld": "L", "lu": "UL", "lx": "UL"}[
        conversion
    ]
    return ["%d%s" % (value, suffix)], str(value)


def cases(all_events):
    out = [
        "// ======================================================================",
        "// \\title  EngineEventCases.cpp",
        "// \\brief  " + HEADER,
        "//         Each engine event, raised as the engine raises it, arrives as its typed event with its",
        "//         arguments, and not as a text event.",
        "// ======================================================================",
        "// clang-format off",
        "#include <Svc/Ccsds/CfCfdpManager/test/ut/Pair.hpp>",
        "",
        "namespace Svc {",
        "namespace Ccsds {",
        "namespace Cfdp {",
        "",
    ]
    for e in all_events:
        c_args, expected = [], []
        for i, a in enumerate(e["arguments"]):
            given, value = sample(a, i)
            c_args += given
            expected.append((a, value))
        event_type = {
            "CFE_EVS_EventType_DEBUG": 1,
            "CFE_EVS_EventType_INFORMATION": 2,
            "CFE_EVS_EventType_ERROR": 3,
            "CFE_EVS_EventType_CRITICAL": 4,
        }[e["type"]]
        call = ", ".join(
            ["%dU" % e["number"], "%dU" % event_type, '"%s"' % e["spec"]] + c_args
        )
        out += [
            "TEST(EngineEventCases, %s) {" % e["name"],
            "    Unit unit{NodeConfig()};",
            "    unit.clear();",
            "    unit.raiseEngineEvent(%s);" % call,
            "    ASSERT_EQ(unit.count_%s(), 1U);" % e["name"],
        ]
        for a, value in expected:
            if a["conversion"] == "s":
                out.append(
                    "    EXPECT_STREQ(unit.ev_%s().at(0).%s.toChar(), %s);"
                    % (e["name"], a["name"], value)
                )
            else:
                cpp_type = a["type"].replace("Cfdp.", "")
                out.append(
                    "    EXPECT_EQ(unit.ev_%s().at(0).%s, static_cast<%s>(%s));"
                    % (e["name"], a["name"], cpp_type, value)
                )
        out += ["    EXPECT_EQ(unit.textEngineEvents(), 0U);", "}", ""]
    out += ["}  // namespace Cfdp", "}  // namespace Ccsds", "}  // namespace Svc", ""]
    return "\n".join(out)


def accessors(all_events):
    out = [
        "// " + HEADER,
        "// Included in the body of class Unit (Unit.hpp): the history of each typed engine event.",
    ]
    for e in all_events:
        if e["arguments"]:
            out.append("CFCFDP_UT_EVENT(%s)" % e["name"])
            out.append(
                "U32 count_%s() const { return static_cast<U32>(this->eventHistory_%s->size()); }"
                % (e["name"], e["name"])
            )
        else:
            # the tester keeps a count, and no history, of an event without arguments
            out.append(
                "U32 count_%s() const { return static_cast<U32>(this->eventsSize_%s); }"
                % (e["name"], e["name"])
            )
    errors = [
        "this->count_%s()" % e["name"]
        for e in all_events
        if SEVERITY[e["type"]][1] == "WARNING_LO"
    ]
    out.append("//! Number of typed engine events of the engine's type ERROR")
    out.append("U32 typedEngineErrors() const { return %s; }" % " + ".join(errors))
    return "\n".join(out) + "\n"


SDD = ROOT / "docs" / "sdd.md"
SDD_BEGIN = (
    "<!-- BEGIN engine events: generated by tools/gen_engine_events.py, do not edit -->"
)
SDD_END = "<!-- END engine events -->"


def sdd_table(all_events):
    out = [
        SDD_BEGIN,
        "",
        "| Event | Severity | CF identifier | Raised when | Arguments |",
        "|---|---|---|---|---|",
    ]
    for e in all_events:
        arguments = ", ".join("`%s`" % a["name"] for a in e["arguments"]) or "none"
        severity = SEVERITY[e["type"]][1]
        cause = (e["cause"] or e["brief"]).replace("|", "/").rstrip(".")
        out.append(
            "| `%s` | %s | %d `%s` | %s | %s |"
            % (e["name"], severity, e["number"], e["identifier"], cause, arguments)
        )
    out += ["", SDD_END]
    return "\n".join(out)


def sdd(all_events):
    text = SDD.read_text(encoding="utf-8")
    if text.count(SDD_BEGIN) != 1 or text.count(SDD_END) != 1:
        fail("docs/sdd.md has not the two marker lines of the engine event table")
    start, end = text.index(SDD_BEGIN), text.index(SDD_END) + len(SDD_END)
    return text[:start] + sdd_table(all_events) + text[end:]


def main():
    check = sys.argv[1:] == ["--check"]
    if sys.argv[1:] and not check:
        fail("usage: gen_engine_events.py [--check]")
    all_events = events()
    outputs = {
        ROOT / "EngineEvents.fppi": fppi(all_events),
        ROOT / "EngineEventDispatch.cpp": dispatch(all_events),
        ROOT / "test" / "ut" / "EngineEventCases.cpp": cases(all_events),
        ROOT / "test" / "ut" / "EngineEventAccessors.inc": accessors(all_events),
        SDD: sdd(all_events),
    }
    stale = []
    for path, content in outputs.items():
        if check:
            # octet for octet: the generated C++ files tell clang-format to leave them as they are
            if not path.exists() or path.read_text(encoding="utf-8") != content:
                stale.append(path.name)
        else:
            path.write_text(content, encoding="utf-8")
    if stale:
        fail(
            "not what the engine sources give: %s; run the tool and review the difference"
            % ", ".join(stale)
        )
    print(
        "gen_engine_events.py: %d events %s"
        % (len(all_events), "match" if check else "written")
    )


if __name__ == "__main__":
    main()
