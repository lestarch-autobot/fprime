"""Planted faults of the SeqScheduler system-test plan (QUAL-SEQSCHED).

Each fault rewrites or inserts commands of the drawn test only. `fails` lists, verbatim, the
named checks of that test the fault breaks; `fth planted-faults-menu plan.json` generates the
menu from these declarations.
"""
import json
import re

from fth.registry import helper, planted_fault

S = "Ref.seqSched"
B = "Ref.seqSchedB"
T = "Ref.timeBaseSetter"
F = "FileHandling.fileManager"
# Path of table file T-BASE on the bench file system; bound to the bench configuration in the harness phase.
T_BASE_PATH = "seq_sched.tbl"
LATE_S = 30

L2_2_NOT_RUN = [
    "event seqSched.SeqRun(row=0, fileName=short.bin) count == 1",
    "event schedSeq.CS_SequenceLoaded(fileName=short.bin) count == 1",
    "event schedSeq.CS_SequenceComplete(fileName=short.bin) count == 1",
    "event seqSched.SeqCompleted(row=0, response=OK) count == 1",
    "event seqSched.SeqRun(row=0) precedes event seqSched.SeqCompleted(row=0)",
    "last(seqSched.RowsExecuted) == 1",
    "t(event seqSched.SeqRun(row=0)) - t(seqSched.SET_ROW sent) <= 12 s",
    "row 0 run no earlier than the time set in the row",
    "row 0 run no later than 3 s after the time set in the row",
    "the data product file dumped after short.bin completed decodes to row 0 EXECUTED and every other row PENDING",
    "lateMs of SeqRun(row=0) is below 2000",
]
# SET_ROW arguments: row, time, mode, fileName, busyPolicy
ROW, TIME, MODE, FILE, POLICY = range(5)


@planted_fault(
    "row_time_late",
    applies_to=["L2-2", "L2-11"],
    cls="stimulus",
    mechanism="the first SET_ROW of the test is sent with the row time 30 s later than planned; the row is not run inside its window",
    fails={
        "L2-2": L2_2_NOT_RUN,
        "L2-11": [
            "event seqSched.SeqRun(row=3, fileName=short2.bin) count == 1",
            "event schedSeq.CS_SequenceComplete(fileName=short2.bin) count == 1",
            "event seqSched.SeqCompleted(row=3, response=OK) count == 1",
            "event seqSched.SeqRun count == 1",
            "last(seqSched.RowsExecuted) == 1",
            "last(seqSched.RowsPending) == 15",
            "row 3 run no later than 3 s after the time set in the row",
            "row 3 run no earlier than the time set in the row",
            "the data product file dumped after the two SET_ROW_ENABLED commands decodes to row 3 EXECUTED and "
            "every other row PENDING",
        ],
    },
)
def row_time_late(test_id, command_name, args):
    if command_name == S + ".SET_ROW" and not _seen(test_id, "row_time_late"):
        time = json.loads(args[TIME])
        time["seconds"] = int(time["seconds"]) + LATE_S
        return [args[ROW], json.dumps(time)] + list(args[MODE:])
    return None


_SEEN = set()


def _seen(test_id, name):
    """True from the second call for one test and fault: the fault acts on the first matching command only.

    The state lives as long as the process: `fth run` starts one pytest process per run and runs a test once in
    it, so a fault planted on the same test in another run starts from an empty set."""
    key = (test_id, name)
    if key in _SEEN:
        return True
    _SEEN.add(key)
    return False


@planted_fault(
    "disable_row",
    applies_to=["L2-2", "L7-1"],
    cls="uut-state",
    kind="insert",
    mechanism="SET_ROW_ENABLED(row, DISABLED) is sent after the SET_ROW of row 0 (L2-2) or row 6 (L7-1); the row reaches its time disabled and is skipped",
    fails={
        "L2-2": L2_2_NOT_RUN,
        "L7-1": [
            "event seqSched.SeqRun(row=6, fileName=short.bin) count == 1",
            "event seqSched.RowSkippedDisabled count == 1",
            "the data product file dumped before the save decodes to row 6 EXECUTED, row 7 PENDING, row 8 SKIPPED and "
            "every other row PENDING",
        ],
    },
)
def disable_row(test_id, command_name, args):
    if command_name == S + ".SET_ROW" and int(args[ROW]) in (0, 6):
        return [(command_name, args), (S + ".SET_ROW_ENABLED", [args[ROW], "DISABLED"])]
    return None


@planted_fault(
    "wrong_seq",
    applies_to=["L2-11"],
    cls="stimulus",
    mechanism="every SET_ROW naming short2.bin is sent with long.bin; the row holds and runs the wrong file. The dump of W1 falls while long.bin runs and shows row 3 EXECUTING. long.bin is still running when window W2 of L2-11 opens, so W2 is not judged under this fault (its sequencers-idle requirement does not hold)",
    fails={
        "L2-11": [
            "event seqSched.RowSet(row=3, mode=ABSOLUTE, fileName=short2.bin, busyPolicy=WAIT_FOR_RUNNING) count == 1",
            "event seqSched.SeqRun(row=3, fileName=short2.bin) count == 1",
            "event schedSeq.CS_SequenceComplete(fileName=short2.bin) count == 1",
            "event seqSched.SeqCompleted(row=3, response=OK) count == 1",
            "last(seqSched.RowsExecuted) == 1",
            "the data product file dumped after the two SET_ROW_ENABLED commands decodes to row 3 EXECUTED and "
            "every other row PENDING",
        ],
    },
)
def wrong_seq(test_id, command_name, args):
    if command_name == S + ".SET_ROW" and args[FILE] == "short2.bin":
        return list(args[:FILE]) + ["long.bin", args[POLICY]]
    return None


@planted_fault(
    "stray_edit",
    applies_to=["L2-1"],
    cls="uut-state",
    kind="insert",
    mechanism="SET_ROW_ENABLED(2, ENABLED) is sent before DUMP_TABLE; row 2 (TB_WORKSTATION_TIME, year 2100) becomes the upcoming row and the dumped table differs from the authored one in one flag",
    fails={
        "L2-1": [
            "last(seqSched.NextRow) == 16",
            "data product file decodes to table T-FIELDS, every field of every row as authored",
        ]
    },
)
def stray_edit(test_id, command_name, args):
    if command_name == S + ".DUMP_TABLE":
        return [(S + ".SET_ROW_ENABLED", [2, "ENABLED"]), (command_name, args)]
    return None


@planted_fault(
    "early_override",
    applies_to=["L2-3"],
    cls="uut-state",
    kind="insert",
    mechanism="SET_TIME_BASE(TB_SC_TIME) is sent in window W1, right after row 0's SET_ROW and so before row 0's time; row 0 is run in W1, where the plan asserts the scheduler does nothing",
    fails={
        "L2-3": [
            "event seqSched.SeqRun count == 0",
            "last(seqSched.RowsPending) == 16",
            "last(seqSched.NextRow) == 16",
            "event seqSched.RowLate(row=0) count == 1",
            "last(seqSched.RowsSkipped) == 1",
            "the data product file dumped in W1, after the time of row 0 and before the override, decodes to "
            "rows 0 and 1 enabled in TB_SC_TIME and PENDING, every other row as T-BASE and PENDING",
            "the data product file dumped in W2, after short.bin completed, decodes to row 0 SKIPPED, row 1 EXECUTED "
            "and every other row PENDING",
        ]
    },
)
def early_override(test_id, command_name, args):
    if command_name == S + ".SET_ROW" and int(args[ROW]) == 0:
        return [(command_name, args), (T + ".SET_TIME_BASE", ["TB_SC_TIME"])]
    return None


@planted_fault(
    "cross_instance",
    applies_to=["L2-10"],
    cls="stimulus",
    kind="insert",
    mechanism="seqSchedB's SET_ROW(0, ...) is sent to seqSched as SET_ROW(1, ...); seqSched runs two rows and seqSchedB none",
    fails={
        "L2-10": [
            "event seqSchedB.SeqRun(row=0, fileName=short2.bin) count == 1",
            "event schedSeq.CS_SequenceLoaded(fileName=short2.bin) count == 0",
            "event schedSeqB.CS_SequenceComplete(fileName=short2.bin) count == 1",
            "event seqSchedB.SeqCompleted(row=0, response=OK) count == 1",
            "event seqSched.SeqRun count == 1",
            "event seqSchedB.SeqRun count == 1",
            "last(seqSched.RowsExecuted) == 1",
            "last(seqSched.RowsPending) == 15",
            "last(seqSchedB.RowsExecuted) == 1",
            "last(seqSchedB.RowsPending) == 14",
            "the data product file of seqSched decodes to all 16 rows enabled, row 0 EXECUTED, every other row "
            "PENDING, every other field as T-BASE",
            "the data product file of seqSchedB decodes to row 0 short2.bin enabled and EXECUTED, row 1 enabled in "
            "TB_SC_TIME and PENDING, row 2 not enabled and SKIPPED, every other row and field as T-BASE-B and "
            "PENDING",
        ]
    },
)
def cross_instance(test_id, command_name, args):
    if command_name == B + ".SET_ROW" and int(args[ROW]) == 0:
        return [(S + ".SET_ROW", [1] + list(args[TIME:]))]
    return None


@planted_fault(
    "missing_file_present",
    applies_to=["L5-1"],
    cls="stimulus",
    mechanism="TABLE_FILE_PRM_SET(missing.tbl) is sent with the path of T-BASE; the load the plan expects to fail succeeds and replaces the table, so row 0 is not run",
    fails={
        "L5-1": [
            "event cmdDisp.OpCodeError count == 3",
            "event seqSched.TableLoadFailed(reason=OPEN) count == 1",
            "event seqSched.TableLoadFailed count == 3",
            "event seqSched.TableLoaded count == 1",
            "event seqSched.SeqRun(row=0, fileName=short.bin) count == 1",
            "event schedSeq.CS_SequenceComplete(fileName=short.bin) count == 1",
            "last(seqSched.RowsPending) == 15",
            "last(seqSched.RowsExecuted) == 1",
        ]
    },
)
def missing_file_present(test_id, command_name, args):
    if command_name == S + ".TABLE_FILE_PRM_SET" and args[0] == "missing.tbl":
        return [T_BASE_PATH]
    return None


@planted_fault(
    "bad_row_file_valid",
    applies_to=["L5-8"],
    cls="stimulus",
    mechanism="TABLE_FILE_PRM_SET(t_badmode.tbl) is sent with the path of T-BASE; the load the plan expects to fail with ROW_CONTENT succeeds and replaces the table, so row 0 is not run",
    fails={
        "L5-8": [
            "event cmdDisp.OpCodeError count == 6",
            "event seqSched.TableLoadFailed(fileName=t_badmode.tbl, reason=ROW_CONTENT) count == 1",
            "event seqSched.TableLoadFailed count == 5",
            "event seqSched.TableLoaded count == 1",
            "event seqSched.SeqRun(row=0, fileName=short.bin) count == 1",
            "event seqSched.SeqRun count == 1",
            "event schedSeq.CS_SequenceComplete(fileName=short.bin) count == 1",
            "last(seqSched.RowsPending) == 15",
            "last(seqSched.RowsExecuted) == 1",
        ]
    },
)
def bad_row_file_valid(test_id, command_name, args):
    if command_name == S + ".TABLE_FILE_PRM_SET" and args[0] == "t_badmode.tbl":
        return [T_BASE_PATH]
    return None


@planted_fault(
    "no_clear",
    applies_to=["L2-18"],
    cls="stimulus",
    kind="insert",
    mechanism="REPORT_ACTIVE_ROW is sent in place of CLEAR_TABLE; the table keeps its rows, row 1 runs, and the save and the load hold 16 rows",
    fails={
        "L2-18": [
            "event seqSched.TableCleared(rows=16) count == 1",
            "event seqSched.TableCleared count == 1",
            "event seqSched.TableCleared precedes event seqSched.SeqCompleted(row=0)",
            "every sample of seqSched.RowsExecuted, seqSched.RowsPending and seqSched.RowsSkipped between "
            "event seqSched.SeqCompleted(row=0) and event seqSched.TableSaved == 0, and at least 5 samples lie "
            "between them",
            "first data product file decodes to 16 empty rows: empty file name, not enabled, PENDING, zero "
            "time, ABSOLUTE, WAIT_FOR_RUNNING",
            "event seqSched.SeqRun(row=1) count == 0",
            "event seqSched.SeqRun count == 1",
            "event seqSched.TableSaved(rows=0) count == 1",
            "table file on the bench file system after SAVE_TABLE: valid checksum, zero rows",
            "event seqSched.TableLoaded(rows=0) count == 1",
            "event seqSched.RowSet(row=3) precedes event seqSched.TableLoaded(rows=0)",
            "the data product file dumped after long.bin completed and before the save decodes to 16 empty "
            "rows, all PENDING",
            "last data product file decodes to 16 empty rows, all PENDING",
            "last(seqSched.RowsPending) == 0",
            "last(seqSched.RowsSkipped) == 0",
        ],
    },
)
def no_clear(test_id, command_name, args):
    if command_name == S + ".CLEAR_TABLE":
        return [(S + ".REPORT_ACTIVE_ROW", [])]
    return None


@planted_fault(
    "validate_as_load",
    applies_to=["L2-19"],
    cls="stimulus",
    kind="insert",
    mechanism="LOAD_TABLE is sent in place of the first VALIDATE_TABLE; the table file replaces the table and its unsaved row 2, which is not run",
    fails={
        "L2-19": [
            "event seqSched.TableValidated(fileName=seq_sched.tbl, rows=16) count == 2",
            "event seqSched.TableValidated count == 3",
            "event seqSched.TableLoaded count == 1",
            "data product file decodes to T-BASE with row 2 as set by its SET_ROW command: short2.bin, "
            "SKIP_WHEN_RUNNING, enabled; all rows PENDING",
            "event seqSched.SeqRun(row=2, fileName=short2.bin) count == 1",
            "event seqSched.SeqRun count == 1",
            "event seqSched.SeqCompleted(row=2) precedes the last event seqSched.TableValidated",
            "event schedSeq.CS_SequenceComplete(fileName=short2.bin) count == 1",
            "last(seqSched.RowsExecuted) == 1",
            "last(seqSched.RowsPending) == 15",
        ],
    },
)
def validate_as_load(test_id, command_name, args):
    if command_name == S + ".VALIDATE_TABLE" and not _seen(test_id, "validate_as_load"):
        return [(S + ".LOAD_TABLE", [])]
    return None


@planted_fault(
    "seq_file_present",
    applies_to=["L5-5"],
    cls="stimulus",
    kind="insert",
    mechanism="AppendFile(short.bin, nosuch0.bin) of the file manager creates nosuch0.bin before the first VALIDATE_TABLE; the validation of t_noseq.tbl opens row 0's file, names rows 1 to 4 and counts one row",
    fails={
        "L5-5": [
            "event seqSched.TableValidationSeqFileNotOpened(row=0, fileName=nosuch0.bin, status=DOESNT_EXIST) count == 1",
            "event seqSched.TableValidationSeqFileNotOpened(row=4) count == 0",
            "event seqSched.TableValidationSeqFilesNotReported(count=2) count == 1",
        ],
    },
)
def seq_file_present(test_id, command_name, args):
    if command_name == S + ".VALIDATE_TABLE" and not _seen(test_id, "seq_file_present"):
        return [(F + ".AppendFile", ["short.bin", "nosuch0.bin"]), (command_name, args)]
    return None


# ----------------------------------------------------------------------
# Completeness helpers of the STD and STD-ERR groups
# ----------------------------------------------------------------------

NO_OP_OPCODE = (
    0x1000000  # CdhCore.cmdDisp.CMD_NO_OP: the only command the sequence files hold
)


@planted_fault(
    "no_disable",
    applies_to=["L2-17"],
    cls="stimulus",
    mechanism="SET_ENABLED(DISABLED) is sent as SET_ENABLED(ENABLED); the waiting row is not skipped and runs when long.bin completes",
    fails={
        "L2-17": [
            "event seqSched.EnabledSet(enabled=DISABLED) count == 1",
            "event seqSched.EnabledSet(enabled=ENABLED) count == 1",
            "event seqSched.RowSkippedDisabled(row=1) count == 1",
            "event seqSched.RowSkippedDisabled(row=1, cause=WAITING_AT_DISABLE) count == 1",
            "event seqSched.RowSkippedDisabled(row=1) precedes event seqSched.EnabledSet(enabled=DISABLED)",
            "event seqSched.RowSkippedDisabled count == 1",
            "event seqSched.SeqRun(row=1) count == 0",
            "event seqSched.SeqRun count == 1",
            "last(seqSched.RowsSkipped) == 1",
            "last(seqSched.RowsExecuted) == 1",
        ],
    },
)
def no_disable(test_id, command_name, args):
    if command_name == S + ".SET_ENABLED" and args[0] == "DISABLED":
        return ["ENABLED"]
    return None


SQ = "Ref.seqQuery"
SQB = "Ref.seqQueryB"


@planted_fault(
    "disabled_row_enabled",
    applies_to=["L2-21"],
    cls="uut-state",
    mechanism="SET_ROW_ENABLED(9, DISABLED) is sent as SET_ROW_ENABLED(9, ENABLED): the row the plan disables stays enabled, is upcoming and is the soonest",
    fails={
        "L2-21": [
            "event seqSched.RowEnabledSet(row=9, enabled=DISABLED) count == 1",
            "event seqQuery.UpcomingRow(position=0, seconds=4102444900, fileName=short2.bin) count == 2",
            "event seqQuery.UpcomingRow(position=1, seconds=4102444900, fileName=long.bin) count == 2",
            "event seqQuery.UpcomingRow(position=2, seconds=4102445000, fileName=short.bin) count == 1",
            "event seqQuery.UpcomingRow(timeBase=TB_WORKSTATION_TIME) count == 5",
            "event seqQuery.UpcomingRow count == 5",
            "event seqQuery.QueryDone(found=3, requested=8) count == 1",
            "last(seqSched.NextRow) == 2",
        ]
    },
)
def disabled_row_enabled(test_id, command_name, args):
    if command_name == S + ".SET_ROW_ENABLED" and int(args[0]) == 9:
        return [args[0], "ENABLED"]
    return None


@planted_fault(
    "query_other_instance",
    applies_to=["L2-22"],
    cls="stimulus",
    kind="insert",
    mechanism="the last QUERY_UPCOMING of the test is sent to seqQuery in place of seqQueryB: the rows upcoming after the run are read from the other scheduler, which has none",
    fails={
        "L2-22": [
            "event seqQueryB.UpcomingRow(position=0, seconds=4102444800, fileName=short2.bin) count == 1",
            "event seqQueryB.QueryDone(found=1, requested=4) count == 1",
            "event seqSchedB.SeqRun(row=3) precedes event seqQueryB.QueryDone(found=1)",
            "event seqQueryB.UpcomingRow(timeBase=TB_WORKSTATION_TIME) count == 3",
            "event seqQueryB.UpcomingRow count == 3",
            "event seqQueryB.QueryDone count == 3",
            "event seqQuery.QueryDone(found=0, requested=4) count == 1",
            "event seqQuery.QueryDone count == 1",
        ]
    },
)
def query_other_instance(test_id, command_name, args):
    if command_name == SQB + ".QUERY_UPCOMING":
        _QUERIES[test_id] = _QUERIES.get(test_id, 0) + 1
        if _QUERIES[test_id] == 3:
            return [(SQ + ".QUERY_UPCOMING", list(args))]
    return None


# Per test: QUERY_UPCOMING commands seen so far by query_other_instance (process lifetime, as _SEEN)
_QUERIES = {}


@planted_fault(
    "no_max_wait",
    applies_to=["L2-24"],
    cls="stimulus",
    mechanism="MAX_WAIT_SEC_PRM_SET is sent with 0 (no limit) in place of the limit of the test; row 1 is not skipped at the limit and runs when long.bin completes",
    fails={
        test: [
            f"event {inst}.RowWaitExceeded(row=1) count == 1",
            f"event {inst}.RowWaitExceeded count == 1",
            f"event {inst}.RowWaitExceeded(row=1) is time-tagged {low} and at most {high} s after the time set in row 1",
            f"event {inst}.RowWaiting(row=1) precedes event {inst}.RowWaitExceeded(row=1)",
            f"event {inst}.RowWaitExceeded(row=1) precedes event {inst}.SeqCompleted(row=0)",
            f"event {inst}.SeqRun(row=1) count == 0",
            f"event {inst}.SeqRun count == 2",
            f"last({inst}.RowsSkipped) == 1",
            f"the data product file{of} dumped after short2.bin completed decodes to rows 0 and 2 EXECUTED, "
            "row 1 SKIPPED and every other row PENDING",
            f"the command Ref.{inst}.MAX_WAIT_SEC_PRM_SET({limit}) completed with OK before SeqRun(row=0)",
        ]
        for test, inst, low, high, of, limit in (
            ("L2-24", "seqSched", "at least 9.5 s", "11.5", "", 10),
        )
    },
)
def no_max_wait(test_id, command_name, args):
    if command_name == S + ".MAX_WAIT_SEC_PRM_SET" and str(args[0]) != "0":
        return ["0"]
    return None


@planted_fault(
    "short_max_wait",
    applies_to=["L2-25"],
    cls="stimulus",
    mechanism="MAX_WAIT_SEC_PRM_SET of seqSchedB is sent with 10, the limit of L2-24, in place of 12; row 1 is skipped 10 to 11 s after its time, before the window of the test",
    fails={
        "L2-25": [
            "event seqSchedB.RowWaitExceeded(row=1) is time-tagged more than 11.5 s and at most 14 s after the time set in row 1",
            "the command Ref.seqSchedB.MAX_WAIT_SEC_PRM_SET(12) completed with OK before SeqRun(row=0)",
        ],
    },
)
def short_max_wait(test_id, command_name, args):
    if command_name == B + ".MAX_WAIT_SEC_PRM_SET" and str(args[0]) == "12":
        return ["10"]
    return None


@planted_fault(
    "failing_seq_present",
    applies_to=["L2-14"],
    cls="stimulus",
    mechanism="the SET_ROW naming missing.bin is sent with short.bin; the sequence of row 4 is found and completes with OK, so the row is EXECUTED and not FAILED",
    fails={
        "L2-14": [
            "event seqSchedB.SeqRun(row=4, fileName=missing.bin) count == 1",
            "event seqSchedB.SeqCompleted(row=4, response=EXECUTION_ERROR) count == 1",
            "event seqSchedB.SeqFailed(row=4, response=EXECUTION_ERROR) count == 1",
            "event seqSchedB.SeqFailed count == 1",
            "last(seqSchedB.RowsFailed) == 1",
            "last(seqSchedB.RowsExecuted) == 3",
            "event schedSeqB.CS_FileNotFound(fileName=missing.bin) count == 1",
        ],
    },
)
def failing_seq_present(test_id, command_name, args):
    if command_name == B + ".SET_ROW" and args[FILE] == "missing.bin":
        return list(args[:FILE]) + ["short.bin", args[POLICY]]
    return None


@helper("commands_dispatched")
def commands_dispatched(ctx):
    """Per opcode, the dispatcher logged one OpCodeDispatched for each command sent in the window.

    A sequence run in the window dispatches its own commands, so CMD_NO_OP may be dispatched more
    often than it was sent; no other opcode may."""
    sent, seen = {}, {}
    for row in ctx.window.cmds:
        sent[row.opcode] = sent.get(row.opcode, 0) + 1
    # A command's OpCodeDispatched precedes the event of the command itself, so the rows are those from
    # the one before the START marker event to the END marker event
    rows = ctx.record.events
    first, last = rows.index(ctx.window.start_marker), rows.index(ctx.window.end_marker)
    for row in rows[max(first - 1, 0) : last]:
        if (
            row.short != "cmdDisp.OpCodeDispatched"
            or row.epoch != ctx.window.start_marker.epoch
        ):
            continue
        found = re.search(r"0x([0-9a-fA-F]+)", row.text)
        opcode = int(found.group(1), 16) if found else -1
        seen[opcode] = seen.get(opcode, 0) + 1
    wrong = [
        f"0x{op:x}: sent {sent.get(op, 0)}, dispatched {seen.get(op, 0)}"
        for op in sorted(set(sent) | set(seen))
        if (seen.get(op, 0) < sent.get(op, 0))
        or (op != NO_OP_OPCODE and seen.get(op, 0) != sent.get(op, 0))
    ]
    return (
        bool(sent) and not wrong,
        f"{sum(sent.values())} sent, {sum(seen.values())} dispatched; {wrong}",
    )


def _steady(ctx, names):
    """No sample of the channels in the window differs from the last sample before the window."""
    wrong = []
    start = ctx.window.start_marker
    for name in names:
        before = [
            c
            for c in ctx.record.channels
            if c.short == name and c.epoch == start.epoch and c.t < start.t
        ]
        last = before[-1].raw if before else None
        for row in ctx.window.channel(name):
            zero = not any(ch.isdigit() and ch != "0" for ch in str(row.raw))
            if (last is None and not zero) or (last is not None and row.raw != last):
                wrong.append(f"{name}={row.raw} (before: {last})")
    return (not wrong, f"{wrong[:3] if wrong else 'steady'}")


@helper("events_dropped_steady")
def events_dropped_steady(ctx):
    return _steady(ctx, ["events.EventsDropped"])


STALL_S = 4.0


@helper("telemetry_not_stalled")
def telemetry_not_stalled(ctx):
    """A bench condition: Ref and the bench share one machine, and a machine that stops for some seconds (it has
    stopped for 34 s) makes rows late by its doing. seqSched.RowsPending is written every second (2.0 s apart at
    most on the records kept); the window's markers are the ends of the series. A shorter stop is not seen here:
    `rows_set_ahead` covers a row that such a stop made late.
    seqsched_common.not_stalled is the same rule for the windows without STD: this file cannot import it."""
    times = (
        [ctx.window.start_marker.fsw]
        + [c.fsw for c in ctx.window.channel("seqSched.RowsPending")]
        + [ctx.window.end_marker.fsw]
    )
    worst = max(b - a for a, b in zip(times, times[1:]))
    return (worst <= STALL_S, f"{len(times) - 2} samples, largest gap {worst:.3f} s")


RECEIVE_LAG_S = 10.0


@helper("events_received_in_time")
def events_received_in_time(ctx):
    """A bench condition: the bench waits on the event log, so events logged long after they were emitted make
    its waits time out and its commands late by the recorder's doing. An event without a receive time fails.
    seqsched_common.received_in_time is the same rule for the windows without STD: this file cannot import it."""
    rows = [ctx.window.start_marker, ctx.window.end_marker] + list(ctx.window.ev)
    unstamped = [e.line for e in rows if e.recv is None]
    late = [
        e.line for e in rows if e.recv is not None and e.recv - e.fsw > RECEIVE_LAG_S
    ]
    worst = max((e.recv - e.fsw for e in rows if e.recv is not None), default=0.0)
    return (
        not unstamped and not late,
        f"{len(rows)} events, {len(unstamped)} without a receive time, {len(late)} over {RECEIVE_LAG_S:g} s, "
        f"largest {worst:.3f} s",
    )


@helper("com_dropped_steady")
def com_dropped_steady(ctx):
    return _steady(ctx, ["comQueue.comIngressDropped", "comQueue.comManagedDropped"])
