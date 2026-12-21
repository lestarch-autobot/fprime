# Svc::SeqScheduler (Active Component)

## 1. Introduction

`Svc::SeqScheduler` runs command sequences at scheduled times from a table of rows whose length is set when the component is configured.
Each row names a sequence file and a time that is absolute, relative to software start, or
relative to the first schedule tick on which a time base is reported. The table is loaded from a
file and can be edited by command; each due row's sequence is run on the attached sequencer.
Another component can query the upcoming rows and their times. Several instances may run in one
deployment.

## 2. Requirements

| ID | Requirement | Verification |
|---|---|---|
| REQ-SeqScheduler-001 | The component shall load the table file before evaluating any row or handling any command. The file is named by parameter `TABLE_FILE` when that is set and not empty, and otherwise by the default name given to `configure`. | Unit Test |
| REQ-SeqScheduler-002 | Each table row shall store the fields listed in Section 4.1. | Unit Test |
| REQ-SeqScheduler-003 | A load failure shall emit `WARNING_HI`. After a failed start-up load the table shall be empty; after a failed load command the table shall be unchanged. A row set by command on an empty table shall be `PENDING` and shall run when due. | Unit Test |
| REQ-SeqScheduler-004 | The table shall hold the number of rows given to `configure`, in memory obtained once from the memory allocator given to `configure`; the number of rows shall not change afterwards. | Unit Test |
| REQ-SeqScheduler-005 | On a load command the component shall replace the table in memory with the content of the table file. | Unit Test |
| REQ-SeqScheduler-006 | An `ABSOLUTE` row shall become due when system time in its time base reaches row time. | Unit Test |
| REQ-SeqScheduler-007 | An `ABSOLUTE` row shall stay `PENDING` while system time is in a different time base. | Unit Test |
| REQ-SeqScheduler-008 | A `START_RELATIVE` row shall become due its time after the first schedule tick. | Unit Test |
| REQ-SeqScheduler-009 | A `TIME_BASE_RELATIVE` row shall become due its time after the first tick reporting its base. | Unit Test |
| REQ-SeqScheduler-010 | The delay of a `START_RELATIVE` or `TIME_BASE_RELATIVE` row shall be counted in schedule ticks: the row's time divided by the tick period given to `configure`, rounded up to a whole tick. A change of system time shall not change the delay. | Unit Test |
| REQ-SeqScheduler-011 | A `TIME_BASE_RELATIVE` row's start tick shall not move when its base is reported again after an absence. | Unit Test |
| REQ-SeqScheduler-012 | When an enabled row becomes due and no sequence run by this component is running, the component shall run the row's sequence file by a call on its sequence run port, unless REQ-SeqScheduler-060 skips the row. | Unit Test |
| REQ-SeqScheduler-013 | A row that becomes due while a sequence run by this component is running shall follow its busy policy: `WAIT_FOR_RUNNING`, `CANCEL_RUNNING` or `SKIP_WHEN_RUNNING`. | Unit Test |
| REQ-SeqScheduler-014 | A `WAIT_FOR_RUNNING` row shall run once the running sequence is reported complete, successfully or not, unless REQ-SeqScheduler-060 or REQ-SeqScheduler-075 skips it first. | Unit Test |
| REQ-SeqScheduler-015 | A `CANCEL_RUNNING` row shall cancel the running sequence and run once the cancelled sequence is reported complete, unless REQ-SeqScheduler-060 skips it first. | Unit Test |
| REQ-SeqScheduler-016 | A `SKIP_WHEN_RUNNING` row shall become `SKIPPED` with `WARNING_LO`, its sequence not run. | Unit Test |
| REQ-SeqScheduler-017 | Due rows, rows waiting for the running sequence included, shall be handled in the order in which they came due, then row index. | Unit Test |
| REQ-SeqScheduler-018 | A completion report received while no sequence run by this component is running shall raise `WARNING_LO` and change nothing. | Unit Test |
| REQ-SeqScheduler-019 | The table data product shall report each row as `PENDING`, `EXECUTING`, `EXECUTED`, `FAILED` or `SKIPPED`. | Unit Test |
| REQ-SeqScheduler-020 | A row shall become `EXECUTING` when its sequence is run and `EXECUTED` when that sequence is reported complete with response `OK`, except as REQ-SeqScheduler-030 states. | Unit Test |
| REQ-SeqScheduler-021 | An enabled `PENDING` row first found over `LATE_TOLERANCE_SEC` past due, and not waiting under its busy policy, shall become `SKIPPED` with `WARNING_LO`, its sequence not run, except as REQ-SeqScheduler-056 states. | Unit Test |
| REQ-SeqScheduler-022 | A disabled `PENDING` row reaching its due time shall become `SKIPPED` with `ACTIVITY_LO`, except as REQ-SeqScheduler-056 states. | Unit Test |
| REQ-SeqScheduler-023 | Every loaded row shall start `PENDING`. Row state shall not be held in the table file. | Unit Test |
| REQ-SeqScheduler-025 | The component shall enable or disable a row by index on command. | Unit Test |
| REQ-SeqScheduler-026 | The component shall enable or disable every row matching a sequence file name on command. | Unit Test |
| REQ-SeqScheduler-027 | The component shall set a row's time, time mode, sequence file name and busy policy together, by index, on one command; the same command shall enable the row. | Unit Test |
| REQ-SeqScheduler-028 | Setting a row shall return it to `PENDING`. | Unit Test |
| REQ-SeqScheduler-029 | Enabling or disabling a row shall not change its state. | Unit Test |
| REQ-SeqScheduler-030 | No table edit, clear or load shall affect a sequence already running; after an edit, clear or load that replaced its row, its completion report shall change no row's state. | Unit Test |
| REQ-SeqScheduler-031 | Table edits shall not change the table file until a save command is received. | Unit Test |
| REQ-SeqScheduler-032 | A save command shall write the current table, without row states, to the table file; a table whose rows are all empty shall be written as a file of zero rows. | Unit Test |
| REQ-SeqScheduler-033 | The component shall fail the save command and emit `WARNING_HI` on a file error. | Unit Test |
| REQ-SeqScheduler-034 | A command with an argument error listed in Section 5.1 shall fail with `WARNING_HI`, the table unchanged. | Unit Test |
| REQ-SeqScheduler-035 | The component shall produce a data product of the current table on command. | Unit Test |
| REQ-SeqScheduler-036 | The data product command shall fail with `WARNING_HI` when no product buffer is granted. | Unit Test |
| REQ-SeqScheduler-037 | In response to a query port call with argument i, the component shall return the time due and sequence file name of the i-th upcoming row, 0 being the soonest. | Unit Test |
| REQ-SeqScheduler-038 | A query shall return an invalid reply when fewer than i+1 rows are upcoming. | Unit Test |
| REQ-SeqScheduler-039 | An upcoming row shall be an enabled `PENDING` row whose time due is known; an `ABSOLUTE` row whose time base differs from the current system time base is not upcoming, unless it has come due and waits for a running sequence. Upcoming rows are ordered by when they will come due, then by row index. | Unit Test |
| REQ-SeqScheduler-040 | The component shall emit `ACTIVITY_HI` when a row's sequence is run and when it completes. | Unit Test |
| REQ-SeqScheduler-041 | The component shall report the telemetry channels of Section 5.3. | Unit Test |
| REQ-SeqScheduler-042 | Each instance shall run its own table independently of other instances in the deployment. | Integration Test |
| REQ-SeqScheduler-044 | A `LATE_TOLERANCE_SEC` below the tick period shall be treated as the tick period. | Unit Test |
| REQ-SeqScheduler-045 | Rows waiting for the running sequence shall run one per completion report, in the order of REQ-SeqScheduler-017. | Unit Test |
| REQ-SeqScheduler-046 | For a `START_RELATIVE` row, time due shall be the system time read on the first schedule tick plus the row's time. | Unit Test |
| REQ-SeqScheduler-047 | A load command shall not change when a `START_RELATIVE` or `TIME_BASE_RELATIVE` row becomes due. | Unit Test |
| REQ-SeqScheduler-051 | The component shall load a table file that holds fewer rows than the table, a file of zero rows included; each row the file does not hold shall be empty. | Unit Test |
| REQ-SeqScheduler-052 | When the table file holds more rows than the table, the component shall load the rows that fit and emit `WARNING_LO`. | Unit Test |
| REQ-SeqScheduler-053 | When the table file does not exist at the start-up load, the load shall give an empty table and emit `WARNING_LO`; it is not a load failure. | Unit Test |
| REQ-SeqScheduler-054 | An empty row, one with an empty sequence file name, shall never become due. | Unit Test |
| REQ-SeqScheduler-056 | On the first schedule tick handled after a table load, the events of REQ-SeqScheduler-021 and REQ-SeqScheduler-022 shall not be emitted. | Unit Test |
| REQ-SeqScheduler-057 | On command, the component shall emit an `ACTIVITY_HI` event giving the index, time due and sequence file name of the next-due row, or stating that no row is upcoming. | Unit Test |
| REQ-SeqScheduler-058 | On command, the component shall be disabled or enabled as a whole; while it is disabled every row shall be treated as a disabled row and no waiting row shall run. The command shall not change any row's enabled flag. The component shall start enabled. | Unit Test |
| REQ-SeqScheduler-059 | The table data product shall hold one record per row, in index order; when the container is full before the last row, the component shall send the rows that fit and emit `WARNING_LO`. | Unit Test |
| REQ-SeqScheduler-060 | When a `CANCEL_RUNNING` row is due, every due row ahead of it in the order of REQ-SeqScheduler-017 shall become `SKIPPED` with `WARNING_LO`, its sequence not run. | Unit Test |
| REQ-SeqScheduler-061 | For a `TIME_BASE_RELATIVE` row, time due shall be the system time read on the first tick reporting its base plus the row's time. | Unit Test |
| REQ-SeqScheduler-063 | On a clear command the component shall make every row of the table in memory empty; the table file shall not change. | Unit Test |
| REQ-SeqScheduler-064 | On a validate command the component shall read and check the table file the command names, or the file a load would read when it names none, as a load does, and shall change neither the table in memory, nor any row state, nor a table file, the start-up load of REQ-SeqScheduler-001 excepted when the command is the first one handled. | Unit Test |
| REQ-SeqScheduler-065 | A validate command shall fail with `WARNING_HI`, giving the reason, when the file fails a check that makes a load fail (Section 4.2), a file that does not exist included. | Unit Test |
| REQ-SeqScheduler-066 | A validate command shall fail with `WARNING_HI`, giving both row counts, when the file holds more rows than the table. | Unit Test |
| REQ-SeqScheduler-067 | A validate command shall fail when the sequence file of a row of the file that is not empty and fits the table, enabled or not, cannot be opened for reading; it shall emit `WARNING_HI` naming the row, the sequence file and the status of the open for each of the first four such rows, and one `WARNING_HI` giving the number of the others. | Unit Test |
| REQ-SeqScheduler-068 | A validate command that finds none of the faults of REQ-SeqScheduler-065 to 067 shall succeed with `ACTIVITY_HI`. | Unit Test |
| REQ-SeqScheduler-069 | A table file whose rows name sequence files that do not exist shall load, at start-up and on command, with no warning for those files. | Unit Test |
| REQ-SeqScheduler-070 | A table file shall hold its header and each of its rows in the serialized form of the types the component's FPP model defines for them, each sequence file name in the F Prime serialized string form, with no padding and no row state. | Unit Test |
| REQ-SeqScheduler-071 | A load or validate shall fail when a row of the file, a row beyond the table of REQ-SeqScheduler-052 included, holds a sequence file name longer than a row can hold, a time base, time mode, busy policy or enabled value that is no member of its enumeration, or a file name that holds a NUL character; such a row shall be neither cut nor accepted. | Unit Test |
| REQ-SeqScheduler-072 | A save command shall write the rows from the first row of the table through its last row that is not empty, and no row after that one. | Unit Test |
| REQ-SeqScheduler-073 | When a sequence run by this component is reported complete with a response other than `OK`, the component shall emit `WARNING_LO` giving the row and the `Fw.CmdResponse` value as reported, unchanged (a report of `BUSY` gives `BUSY`), and the row shall become `FAILED`, not `EXECUTED`, except as REQ-SeqScheduler-030 states. | Unit Test |
| REQ-SeqScheduler-074 | A `WAIT_FOR_RUNNING` row that a tick finds due and leaves waiting, a sequence run by this component being running when that tick ends, shall be reported once per wait by an `ACTIVITY_HI` event giving the row and the row whose sequence is running when the event is emitted, on that tick, except as REQ-SeqScheduler-079 states. | Unit Test |
| REQ-SeqScheduler-075 | While parameter `MAX_WAIT_SEC` is above zero, a waiting `WAIT_FOR_RUNNING` row shall become `SKIPPED`, its sequence not run, on the first tick after the one that found it due on which its time past due (REQ-SeqScheduler-078) is above `MAX_WAIT_SEC`. The component shall emit `WARNING_LO` giving the row for at least the first two such rows of a tick, and one `WARNING_LO` giving the number of the rows a tick skipped with no event of their own. | Unit Test |
| REQ-SeqScheduler-076 | While `MAX_WAIT_SEC` is zero, its default, or is not valid, no row shall be skipped for its time past due while it waits. | Unit Test |
| REQ-SeqScheduler-077 | The event emitted when a row's sequence is run (REQ-SeqScheduler-040) shall give the row's time past due (REQ-SeqScheduler-078) on the tick that runs it, in whole milliseconds, rounded down. | Unit Test |
| REQ-SeqScheduler-078 | The time past due of a row that has come due shall be its time past due on the tick that found it due plus the schedule ticks counted since that tick, at the tick period given to `configure`; a change of system time or of time base after that tick shall not change it. | Unit Test |
| REQ-SeqScheduler-079 | No tick shall emit more than four of the events of REQ-SeqScheduler-074; waiting rows not yet reported shall be reported on the ticks that follow, lowest row index first, four per tick, and a row that no longer waits shall not be reported. | Unit Test |

### External References

| Document | Identifier / Revision | Type | Governs |
|---|---|---|---|
| None | — | — | no external interfaces |

## 3. Design

### 3.1. How the table dispatches sequences

On every schedule tick the component takes each `PENDING` row that is not empty through the flow
below. Rows that have come due are taken in the order in which they came due, then row index. Only one sequence
run by this component is running at a time.

```mermaid
flowchart TD
    T(["Each tick, each PENDING row"]) --> E{Enabled?}
    E -- no --> N1["Next row<br/>(SKIPPED, RowSkippedDisabled,<br/>once its time has passed)"]
    E -- yes --> D{Due?}
    D -- no --> N2["Next row<br/>(row stays PENDING)"]
    D -- yes --> L{"First found more than<br/>LATE_TOLERANCE_SEC<br/>past due?"}
    L -- yes --> N3["SKIPPED, RowLate warning;<br/>next row"]
    L -- no --> C{"A CANCEL_RUNNING row<br/>due after it?"}
    C -- yes --> N5["SKIPPED, RowSkippedByCancel warning;<br/>next row"]
    C -- no --> B{"Sequence<br/>running?"}
    B -- no --> R["Run the row's sequence:<br/>EXECUTING, then EXECUTED or FAILED<br/>when reported complete"]
    B -- yes --> P{Busy policy}
    P -- WAIT_FOR_RUNNING --> H1["Hold: row waits<br/>(RowWaiting)"]
    P -- CANCEL_RUNNING --> H2["Cancel the running sequence;<br/>hold: row waits"]
    P -- SKIP_WHEN_RUNNING --> N4["SKIPPED, RowSkippedBusy warning;<br/>next row"]
```

A held row stays due and is taken through the last three decisions again on every tick, in the
same order with the rows that have come due since. The first due row is run on the first tick
that finds no sequence running, so waiting rows run one per completion report.

A `WAIT_FOR_RUNNING` row that waits is reported once by `RowWaiting`, with the row whose sequence
is running when the event is emitted. With `MAX_WAIT_SEC` above zero, a waiting `WAIT_FOR_RUNNING` row found
more than that time past due on a later tick is `SKIPPED` with a `RowWaitExceeded` warning before any
row is run (§3.5.2).

A due `CANCEL_RUNNING` row takes the place of everything due ahead of it: the running sequence is
cancelled, and every due row ahead of it in the order, waiting or newly due, is `SKIPPED` with a
`RowSkippedByCancel` warning. The row is run once the cancelled sequence is reported complete.
One cancel is sent for a running sequence, however many `CANCEL_RUNNING` rows come due.

A row or the whole component can be disabled; a disabled component treats every row as disabled.
Disabling the component is a state of the component: no row's enabled flag is changed by it, so
enabling the component leaves each row enabled or disabled as it was. A row that is due and
waiting when the component is disabled becomes `SKIPPED` at once, and a row whose time passes
while it is disabled becomes `SKIPPED`; neither is run when the component is enabled again.
On the first tick handled after a table load, `RowSkippedDisabled` and `RowLate` are not emitted,
so a load does not produce one event for every row whose time has already passed; `RowsSkipped`
gives the count.

Operations constraint: a row that is not held under its busy policy is run only within
`LATE_TOLERANCE_SEC` of its due time (2 s by default; §3.5.1). A row first found later than that is `SKIPPED` with a `RowLate` warning and is
not run later, so the table must be scheduled so that no row is found late, for example after a restart or a change
of time base.

When a row has come due:

| Row mode | The row has come due when |
|---|---|
| `ABSOLUTE` | system time is in the row's time base and has reached the row's time |
| `START_RELATIVE` | the row's time, as a delay, has passed since the first schedule tick |
| `TIME_BASE_RELATIVE` | the row's time, as a delay, has passed since the first tick on which system time was in the row's time base |

The sequencer reports each sequence complete on `seqDoneIn`, successfully or not. That report
frees the component to run the first due row on the following tick. A report other than `OK` sets
the row `FAILED` with a `SeqFailed` warning that carries the response; the next due row is run all
the same. A waiting row is not late: it
runs whenever the running sequence is reported complete, unless `MAX_WAIT_SEC` is set and the row is
more than that past due (§3.5.2). A sequence that is never reported
complete holds every waiting row until restart; there is no time-out on the sequence itself, and
with `MAX_WAIT_SEC` set the `WAIT_FOR_RUNNING` rows waiting behind it are skipped one by one as each exceeds it.

### 3.2. Component

`SeqScheduler` is an active component: table load, save, validation and data-product work run on the component
thread, not on the rate-group thread. The `run` port only counts the tick on the caller's thread
and queues one `runInternal` message if none is waiting, so ticks never fill the queue and relative delays
do not stretch while the thread is busy. The cost is that a tick is handled late during a load,
save, validation or data product (§7).

![Component Svc.SeqScheduler](img/SeqScheduler.svg)

Special ports, not drawn: command (`cmdIn`, `cmdRegOut`, `cmdResponseOut`), event (`logOut`,
`logTextOut`), telemetry (`tlmOut`), time (`timeCaller`), parameter (`prmGetOut`, `prmSetOut`),
data product (`productGetOut`, `productSendOut`).

### 3.3. Ports

| Name | Kind | Type | Purpose |
|---|---|---|---|
| `run` | sync input | `Svc.Sched` | Schedule tick: counted in `m_ticksPending`; queues `runInternal` when the count was zero |
| `runInternal` | internal | — | Handles the ticks counted since the last one handled |
| `seqDoneIn` | async input | `Fw.CmdResponse` | Completion report of the running sequence |
| `queryIn` | guarded input | `Svc.SeqSchedulerQuery` | Query for the i-th upcoming row (port defined in `Svc/Seq/Seq.fpp`); guarded: read on the caller's thread while the component thread edits the table |
| `pingIn` | async input, drop | `Svc.Ping` | Health ping |
| `seqRunOut` | output | `Svc.CmdSeqIn` | Runs a sequence file on the sequencer |
| `seqCancelOut` | output | `Svc.CmdSeqCancel` | Cancels the running sequence |
| `pingOut` | output | `Svc.Ping` | Health ping reply |

At most one `runInternal` message is queued at a time. A ping arriving on a full queue is dropped, as
in the other `Svc` components; any other message arriving on a full queue is the framework's
default assertion.

### 3.4. State

| Member | Values | Meaning | Read by `queryIn` |
|---|---|---|---|
| `m_table`, `m_rows` | `RowStatus[m_rows]` | The rows (§4.1), with their run-time `enabled` and `state`; what is dumped, and what is saved less `state`. `m_rows` is the row count given to `configure` | yes |
| `m_due` | `Fw::ExternalRedBlackTreeSet<DueRow>`, capacity `m_rows` | The due rows: rows that have come due and are not yet run or skipped. A `DueRow` is `{dueUsec, row}` and compares by `dueUsec`, then `row`, so the set is iterated in the order rows came due, then row index. Not saved | no |
| `m_upcoming[2]`, `m_upcomingActive` | two `Fw::ExternalRedBlackTreeSet<DueRow>`, capacity `m_rows`, and the index of the one queries read | The upcoming order (§3.6.3): built by the component thread in the set not being read, then exchanged | yes: the index, and the set it selects |
| `m_skipEvents`, `m_skipsWithoutEvent` | `FwSizeType` | Skipped rows of the current tick or disable command with and without an event of their own (§7) | no |
| `m_rowDue` | `{due, dueUsec}[m_rows]` | Per row: the row is among the due rows, and the `dueUsec` it was inserted with. The set finds and removes an element by its value, so each row keeps the value it was inserted with, and `queryIn` orders a waiting row by it. Every `due` flag is cleared when the due rows are cleared (successful load, component disable, `CLEAR_TABLE`) | yes |
| `m_waitReported` | `bool[m_rows]` | Per row: `RowWaiting` has been emitted for the row since it was last inserted among the due rows. Cleared when the row is inserted. Read and written by the component thread only, without the lock | no |
| `m_loadRows` | `Row[m_rows]` | Rows of the file being loaded, copied into `m_table` when the whole file has been checked; also the rows of the file being validated, which are not copied | no |
| `m_allocator`, `m_memId` | allocator and its identifier | Given to `configure`; used once to obtain the four arrays above and the storage of `m_due` and of the two `m_upcoming` sets in one allocation, and by `cleanup` to return it | no |
| `m_defaultTableFile` | string size `FileNameStringSize` | Table file name given to `configure` | no |
| `m_tickPeriodUsec` | U32 | Tick period in microseconds given to `configure` | yes |
| `m_enabled` | `Fw.Enabled` | The component is enabled; `ENABLED` at start. Changed only by `SET_ENABLED`, which changes no row's enabled flag | yes |
| `m_loadState` | `NOT_TRIED`, `LOADED_NEW`, `LOADED`, `FAILED` | No load attempted yet; a load succeeded and no tick has been handled since; a load succeeded; the start-up load failed and no load has succeeded since, so the table is empty but for rows set by command. A failed load command leaves the state unchanged | no |
| `m_tick` | U64 | Number of schedule ticks that have arrived; zero before the first, so the first tick is tick 1 | yes |
| `m_ticksPending` | `std::atomic<U32>` | Ticks counted by `run` and not yet handled; `run` queues `runInternal` only when it was zero | no |
| `m_tickTime` | `Fw.Time` | System time read on the last handled tick | yes |
| `m_bases[SeqSchedulerTimeBases]`, `m_baseCount` | `{base, firstTick, firstTime}` | Each time base reported on a tick so far, with the tick on which it was first reported and the system time of that tick; written once. When the handled tick stands for several counted ticks, the first entry is given tick 1 and the time read less one tick period for each tick counted after the first. The first entry is thus the base of tick 1 and the origin of every `START_RELATIVE` row | yes |
| `m_lastUnrecordedBase` | `TimeBase` | Last base that found the record full; `TimeBaseNotRecorded` is emitted when it changes, at most 8 times between successful loads | no |
| `m_seq` | `{state, row}` | `IDLE`, `RUNNING` or `CANCELLING` (the sequence region of the diagram), and the row whose sequence is running or being cancelled | no |

The three sequence states would fit one FPP state machine, but it is not used: a state-machine
signal is delivered through the component queue, so the tick would not see `Running` before it
takes the next row, each transition would add a queued message, and three states with five
transitions are as clear as an enumeration.

Every write to a member that `queryIn` reads is made on the component thread with the component
lock held. A load reads and checks the file into `m_loadRows` without the lock and copies it into `m_table`
under the lock. While the lock is held no file is touched and no port is called; `queryIn` takes
the current time base from `m_tickTime`.

A relative delay is counted in ticks: the delay divided by the tick period, rounded up. The
origin of a `START_RELATIVE` row is tick 1, the first tick. The origin of a `TIME_BASE_RELATIVE` row is the
recorded first tick of its base. A load or an edit moves no origin.

Order in which rows come due. Rows of different modes and time bases are ordered on one scale,
the tick count in microseconds (tick number × tick period); `dueUsec` is a signed 64-bit value
on that scale. A relative row's `dueUsec` is its due tick × the tick period. An `ABSOLUTE` row's
`dueUsec` is the current tick × the tick period, less the time by which system time is past the
row's time; it is below zero for a row found past its time on an early tick. `dueUsec` is
computed on the tick the row is found due and is not changed while the row is among the due
rows. Ties are broken by row index. `queryIn` orders upcoming rows on the same scale, with the
time still to go added for an `ABSOLUTE` row that is not yet due; a row among the due rows keeps
the `dueUsec` it was inserted with, so the query order is the order in which the rows are run.

The due rows are held in the existing `Fw::ExternalRedBlackTreeSet` of `Fw/DataStructures`, and so
is the upcoming order that `queryIn` reads (`m_upcoming`, §3.6.3), so this component has no sort
code of its own. The storage of the three sets (the due rows and two upcoming orders) is part of
the single `configure` allocation, each sized by the set's `getByteArraySize(rows)` and aligned by
`getByteArrayAlignment()`.
The set's iterator only goes forward. The cancel rule is therefore two forward steps: one walk
to find the last `CANCEL_RUNNING` row, then removal of the first element until that row is the
first.

```mermaid
stateDiagram-v2
    state SeqScheduler {
        [*] --> NotTried
        NotTried --> LoadedNew : load succeeds
        NotTried --> Failed : start-up load fails
        LoadedNew --> Loaded : tick handled
        Loaded --> LoadedNew : load succeeds
        LoadedNew --> LoadedNew : load succeeds
        Failed --> LoadedNew : load succeeds
        --
        [*] --> Idle
        Idle --> Running : row run
        Running --> Idle : completion report
        Running --> Cancelling : CANCEL_RUNNING row due, cancel sent
        Cancelling --> Idle : completion report
        Idle --> Idle : completion report, SeqDoneUnexpected
    }
```

A start-up load of a missing file succeeds with an empty table; a failed start-up load leaves an
empty table that can be filled by `SET_ROW`; a failed load command leaves the table as it was
(§4.2). A row is run only in `Idle`. The row whose sequence is running is `EXECUTING` unless a load, a `CLEAR_TABLE` or a `SET_ROW`
has replaced it since; the completion report sets it `EXECUTED`, or `FAILED` when the response is not `OK`, only if it is still `EXECUTING`. A load, successful or not, leaves the sequence region
unchanged, so a load never frees a row to run before the running sequence is reported complete.
In `Cancelling` no second cancel is sent.

### 3.5. Configuration and Setup

Each instance is configured once, before its thread starts:

```cpp
void configure(const Fw::StringBase& defaultTableFile,  // table file used when TABLE_FILE is not set or empty
               FwSizeType rows,                         // rows of the table; 1 to 65535
               U32 tickPeriodUsec,                      // period of the attached rate group; above zero
               Fw::MemAllocator& allocator,             // source of the table memory
               FwEnumStoreType memId = 0);              // identifier passed to the allocator
void cleanup();                                         // returns the memory at teardown
```

`configure` makes one allocation, for `rows` rows, the load copy, the per-row due records, the per-row `m_waitReported` flags and the storage of the due-row set and of the two upcoming orders (§3.4),
and asserts unless `rows` is 1 to 65535, `tickPeriodUsec` is above zero, `defaultTableFile` is
not empty, and the allocation is the size asked. It asserts if called twice. The
table has that many rows from then on. There is no compile-time table size. `rows` is at most
65535. `runInternal`, `queryIn` and every command handler assert that `configure` has been called.

Compile-time constants, in `config/SeqSchedulerCfg.fpp`, shared by every instance:

| Constant | Default | Meaning |
|---|---|---|
| `SeqSchedulerTimeBases` | 4 | Time bases whose first tick is recorded |
| `SeqSchedulerDpMaxBytes` | 8192 | Largest table data product container asked for |
| `FileNameStringSize` (existing, `config/AcConstants.fpp`) | 240 | Longest sequence file name |

Each instance is attached to one rate group, whose period is given to `configure`, and to one
sequencer of its own. The sequencer must report on `seqDoneIn` exactly once for each sequence run
on `seqRunOut`, including one it refuses and one it cancels, and must report nothing for a cancel
received while no sequence is running; `Svc.CmdSequencer` does. `Svc.FpySequencer` does not report
a run it refuses while busy (§7). A sequence
started on the same sequencer by any other means produces a report this component cannot tell from
its own.

```fpp
instance seqScheduler: Svc.SeqScheduler base id 0x10030000 \
  queue size 10 stack size Default.STACK_SIZE priority 100
```

#### 3.5.1. Configuring the late tolerance

`LATE_TOLERANCE_SEC` (§5.2) is the time past due within which a row is still run (REQ-SeqScheduler-021).
Its default is 2 s: two periods of a 1 Hz tick. Set it to at least two tick periods of the instance.

A row is evaluated only on a tick, so a row due just after one tick is first found due on the next, up to
one tick period late with ticks exactly on time. The rate group does not deliver ticks exactly on time. With a
tolerance of one tick period, a row due a few milliseconds after a tick is found more than the tolerance
past due as soon as the next tick is handled late by more than those few milliseconds, and it is `SKIPPED`
with `RowLate`. This was observed on `Ref` with a tolerance of 1 s and a 1 s tick: a row due at 647.000 s, ticks
handled at 646.994 s and 648.004 s, the row found 1.004 s past due and skipped. With two tick periods the
row is skipped only when a tick is handled a whole period late.

This applies to `ABSOLUTE` rows, which are judged by system time. A relative row is judged by the ticks
counted (§3.5) and is not skipped by tick jitter.

| Tolerance | Effect |
|---|---|
| Below one tick period | Treated as one tick period (REQ-SeqScheduler-044), with the effect of the next row. Not advised |
| One tick period up to less than two | A row may be skipped by tick jitter alone, as above. Not advised |
| Two tick periods or more | A row is skipped only when ticks are delayed or lost by a period or more. A larger value also widens the time after a restart or a `LOAD_TABLE` within which a row is run again (§7) |

The parameter is in whole seconds and its default is not derived from the tick period given to `configure`.
An instance on a tick slower than 1 Hz must set the parameter itself, to at least two of its tick periods;
an instance on a faster tick may keep 2 s or set a smaller whole number of seconds that is still at least
two tick periods (1 s for a tick of 2 Hz or faster). Until the parameters are loaded the parameter is not
valid and one tick period is used, so the parameters are loaded before the rate group starts.

#### 3.5.2. Configuring the maximum wait

`MAX_WAIT_SEC` (§5.2) bounds how far past its due time a waiting `WAIT_FOR_RUNNING` row may still be run
(REQ-SeqScheduler-075). The limit is on the time past due, not on the time waited: it includes the lateness
the row was found with. Its default is 0: no limit, the behaviour before the parameter existed
(REQ-SeqScheduler-076). An invalid parameter also means no limit.

The time a row is past due is measured on the tick count (§3.4, REQ-SeqScheduler-078): the current tick × the
tick period, less the `dueUsec` the row was inserted among the due rows with. It is the lateness the row was
found with plus the ticks handled since, so a change of system time or of time base while the row waits does
not change it. It is never negative. `MAX_WAIT_SEC` is widened to 64 bits before it is scaled to microseconds
and compared with it. A row is run only on a tick (§3.6.1 step 7), and `SeqRun` reports the same quantity on
that tick, divided by 1000 and rounded down to whole milliseconds (REQ-SeqScheduler-077).

Each tick, before any row is evaluated or run, every `WAIT_FOR_RUNNING` row already among the due rows whose
time past due is above `MAX_WAIT_SEC` becomes `SKIPPED` with `RowWaitExceeded`. This holds also on the tick
that follows the completion report, when no sequence is running any more: a row over the limit is skipped,
not run late. A row is not judged on the tick that finds it due, where only `LATE_TOLERANCE_SEC` applies.
The rule covers `WAIT_FOR_RUNNING` rows only; a `CANCEL_RUNNING` row waiting for its cancel to be reported is
not skipped for its wait.

A waiting row is run at the earliest on the tick after the one that found it due, one tick period further
past due.

| Setting | Effect |
|---|---|
| 0 (default), or not valid | No limit: a waiting row runs whenever the running sequence is reported complete |
| Below `LATE_TOLERANCE_SEC` + one tick period | A row found late within the tolerance that has to wait may be skipped on the next tick although the running sequence was reported complete in between. Not advised |
| `LATE_TOLERANCE_SEC` + one tick period or more | A waiting row is skipped on the first tick that finds it more than `MAX_WAIT_SEC` past due, up to one tick period after that time |

The parameter is read each tick. Setting it while rows wait skips, on the next tick, every waiting
`WAIT_FOR_RUNNING` row already more than the new value past due; a skipped row is returned to `PENDING` only
by `SET_ROW`, `SET_ROW_ENABLED` or a load.

The parameter does not end the wait of the component: the sequence stays running until it is reported
complete, and `WAIT_FOR_RUNNING` rows that come due meanwhile wait and are skipped in turn.

### 3.6. Port Handlers

#### 3.6.1. run and runInternal

`run` adds one to `m_ticksPending` with a single atomic fetch-and-add and queues `runInternal` when the value fetched was zero; it does nothing else. `runInternal` is handled on the component thread.
The table is loaded, if no load has been attempted, by the first tick before any row is evaluated, or by the first command before it is handled; a `LOAD_TABLE` that is the first command is itself that start-up load, and the file is read once. Each tick, in order:

1. takes the count from `m_ticksPending` with a single atomic exchange with zero, and adds it to `m_tick`; reads system time into `m_tickTime`, and records the reported time base, its tick and its time if it is new and a slot is free; if none is free and the base differs from the last one reported this way, emits `TimeBaseNotRecorded`;
2. in `NOT_TRIED`, loads the table;
3. with the component disabled, sets every due row `SKIPPED` with `RowSkippedDisabled` and clears the due rows (the disable command has already done so for the rows due at that time);
4. with `MAX_WAIT_SEC` above zero, walks the rows by index and, for each `WAIT_FOR_RUNNING` row marked due in `m_rowDue` whose time past due on the tick count is above `MAX_WAIT_SEC`, removes it from the due rows and sets it `SKIPPED` with `RowWaitExceeded`, within the limit of two events that steps 3 to 5 share (step 10, §7). The rows marked due at this point were found due on an earlier tick; the step does not depend on whether a sequence is running;
5. takes each `PENDING`, not empty row that has come due and is not among the due rows, in index order: a disabled row becomes `SKIPPED` with `RowSkippedDisabled`; a row over the late tolerance becomes `SKIPPED` with `RowLate`; any other row is inserted among the due rows with its `dueUsec`, its `m_waitReported` cleared. In `LOADED_NEW` neither event is emitted;
6. walks the due rows forward to find the last `CANCEL_RUNNING` row; if there is one, removes the first due row, setting it `SKIPPED` with `RowSkippedByCancel`, until that row is the first, and, if the state is `Running`, sends the cancel, emits `SeqCancelled` and enters `Cancelling`;
7. in `Idle`, runs the first due row, if there is one, and removes it;
8. walks the rows by index and, for each `SKIP_WHEN_RUNNING` row marked due in `m_rowDue`, removes it from the due rows by value and sets it `SKIPPED` with `RowSkippedBusy`: a row is left among the due rows only while a sequence is running. The set is not iterated while it is changed;
9. in `Running` or `Cancelling`, walks the rows by index and, for each `WAIT_FOR_RUNNING` row marked due whose `m_waitReported` is not set, emits `RowWaiting` with the row and `m_seq.row` and sets `m_waitReported`, for at most four rows; the others are reported by this step on the following ticks, lowest index first, if they are then still among the due rows;
10. emits `RowSkipsNotReported` when steps 3 to 8 skipped more rows than got an event: at most four skipped rows of a tick get their own event, the rest are counted (§5.4, §7); in `LOADED_NEW`, enters `LOADED`; rebuilds the upcoming order (§3.6.3);
11. writes telemetry.

Running a row is: call `seqRunOut` with the row's file name, set the row `EXECUTING`, emit `SeqRun` with the time the row is past due on the tick count (§3.5.2) in whole milliseconds, rounded down,
enter `Running`. `LATE_TOLERANCE_SEC` is read each tick;
a value below the tick period is taken as the tick period (§3.5.1 states the value to configure). Lateness is system time minus row time for an `ABSOLUTE` row and ticks past due
for a relative row, compared in 64 bits.

#### 3.6.2. seqDoneIn

In `Running` or `Cancelling`: emits `SeqCompleted` for the running row,
with a response other than `OK` also emits `SeqFailed` with the row and the response; sets that row `EXECUTED`, or `FAILED` when the response is not `OK`, and writes `LastExecutedRow` if the row is still `EXECUTING`; and enters `Idle`. Every response that is not `OK` is treated alike, whatever its value. A row replaced by a load, a `CLEAR_TABLE` or a `SET_ROW` while its sequence ran is no longer `EXECUTING` and is left as it is. In `Idle`: emits `SeqDoneUnexpected` and changes nothing.

#### 3.6.3. queryIn

Called by another component with argument i; runs on the caller's thread under the component
lock. The upcoming rows are the enabled, not empty `PENDING` rows whose time due is known, none while the component is disabled, ordered by time
due on the tick count, the order in which they will come due (§3.4), then by row index. A waiting row is upcoming, with a time due that has passed; a waiting `ABSOLUTE` row stays upcoming, with the time of its row, when system time has since changed to another time base, because it still runs. The handler returns `true` with the time due and file name of the i-th of
them, 0 being the soonest, or `false` when fewer than i+1 rows are upcoming.

The order is kept in `m_upcoming`, two `Fw::ExternalRedBlackTreeSet<DueRow>` sets of capacity
`m_rows`: one is read by queries, the other is built. The component thread rebuilds the order at
the end of every tick and of every command that changes the table or the enable flags (`SET_ROW`,
`SET_ROW_ENABLED`, `SET_SEQ_ENABLED`, `SET_ENABLED`, `CLEAR_TABLE`, a successful load): it clears the set not
being read, inserts every upcoming row without holding the lock, and then makes that set the one
read, holding the lock for that exchange only. A load, under the lock that exchanges the table, first makes an emptied set the one read, so that no query pairs the old order with the new table. A query walks the set being read from its first
entry to the i-th entry that is still upcoming, at most `m_rows` steps and i + 1 when no row has
changed since the order was built, each step a constant-time check of one row. A row changed by a
command since the order was built is passed over when it is no longer upcoming, and is reported
with its current time and file name when it is; it takes its new place in the order when the
command's handler ends. `NextRow`, `NextTimeDue` and `REPORT_ACTIVE_ROW` read position 0.

A relative row's time due is fixed once its origin is recorded, so it does not move when system
time is changed. The row itself is run by tick count: after a change of system time, or under
another time base, the time due names a time at which the row is not run. It is also up to one
tick period before the run, because the delay is rounded up to a whole tick.

| Row | Time due returned | Upcoming? |
|---|---|---|
| `ABSOLUTE`, base equal to the current system time base | The row's time | yes |
| `ABSOLUTE`, another base | — | no: it cannot be ordered against the current base |
| `START_RELATIVE`, before the first tick | — | no: time due unknown |
| `START_RELATIVE` | System time of the first tick plus the row's time, in the time base of the first tick | yes |
| `TIME_BASE_RELATIVE` with its base recorded | System time read on the first tick reporting its base plus the row's time | yes |
| `TIME_BASE_RELATIVE`, base not yet reported | — | no: time due unknown |

#### 3.6.4. pingIn

Returns the key on `pingOut`.

## 4. Table

### 4.1. Row fields

The table is an array of `RowStatus`, a `Row` and its `state`; its length is the row count given to
`configure`. `Row` is the part a table file holds (§4.2); `RowStatus` is what a data product record holds (§4.3). A row with an empty `fileName` is an empty row: it never becomes due and is not
counted. Each row stores:

| Field | Type | Meaning | Set by |
|---|---|---|---|
| `time` | `Fw.TimeValue`, the stored form of `Fw.Time`: time base, time context, seconds, microseconds | `ABSOLUTE`: the time the row is due. Relative modes: seconds and microseconds are the delay. The time base is matched for `ABSOLUTE` and `TIME_BASE_RELATIVE` and ignored for `START_RELATIVE`. The time context is ignored. | `SET_ROW`, table file |
| `mode` | `TimeMode` | `ABSOLUTE`, `START_RELATIVE` or `TIME_BASE_RELATIVE` | `SET_ROW`, table file |
| `fileName` | string size `FileNameStringSize` | Sequence file to run; empty in an empty row | `SET_ROW`, table file |
| `busyPolicy` | `BusyPolicy` | `WAIT_FOR_RUNNING`, `CANCEL_RUNNING` or `SKIP_WHEN_RUNNING` (§3.1) | `SET_ROW`, table file |
| `enabled` | `Fw.Enabled` | `ENABLED`: the row is run when due. | `SET_ROW` (always `ENABLED`), `SET_ROW_ENABLED`, `SET_SEQ_ENABLED`, table file |
| `state` | `RowState` | `PENDING`: not yet run or skipped. `EXECUTING`: its sequence was run and is not yet reported complete. `EXECUTED`: its sequence was run and is reported complete with `OK`. `FAILED`: its sequence was run and is reported complete with another response; the run was refused, failed or was cancelled. `SKIPPED`: its time passed without a run. | The component; not in the table file |

### 4.2. Table file

The table file is a header, n rows in index order, then a checksum. The FPP model defines the
header (`TableFileHeader`) and the row (`Row`); the file holds their serialized form, written and
read by the serializers generated from the model (REQ-SeqScheduler-070). The component has no
byte layout of its own, and a change of the model or of a configured type size changes the file
with it. The file need not fill the table: n runs from zero to the table's row count, and the
rows after the n-th are empty. It is written by
`Svc/SeqScheduler/scripts/seq_schedule_table.py` from a JSON list of rows, or by `SAVE_TABLE`.
The script takes the deployment's JSON dictionary and serializes `TableFileHeader` and `Row` with
the types it reads there, so it holds no header or row layout either. The checksum is not in the
dictionary: the script computes the default `Utils::Hash` (CRC-32, below), and a project that
configures another hash changes the script's checksum function with it.

| File part | Type | Bytes | Value |
|---|---|---|---|
| Header | `TableFileHeader` | 3 | `version` (U8): `TableFileVersion`, 2. `rowCount` (U16): n, the number of rows that follow |
| Row 0 … row n − 1 | `Row` each | 22 + length of the file name, by default (below) | One row |
| Checksum | digest of `Utils::Hash` | `HASH_DIGEST_LENGTH` (4 by default) | Hash of all preceding bytes; by default CRC-32, polynomial 0xEDB88320 reflected, initial 0xFFFFFFFF, final XOR 0xFFFFFFFF |

Each row is one serialized `Row`, its members in model order:

| Member | Bytes (default configuration) | Serialized form |
|---|---|---|
| `time` | 11 | `Fw.TimeValue`: time base (`TimeBase`, stored as `FwTimeBaseStoreType`, 2), time context (`FwTimeContextStoreType`, 1), seconds (U32), microseconds (U32, 0–999999) |
| `mode` | 1 | `TimeMode` |
| `fileName` | 8 + length | F Prime string: the length (`FwSizeStoreType`, 8 where `FwSizeType` is 64 bits), then that many characters; no terminator, no padding |
| `busyPolicy` | 1 | `BusyPolicy` |
| `enabled` | 1 | `Fw.Enabled`: 0 `DISABLED`, 1 `ENABLED` |

A row is thus 22 bytes plus the length of its file name, and an empty row 22 bytes. A table of 16
rows whose names have 20 characters is a file of 3 + 16 × 42 + 4 = 679 bytes; in the earlier
format, whose rows were 255 bytes whatever the name, it was 4087. Every number is in the F Prime serialized byte order, most significant byte first, and the
checksum is the bytes of the `Utils::HashBuffer`, by default one U32 in that order. The file holds no padding and
no row state. Three things in it are not needed by the schedule and are kept for a stated
reason:

| Kept | Bytes | Reason |
|---|---|---|
| Time context | 1 per row | It is part of `Fw.TimeValue`, the framework type `SET_ROW` and the data product also use; a time type of the component's own would save one byte and add a second form of time |
| Seven of the eight bytes of the name length | 7 per row | `FwSizeStoreType` is the configured width of every serialized F Prime string length: 8 where `FwSizeType` is 64 bits, as on the default Unix platforms, 4 on a 32-bit target. A project that wants shorter files configures it as U16; the component and the script take every size from the model and the dictionary and so follow it by design; no test builds with another width |
| Interior empty rows | 22 each | Rows are held by position; `SAVE_TABLE` already ends the file at the last row that is not empty |

The checksum is not an FPP type: it is the digest `Utils::Hash` gives, held in a
`Utils::HashBuffer` and written and read as that buffer's bytes, as the framework does for the
other files it checksums. Nothing in the component shifts, swaps or copies bytes into fields.

File version 2 is this format. Version 1, the fixed-size rows of the earlier design, is not read:
such a file fails with `VERSION` and is written again by the script from its JSON source.

Reading. A load or validation uses one buffer of the largest serialized size of a `Row`
(`Row::SERIALIZED_SIZE`, 262 bytes by default), whatever the size of the file, and reads the file
twice:

1. The file is opened once and stays open for both passes. The file size is taken. A file
   shorter than a header and a checksum fails with `SIZE`.
2. Every byte before the checksum is read through the buffer and hashed; a digest that differs
   from the checksum fails with `CHECKSUM`. This is done before any byte is interpreted, so
   that damage anywhere in the file, the header included, and a file cut short or extended in
   transfer, whose last bytes are then not the digest of the rest, are found here.
3. The file is sought back to its start. The header is read and deserialized. A version other
   than `TableFileVersion` fails with `VERSION`.
4. The rows are read from the first byte after the header. For each of the n rows, the bytes
   from the row's start up to the checksum, or as many of them as the buffer holds, are read and
   one `Row` is deserialized from them; the next row starts where the deserializer stopped, and
   the file is sought there. A row that starts where the checksum starts fails with `SIZE`. A
   row that does not deserialize, or holds an invalid value (table below), fails with
   `ROW_CONTENT`. This is done for every row of the file, also the rows beyond the table of an
   over-long file, since a row's size is known only by reading it. The bytes of the header and
   of each row, as deserialized, are hashed again.
5. Bytes left between the end of row n − 1 and the checksum fail with `SIZE`.
6. The digest of the bytes the second pass deserialized is compared with the checksum; a
   difference, which means the file was written between the two passes, fails with `CHECKSUM`.
   No row is thus loaded that the checksum did not cover.

A NUL character inside a name passes the string deserializer, which then holds a shorter name.
The component finds it without reading the length itself: the bytes the deserializer consumed
differ from the serialized size of the row it produced, and the row fails with `ROW_CONTENT`.

Every status the deserializers and the file calls return is checked. The generated deserializers
make these checks, which the unit tests confirm on a file with a valid checksum
(REQ-SeqScheduler-071):

| Bytes of the row | Deserializer result | Load result |
|---|---|---|
| Name length greater than `FileNameStringSize`, or than the bytes left | `FW_DESERIALIZE_SIZE_MISMATCH`; nothing is cut | `ROW_CONTENT` |
| Time base, mode or busy policy that is no member of its enumeration | `FW_DESERIALIZE_FORMAT_ERROR` | `ROW_CONTENT` |
| Enabled byte other than 0 or 1 | `FW_DESERIALIZE_FORMAT_ERROR` | `ROW_CONTENT` |
| Row ending past the start of the checksum | `FW_DESERIALIZE_BUFFER_EMPTY` or `FW_DESERIALIZE_SIZE_MISMATCH` | `ROW_CONTENT` |

Loading. The table is loaded at start-up, by the first tick or the first command, and on `LOAD_TABLE`, from the file named by
`TABLE_FILE`, or by the default name given to `configure` when `TABLE_FILE` is not set or is
empty. A file of zero rows is a valid table file and loads an empty table; it did so before `CLEAR_TABLE` and the save of an empty table existed, and it is now also what such a save writes. A file of zero bytes
is not a table file: it has no version, row count or checksum, and fails with `SIZE`. A load does
not open or look for the sequence files its rows name, so a table may be loaded before its
sequence files exist; a row whose sequence file is missing when it comes due is run all the same,
and the sequencer reports the failure (§7). A load replaces the whole table in memory, so it discards unsaved edits; it empties
the due rows; it keeps the tick count and the recorded time bases, so it does not change when a
relative row becomes due. Row state is not in the file: every loaded row starts `PENDING` and is
evaluated again. On the first tick handled after the load, a row whose time has passed by more
than `LATE_TOLERANCE_SEC` becomes `SKIPPED` with no event, a row that was `EXECUTED` before the
load included.

| File | Result |
|---|---|
| Does not exist, at the start-up load | The load succeeds with an empty table and `TableFileMissing` (`WARNING_LO`); `TableLoaded` is not emitted. The table can then be filled with `SET_ROW` |
| Does not exist, on a `LOAD_TABLE` that is not the start-up load | Load failure, reason `OPEN`: a wrong `TABLE_FILE` does not pass for an empty schedule |
| Holds more rows than the table | The rows that fit are loaded; `TableFileRowsDropped` (`WARNING_LO`) gives both counts. The checksum covers the whole file, and the rows not loaded are deserialized and checked like the others: a fault in one of them fails the load |
| Fails a check below | Load failure |

A load failure emits `TableLoadFailed` with one of these reasons. At the start-up load it leaves
an empty table, which can be filled with `SET_ROW`; a row set this way is `PENDING` and runs when
due. On a load command it leaves the table, the due rows, the row states and the load state as they were: the
file is read and checked into the load copy, which is discarded:

| Reason | Condition |
|---|---|
| `OPEN` | The file cannot be opened; on a load command, also a file that does not exist |
| `READ` | The file cannot be read |
| `SIZE` | The file is shorter than a header and a checksum; or, with a good checksum, its rows do not end where the checksum starts: the header counts more rows than the file holds, or bytes follow the last row |
| `VERSION` | The version is not `TableFileVersion` (2); a file of the earlier format included |
| `CHECKSUM` | The checksum does not match; a file cut short or extended after it was written included |
| `ROW_CONTENT` | With a good checksum, a row does not deserialize (a file name longer than `FileNameStringSize`, an unknown mode, busy policy or time base, an enabled byte other than 0 or 1, a row ending past the start of the checksum), or it deserializes and holds microseconds above 999999, a file name with a NUL character in it, or is enabled with an empty file name |

Saving. `SAVE_TABLE` writes the rows up to the last one that is not empty to the table file name
+ `.tmp`, then renames it onto the table file; the old file stands until the rename. The
temporary name is built in a string four characters longer than the name, so it is never cut. A
table whose rows are all empty is saved as a file of zero rows, which loads an empty table. The header and each row are serialized into the buffer of the largest serialized `Row` size by their generated serializers, written, and hashed as written. A failure emits `TableSaveFailed` with reason `OPEN`, `WRITE` or `RENAME`. After a failed write or rename the temporary file is removed; a failure of that removal is not reported.

Validating. `VALIDATE_TABLE` reads the file its `fileName` argument names, or with an empty
argument the file a `LOAD_TABLE` would read, into the load copy, makes the checks below, and
discards the copy. A file can thus be checked before `TABLE_FILE` is set to it. The table in
memory, the due rows, the row states, the load state and every table file are not changed, and
telemetry channel `TableLoaded` is not written. Unlike a load, it fails on a file with more rows
than the table and on a sequence file that cannot be opened. It reports every fault it finds, not
only the first, except that a file failing the first check is not read further:

| Check, in order | Fault reported | Then |
|---|---|---|
| The file passes every check of a load: it exists, opens, reads, and its size, version, checksum and row content are valid | `TableValidationFailed` with the `LoadFailure` reason | stops |
| The file holds no more rows than the table | `TableValidationRowsOver` with both counts | goes on with the rows that fit |
| For each row of the file that fits the table and is not empty, enabled or not, in index order: the sequence file opens for reading (it is opened and closed, not read) | `TableValidationSeqFileNotOpened` with the row, the name and the status of the open, for the first four such rows; `TableValidationSeqFilesNotReported` with the number of the others | goes on to the last row |

With no fault the command succeeds with `TableValidated` and the number of rows in the file. With
any fault it fails with `EXECUTION_ERROR`. The content of a sequence file is not checked; the
sequencer does that when it runs or validates the file. A sequence file that exists but cannot be
opened, for example for lack of permission, is reported like one that does not exist; the status
tells them apart. When `VALIDATE_TABLE` is the first command and no tick has been handled, the
start-up load is made first, as before any command, with its own events.

The validation runs in one command handler on the component thread: one read of the file, and one
open for each row that is not empty. No tick is handled meanwhile. The command itself changes no
row, but a row that comes due while it runs is evaluated after it, and when the validation took
longer than `LATE_TOLERANCE_SEC` that row is found late and `SKIPPED` with `RowLate`, as during a
long load, save or data product (§7). A validation of a large table on a running schedule is
therefore made with `LATE_TOLERANCE_SEC` raised above the time it takes, and restored only after the first tick
that follows the validation has been handled.

### 4.3. Data product

| Data product | Kind | Id | Content |
|---|---|---|---|
| `RowRecord` | record | 0 | One `RowStatus`: the `Row` exactly as a table file holds it (§4.2), then its `state`. A record is a file row with one byte added, so the two are one layout, and its bytes are those of the earlier design's record |
| `TableContainer` | container | 0 | One `RowRecord` per row of the table, empty rows included, in index order, so the n-th record is row n; default priority 10 |

`DUMP_TABLE` asks for a container sized for every row, or of `SeqSchedulerDpMaxBytes` when that
is smaller. If the container holds fewer than all rows, the rows that fit are sent and
`TableDumpTruncated` (`WARNING_LO`) gives both counts.

The data product is the ground's view of the current table, and the only place a row's state is
written. It is not a table file.

## 5. Ground Interface

### 5.1. Commands

| Command | Arguments | Effect |
|---|---|---|
| `LOAD_TABLE` | — | Load the table from the table file (§4.2) |
| `SAVE_TABLE` | — | Write the table, without row states, to the table file; a table of empty rows is written as a file of zero rows |
| `SET_ROW` | `row`, `time`, `mode`, `fileName`, `busyPolicy` | Set those four fields of one row together and enable the row. The row returns to `PENDING` and leaves the due rows. |
| `SET_ROW_ENABLED` | `row`, `enabled` | Enable or disable a row. Its state is unchanged. The way to disable a row after `SET_ROW` has enabled it |
| `SET_SEQ_ENABLED` | `fileName`, `enabled` | Enable or disable every row holding that sequence file name |
| `DUMP_TABLE` | — | Send the table data product |
| `REPORT_ACTIVE_ROW` | — | Emit `ActiveRow` for the next-due row, the row `queryIn` returns for i = 0, or `NoActiveRow` when no row is upcoming |
| `SET_ENABLED` | `enabled` | Disable or enable the whole component. While disabled, every row is treated as a disabled row: none is run, none is upcoming, every due row becomes `SKIPPED` with `RowSkippedDisabled` when the disable command is handled (an enable before the next tick does not bring it back), and a row whose time passes becomes `SKIPPED` for good. No row's enabled flag is changed, so each row is enabled or disabled as before once the component is enabled. The running sequence is not cancelled. Not saved: the component starts enabled |
| `CLEAR_TABLE` | — | Make every row of the table in memory empty (§4.1): empty file name, not enabled, `PENDING`, zero time, first mode and busy policy. The due rows are emptied. The table file is not changed until `SAVE_TABLE`. The running sequence is not cancelled; its completion is reported by `SeqCompleted` and sets no row state. The relative origins, the component enable and the load state are kept |
| `VALIDATE_TABLE` | `fileName` | Check a table file without loading it (§4.2): the file named, or with an empty name the file `LOAD_TABLE` would read. Fails on a corrupt or missing file, on more rows than the table, and on a sequence file that cannot be opened. Changes no row and no file |

Edits change the table in memory only, until `SAVE_TABLE`. No command affects a sequence that is
already running; `SET_ROW` on an `EXECUTING` row returns it to `PENDING` while its sequence runs on, and `CLEAR_TABLE` empties it likewise. Disabling a waiting row removes it from the due rows; the row becomes `SKIPPED` on the next tick.

A command fails with `CmdRejected` (`WARNING_HI`), the table unchanged, on these argument errors:

| Reason | Condition | Applies to |
|---|---|---|
| `ROW_INDEX` | `row` is the table's row count or above | `SET_ROW`, `SET_ROW_ENABLED` |
| `TIME` | Microseconds above 999999 | `SET_ROW` |
| `FILE_NAME` | Empty sequence file name, or enabling a row whose sequence file name is empty | `SET_ROW`, `SET_SEQ_ENABLED`, `SET_ROW_ENABLED` |
| `NO_MATCH` | No row holds the sequence file name | `SET_SEQ_ENABLED` |

### 5.2. Parameters

| Parameter | Type | Default | Purpose | Read |
|---|---|---|---|---|
| `TABLE_FILE` | string size `FileNameStringSize` | `""` | Table file path; when not set or empty, the default name given to `configure` is used | At each load and save |
| `LATE_TOLERANCE_SEC` | U32 | 2 | Seconds past due within which a row is still run; below the tick period, or while the parameter is not valid (before the parameters are loaded), the tick period is used. The default is two periods of a 1 Hz tick; §3.5.1 states how to set it | Each tick |
| `MAX_WAIT_SEC` | U32 | 0 | Seconds past due beyond which a waiting `WAIT_FOR_RUNNING` row is skipped; 0, or a parameter that is not valid, is no limit (§3.5.2) | Each tick |

### 5.3. Telemetry

| Channel | Type | Content |
|---|---|---|
| `TableLoaded` | bool | A load has succeeded, with or without a file; false only until then. Unchanged by a failed load command, by `CLEAR_TABLE` and by `VALIDATE_TABLE` |
| `Enabled` | `Fw.Enabled` | The component is enabled |
| `NextRow` | `FwSizeType` | Index of the soonest upcoming row; the table's row count when none |
| `NextTimeDue` | `Fw.TimeValue` | Time due of that row, as `queryIn` returns it for i = 0; zero time in `TB_NONE` when none. Written every tick |
| `RunningRow` | `FwSizeType` | Row whose sequence is running or being cancelled; the table's row count when none |
| `LastExecutedRow` | `FwSizeType` | Row whose sequence was last reported complete, with `OK` or not, so also a `FAILED` row; not written until there is one |
| `RowsWaiting` | `FwSizeType` | Number of due rows: rows waiting for the running sequence to be reported complete |
| `RowsPending` | `FwSizeType` | Count of `PENDING` rows that are not empty |
| `RowsExecuted` | `FwSizeType` | Count of `EXECUTED` rows; an `EXECUTING` row is in none of the four counts and is shown by `RunningRow` |
| `RowsSkipped` | `FwSizeType` | Count of `SKIPPED` rows |
| `RowsFailed` | `FwSizeType` | Count of `FAILED` rows |

### 5.4. Events

| Event | Severity | Meaning |
|---|---|---|
| `TableLoaded` | activity high | Table loaded, with the number of rows read |
| `TableFileMissing` | warning low | Table file not found; the table is empty |
| `TableFileRowsDropped` | warning low | Table file holds more rows than the table; the rows that fit were loaded |
| `TableLoadFailed` | warning high | Table load failed, with its reason (§4.2) |
| `TableSaved` | activity high | Table file written, with the number of rows written; zero for a table of empty rows |
| `TableSaveFailed` | warning high | Table file could not be written, with its reason |
| `TableCleared` | activity high | Every row of the table in memory made empty by `CLEAR_TABLE`, with the number of rows that were not empty |
| `TableValidated` | activity high | `VALIDATE_TABLE` found no fault in the file, with the file name and the number of rows in the file |
| `TableValidationFailed` | warning high | `VALIDATE_TABLE`: the file fails a check of a load, with the file name and the `LoadFailure` reason (§4.2) |
| `TableValidationRowsOver` | warning high | `VALIDATE_TABLE`: the file holds more rows than the table; gives the file name and both counts |
| `TableValidationSeqFileNotOpened` | warning high | `VALIDATE_TABLE`: the sequence file of a row cannot be opened for reading, because it does not exist or for another reason; gives the row, the name and the status of the open. At most four per command |
| `TableValidationSeqFilesNotReported` | warning high | `VALIDATE_TABLE`: number of rows with a sequence file that cannot be opened beyond the four that got their own event |
| `SeqRun` | activity high | Sequence of a row run; gives the row, the file name and the whole milliseconds by which the run is past the row's due time, measured on the tick count (§3.5.2) |
| `SeqCompleted` | activity high | Sequence of a row reported complete, with the sequencer's response |
| `SeqFailed` | warning low | Sequence of a row reported complete with a response other than `OK`; gives the row and the response as reported. Emitted after `SeqCompleted`; the row becomes `FAILED`, unless a load, `CLEAR_TABLE` or `SET_ROW` replaced it while its sequence ran (§3.6.2) |
| `SeqCancelled` | activity high | Cancel of the running sequence sent for a due `CANCEL_RUNNING` row; names both rows |
| `SeqDoneUnexpected` | warning low | Completion report received while no sequence run by this component is running |
| `RowLate` | warning low | Row found over `LATE_TOLERANCE_SEC` past due and skipped; not emitted on the first tick handled after a table load |
| `RowSkippedBusy` | warning low | `SKIP_WHEN_RUNNING` row came due while a sequence was running and was skipped |
| `RowWaiting` | activity high | `WAIT_FOR_RUNNING` row came due while a sequence was running and waits; names the row and the running row, the index the sequence running when the event is emitted was run from. Once for each time the row comes to wait; at most four per tick, the others on the following ticks |
| `RowWaitExceeded` | warning low | Waiting `WAIT_FOR_RUNNING` row found more than `MAX_WAIT_SEC` past due and skipped; names the row |
| `RowSkippedByCancel` | warning low | Due row skipped because a `CANCEL_RUNNING` row came due after it; names both rows |
| `RowSkippedDisabled` | activity low | Time of a disabled row passed, the row or the component being disabled, or a waiting row was skipped at a component disable; argument `cause` tells which (`ROW_DISABLED`, `SCHEDULER_DISABLED`, `WAITING_AT_DISABLE`); not emitted on the first tick handled after a table load |
| `RowSkipsNotReported` | warning low | One tick, or one `SET_ENABLED` command, skipped more rows than got their own event (`RowWaitExceeded`, `RowSkippedDisabled`, `RowLate`, `RowSkippedByCancel` or `RowSkippedBusy`; at most four, §7); `count` gives the rest. The row states and `RowsSkipped` show them all |
| `ActiveRow` | activity high | Answer to `REPORT_ACTIVE_ROW`: index, time due and file name of the next-due row |
| `NoActiveRow` | activity high | Answer to `REPORT_ACTIVE_ROW`: no row is upcoming |
| `EnabledSet` | activity high | Component enabled or disabled |
| `TimeBaseNotRecorded` | warning high | A reported time base found the record of `SeqSchedulerTimeBases` bases full; emitted when the base differs from the last one reported this way, at most 8 times between successful loads |
| `RowSet` | activity high | Row time, mode, file name and busy policy set, and the row enabled |
| `RowEnabledSet` | activity high | Row enabled flag set |
| `SeqEnabledSet` | activity high | Rows holding a sequence file name enabled or disabled, with the count |
| `CmdRejected` | warning high | Command failed, with its reason (§5.1) |
| `TableDumped` | activity high | Table data product sent |
| `TableDumpTruncated` | warning low | The container held fewer than all rows; the rows that fit were sent. `TableDumped` is not emitted |
| `TableDumpFailed` | warning high | No buffer granted for the data product; the command fails |

## 6. Example Uses

```mermaid
sequenceDiagram
    participant RG as Rate group
    participant S as SeqScheduler
    participant Q as Sequencer
    RG->>S: run (first tick)
    S->>S: load table file
    RG->>S: run (row 0 due)
    S->>Q: seqRunOut(row 0 file)
    RG->>S: run (row 1 due, WAIT_FOR_RUNNING, row 0 running)
    Note over S: row 1 waits
    Q->>S: seqDoneIn(OK or error)
    RG->>S: run
    S->>Q: seqRunOut(row 1 file)
    RG->>S: run (row 2 due, CANCEL_RUNNING, row 1 running)
    S->>Q: seqCancelOut
    Note over S: Cancelling, row 2 waits
    Q->>S: seqDoneIn(row 1 cancelled)
    RG->>S: run
    S->>Q: seqRunOut(row 2 file)
    RG->>S: run (row 3 due, SKIP_WHEN_RUNNING, row 2 running)
    Note over S: row 3 SKIPPED, RowSkippedBusy
    RG->>S: run (row 4 due, WAIT_FOR_RUNNING, row 2 running)
    Note over S: row 4 waits
    RG->>S: run (row 5 due, CANCEL_RUNNING, row 2 running)
    S->>Q: seqCancelOut
    Note over S: row 4 SKIPPED, RowSkippedByCancel
    Note over S: Cancelling, row 5 waits
    Q->>S: seqDoneIn(row 2 cancelled)
    RG->>S: run
    S->>Q: seqRunOut(row 5 file)
```

Start-up sequence: a `START_RELATIVE` row with time 0 runs on the first tick; a delay gives time to
be established first. Waiting for a time base: a `TIME_BASE_RELATIVE` row runs its delay after that
base is first reported.

## 7. Idiosyncrasies

| Behaviour | Owner |
|---|---|
| A sequence that is never reported complete holds every waiting row until restart; there is no time-out on the sequence. `RunningRow`, `RowsWaiting` and `RowWaiting` show the hold. With `MAX_WAIT_SEC` above zero each waiting `WAIT_FOR_RUNNING` row is `SKIPPED` with `RowWaitExceeded` once it is that long past due; nothing is run until the sequence is reported complete or the software restarts | Operator |
| A row is `EXECUTING` once its sequence is run. A report of `OK` makes it `EXECUTED`; any other report makes it `FAILED` with `SeqFailed`, whether the sequencer refused the run, the sequence failed part-way or it was cancelled, a cancel sent for a `CANCEL_RUNNING` row included: the component cannot tell these apart, and `Svc.CmdSequencer` reports `EXECUTION_ERROR` for all of them. A `FAILED` row is not run again; `SET_ROW` returns it to `PENDING`. `Svc.CmdSequencer` reports a refusal at once, which frees the next row | Sequencer events |
| Row state is not saved. After a restart or a `LOAD_TABLE` every row is `PENDING` and is evaluated again: a row whose time passed more than `LATE_TOLERANCE_SEC` ago becomes `SKIPPED` with no event, also one that had been `EXECUTED` or `FAILED`; a relative row counts again from the first tick, so a start-up row runs at every start | Operator |
| A restart or a `LOAD_TABLE` within `LATE_TOLERANCE_SEC` after a row's due time runs that row a second time. If its first sequence is still running, the row follows its busy policy against it: a `CANCEL_RUNNING` row cancels its own first run. `LATE_TOLERANCE_SEC` must be shorter than the restart time, or a row whose sequence restarts the system is run again at each start | Operator |
| A `CANCEL_RUNNING` row that is disabled, set again, emptied by `CLEAR_TABLE` or replaced by a load after its cancel was sent leaves the sequence cancelled and the rows ahead of it skipped, with nothing run in their place | Operator |
| A component disabled by `SET_ENABLED` is enabled again after a restart | Operator |
| A file name given by command (`SET_ROW`, `SET_SEQ_ENABLED`, `VALIDATE_TABLE`) is cut to `FW_CMD_STRING_MAX_SIZE` characters (40 by default) by the framework; a table file carries names of up to `FileNameStringSize` characters | Operator |
| A single row cannot be emptied by command: `CLEAR_TABLE` empties all rows, a load empties the rows its file does not hold, and `SET_ROW_ENABLED` disables one row | Operator |
| The first tick handled after a load emits no `RowSkippedDisabled` and no `RowLate`, however many rows it skips; `RowsSkipped` gives the count. A row that comes due on that very tick and is found late is skipped without its warning | Operator |
| A due `CANCEL_RUNNING` row skips every due row ahead of it even when no sequence is running: of a `WAIT_FOR_RUNNING` row and a later `CANCEL_RUNNING` row found due on one tick, only the second is run | Table author |
| One cancel is sent for a running sequence. A second `CANCEL_RUNNING` row that comes due while the cancel is pending skips the first and sends none | Table author |
| A waiting row returned to `PENDING` by `LOAD_TABLE` is evaluated again as a row that has just come due: past `LATE_TOLERANCE_SEC` it is skipped, otherwise its busy policy applies again. A waiting row at a component disable is `SKIPPED` for good | Operator |
| A row coming due during a load, save, validation or data product that takes longer than `LATE_TOLERANCE_SEC` is skipped with `RowLate`: an `ABSOLUTE` row by system time, a relative row by the ticks counted meanwhile | Operator (`LATE_TOLERANCE_SEC`) |
| Commands or a completion report that fill the queue while the component thread is held up, for example by a long load, save, validation or data product, raise the framework's queue-full assertion; they are not answered `BUSY` | Operator (command pacing), Integrator (queue size) |
| A load or validation reads the file twice, once to hash it and once to deserialize every row, also the rows beyond the table of an over-long file: a file of up to 65535 rows of at most 262 bytes, about 17.2 MB, through one 262-byte buffer. The hash pass reads the file once; the row pass reads up to 262 bytes for each row, whatever the row's size, so that at most about 34.3 MB are read in all. The component thread handles nothing else for that time; the queue must hold the ticks, commands and completion reports that arrive in it, or the file be kept to the table size. The hash pass is not bounded by the row count: a file larger than 65535 rows could fill is hashed in whole before the load fails | Integrator (queue size, table file size) |
| A table file of the earlier format (version 1) is not converted: it fails with `VERSION`. At start-up that leaves an empty table (REQ-SeqScheduler-003), and a `SAVE_TABLE` then writes that table over the old file | Operator: write the file again with the script before the software is updated |
| The checksum is checked before the version and the rows, so a file damaged in transfer fails with `CHECKSUM` whatever the damage; `SIZE` and `ROW_CONTENT` on a file longer than six bytes mean the file was built wrong, not damaged | Operator |
| The table script needs the JSON dictionary of the deployment the file is for, and `fprime-gds` to read it. A file built with the dictionary of a deployment whose `FileNameStringSize`, `FwSizeStoreType` or time types differ is a different file. The file does not say which sizes it was built with: the version stays 2 whatever they are, and such a file is refused only in so far as its rows then fail to deserialize or to end at the checksum (`ROW_CONTENT`, `SIZE`); the component does not identify it as such | Table author |
| The lock is held by a load only to exchange the table with the load copy and clear the due flags, by `CLEAR_TABLE` to empty the rows and clear the due flags (one pass over the rows each), by `SET_ENABLED` to write the flag and, at a disable, clear the due flags, and by a rebuild of the upcoming order only to switch sets. `CLEAR_TABLE`, like a load, first makes an emptied set the one read. A query holds it for at most one step per row, i + 1 steps when no row changed since the last tick or table command | Integrator (callers of `queryIn`) |
| One tick emits at most: one `TimeBaseNotRecorded`, the load events of a first tick, four per-row skip events, one `RowSkipsNotReported`, one `SeqCancelled`, one `SeqRun` and four `RowWaiting`. A completion report emits at most `SeqCompleted` and `SeqFailed`. A `VALIDATE_TABLE` command emits at most six events: `TableValidationRowsOver`, four `TableValidationSeqFileNotOpened`, `TableValidationSeqFilesNotReported`, and none other; or one `TableValidationFailed`; or one `TableValidated`. A `SET_ENABLED` command emits at most four `RowSkippedDisabled`, one `RowSkipsNotReported` and `EnabledSet`. The events of the sequencer and command dispatcher for the commands of a sequence that runs on the same tick are not part of this bound and share the event queue | Integrator (event queue size) |
| At most four skipped rows of one tick or disable command get an event of their own; `RowSkipsNotReported` gives the number of the others, and the row states in the table data product name them. A tick skips in the order of its steps (§3.6.1): rows skipped for exceeding `MAX_WAIT_SEC`, as disabled or as late may together take the first two of the four events, rows skipped by a cancel may bring the count to three, and rows skipped as busy to four, so that each kind of skip on one tick is reported by at least one event. A disable command may use all four | Operator |
| Rows skipped on the first tick handled after a load get no event and are not counted in `RowSkipsNotReported` either; `RowsSkipped` gives their number | Operator |
| From the moment a load exchanges the table until the upcoming order of the new table is built, one pass over the rows later on the component thread, a query reports no upcoming row | Integrator (callers of `queryIn`) |
| `Svc.FpySequencer` does not report a run it refuses while busy; such a refusal holds waiting rows until restart, or skips each `WAIT_FOR_RUNNING` row once it exceeds `MAX_WAIT_SEC` when that is set | Deployment (sequencer choice) |
| `SET_ROW` always enables the row. A row that must stay disabled is disabled by `SET_ROW_ENABLED` after it; a row set with a time already due may be run on a tick handled between the two commands. Set such a row with a time not yet due, or while the component is disabled, where a due row is skipped and not run | Operator |
| `SAVE_TABLE` on a table of empty rows, after `CLEAR_TABLE`, after a missing start-up file or after a failed start-up load, replaces the table file with a file of zero rows and is not rejected; after a failed start-up load it thus replaces the file that failed. `TableSaved` gives the number of rows written | Operator |
| A row whose sequence file does not exist when it comes due is run: the sequencer refuses the file and reports the run complete with an error, the row becomes `FAILED`, and `SeqCompleted` and `SeqFailed` carry the sequencer's response. `LOAD_TABLE` does not look for sequence files; `VALIDATE_TABLE` does | Operator |
| `VALIDATE_TABLE` shows that the sequence files could be opened at the time of the command, by the scheduler; it does not show that a file is a valid sequence or that it will still be there when its row comes due. A name that opens for reading passes, a directory included where the operating system opens one | Operator |
| A row is treated as disabled by a component disable on the ticks handled while the component is disabled. A row whose time passes while disabled with no tick handled before the enable (the enable follows the disable within one tick period, or the component thread was held meanwhile, as by a long `VALIDATE_TABLE`) is judged on the first tick after the enable as an enabled row: it is run if within `LATE_TOLERANCE_SEC` | Operator |
| `VALIDATE_TABLE` reads the whole file as a load does, and opens one sequence file per row that is not empty, the same file once for each row that names it; the sequence files are opened without the component lock. The component thread handles nothing else for that time, no tick included: a row that comes due meanwhile is handled late and may be skipped with `RowLate`. Raise `LATE_TOLERANCE_SEC` above the validation time around a validation of a large table; disabling the component is no substitute: every row that comes due while it is disabled is `SKIPPED` for good | Operator, Integrator (queue size, table file size) |
| `VALIDATE_TABLE` with an empty `fileName` checks the file `TABLE_FILE` names when the command is handled, as `LOAD_TABLE` does. A file name given in a command is cut to the length of a command string argument; a longer path is validated through `TABLE_FILE`. `TableValidated`, `TableValidationFailed` and `TableValidationRowsOver` give the name that was checked; a validation that fails only on sequence files emits no event with the table file name | Operator |
| The sequencer attached to a scheduler must be used by that scheduler alone. "A sequence is running" is the scheduler's record of its own last run, not the state of the sequencer, and the run and completion ports carry nothing that names the caller (every sequencer reports opcode 0 and command sequence 0). A sequence started on that sequencer by other means, for example its `CS_RUN` command, has the two consequences of the next two rows; a cancel sent to the sequencer by other means ends the running row as `FAILED` | Deployment (give other users their own sequencer) |
| Foreign use, a row comes due while the foreign sequence runs: the scheduler holds no sequence of its own, so the busy policy is not consulted and the row is run. `Svc.CmdSequencer` refuses the run and reports `EXECUTION_ERROR`, not `BUSY`. Signs on the ground: the sequencer's warning that it is busy (`CS_InvalidMode` for `Svc.CmdSequencer`), then `SeqCompleted` with `EXECUTION_ERROR` and `SeqFailed` for the row. The row is `FAILED`; it did not run and is not run again | Deployment (give other users their own sequencer) |
| Foreign use, the foreign sequence is reported complete: the report is taken as the scheduler's own. With no row running it raises `SeqDoneUnexpected` and changes nothing. With a row running it ends that row early: `SeqCompleted` for the row while its sequence still runs, the row `EXECUTED` or `FAILED` by the foreign response, and the next due row run into the busy sequencer, where it is refused as in the row above. The row's own completion report then raises `SeqDoneUnexpected` or ends the next row early in turn | Deployment (give other users their own sequencer) |
| Foreign use with `Svc.FpySequencer`: it refuses a run while a sequence runs with its `InvalidSeqRunCall` warning and reports nothing. A row that comes due while a foreign sequence runs is run and refused, and stays `EXECUTING` until the foreign sequence is reported complete; that report is taken as the row's own, and the row becomes `EXECUTED` or `FAILED` by the foreign response without having run. Signs on the ground: `SeqRun` for the row with `InvalidSeqRunCall` from the sequencer, then `SeqCompleted` when the foreign sequence ends. A foreign sequence reported complete while a row's own sequence runs ends that row early, as in the row above | Deployment (give other users their own sequencer) |
| The component has no command or port that returns a free row or the index of the row holding a given sequence: `queryIn` returns time due and file name, `SET_ROW` takes the index, and the table itself is read through `DUMP_TABLE`, a data product that must be downlinked. The ground keeps its own copy of the table and of the indices it has set | Operator (ground keeps the table) |
| `RowWaiting` names the row whose sequence is running when the event is emitted: on the tick the wait begins, or a later tick for a row beyond the four of one tick. When that sequence is reported complete and a row ahead of the waiting row is run, the row waits on with no further event; `SeqRun` names what runs now. The running row is the index the sequence was run from: after a `SET_ROW` or load of that row it may hold another sequence, or be the waiting row itself | Operator |
| `lateMs` of `SeqRun` and the limit of `MAX_WAIT_SEC` are measured on the tick count from the tick that found the row due (§3.5.2), not as event time less row time: after a change of system time while an `ABSOLUTE` row waits the two differ. A row over `MAX_WAIT_SEC` is skipped also on the tick after the completion report, when the sequencer is free | Operator |
| `LastExecutedRow` is also written for a row that became `FAILED`; `RowsExecuted` counts `EXECUTED` rows only | Operator |
| A time base first reported after `SeqSchedulerTimeBases` others is not recorded; rows relative to it stay `PENDING` (`TimeBaseNotRecorded`) | Deployment (`SeqSchedulerTimeBases`) |
| A relative row's time due in a query is fixed when its origin is recorded, in the time base of that tick. After a change of system time or of time base it names a time at which the row is not run; the row runs by tick count. It is up to one tick period before the run | Query caller |
| Rows are ordered by when they came due on the tick count. An `ABSOLUTE` row and a relative row due within the same tick are ordered by the `ABSOLUTE` row's time within that tick; the relative row is due at the tick itself. After a change of system time the order of a query is not the order of the times due it returns | Table author, Query caller |
| After a failed start-up load the table is empty and can be filled by command; `SAVE_TABLE` then replaces the file that failed to load, also when the table is still empty. After a failed load command the table in memory is still the one loaded before, and `SAVE_TABLE` writes it to the file `TABLE_FILE` now names | Operator |
| When the first tick reports no established time (`TB_NONE`), a `START_RELATIVE` row's time due is its delay in `TB_NONE` | Query caller |
| File names in events are cut at `FW_LOG_STRING_MAX_SIZE` | Deployment |
| A command naming an unknown time mode, busy policy or time base, or an overlong file name, fails argument decoding in the generated command handler and is answered with a format error; no `CmdRejected` is emitted | Generated code |

### 7.1. Changes from the design qualified on 2026-12-02

A user of the earlier design changes the following:

| Change | Effect on a user |
|---|---|
| `SET_ROW` enables the row | A stored command sequence that sets a row meant to stay disabled must send `SET_ROW_ENABLED(row, DISABLED)` after it |
| `CmdRejection.TABLE_EMPTY` is removed; `SAVE_TABLE` of a table of empty rows succeeds | A procedure that relied on the rejection to protect the table file |
| `TableSaved` gains `rows` | Ground displays of the event |
| New commands `CLEAR_TABLE`, `VALIDATE_TABLE`; new events `TableCleared`, `TableValidated`, `TableValidationFailed`, `TableValidationRowsOver`, `TableValidationSeqFileNotOpened`, `TableValidationSeqFilesNotReported` | The dictionary. The new commands take the opcodes after those of the parameter commands (offsets 0x0C and 0x0D) and the new events the identifiers after the existing ones, so no opcode, event or channel identifier of the earlier design changes |

### 7.2. Changes from the design qualified on 2026-12-05

| Change | Effect on a user |
|---|---|
| The table file is the serialized `TableFileHeader` and `Row` of the model: file version 2, file names length-prefixed instead of fixed 241-byte fields, `enabled` an `Fw.Enabled` value, `busyPolicy` after the name | Every table file is written again with the script. A 16-row file with 20-character names goes from 4087 to 679 bytes |
| `seq_schedule_table.py` takes `--dictionary` and no longer `--file-name-size` | Scripts that call it |
| Struct `Row` no longer has `state`; `RowRecord` holds the new struct `RowStatus` (`row`, `state`) | Ground tools that read the data product by member name; the record's bytes are unchanged |
| A file cut short fails with `CHECKSUM`, where it failed with `SIZE` | Procedures that expect the reason |
| The checksum is checked before the version | A damaged file fails with `CHECKSUM` also when the damage is in its first byte |
| `SAVE_TABLE` ending the file at the last row that is not empty is now a requirement (REQ-SeqScheduler-072) | None; the behaviour is that of the qualified design |
| The rows of an over-long file beyond the table are checked | A file that loaded with a bad row beyond the table now fails |
| The file-local byte-order helpers and the hand-written row encoder and decoder are removed | None |
| The `enabled` argument of `SET_ROW_ENABLED`, `SET_SEQ_ENABLED` and `SET_ENABLED`, of `RowEnabledSet`, `SeqEnabledSet` and `EnabledSet`, and the channel `Enabled` are `Fw.Enabled` instead of bool | Commands take `ENABLED` or `DISABLED`, and ground displays show them. A stored command sequence compiled with the earlier dictionary holds 0xFF for true, which the command now refuses: such sequences are compiled again |
| The default of `LATE_TOLERANCE_SEC` is 2 instead of 1 (§3.5.1) | A row found between 1 and 2 s past due is run where it was skipped. A deployment that keeps its own stored value of 1 keeps the earlier behaviour and should raise it |

No command, event, channel or parameter identifier changes; `LoadFailure` keeps its members.

### 7.3. Changes from the design qualified on 2026-12-17

| Change | Effect on a user |
|---|---|
| `RowState` gains `FAILED` (4). A row whose sequence is reported complete with a response other than `OK` is `FAILED`, where it was `EXECUTED`; new event `SeqFailed` (warning low) gives the row and the response | Ground tools that read the row state of the data product. A cancelled row, a refused run and a sequence that failed are now `FAILED` and raise a warning; they are counted in the new channel `RowsFailed`, no longer in `RowsExecuted` |
| New event `RowWaiting` (activity high) when a `WAIT_FOR_RUNNING` row begins to wait | One more event for each waiting row, at most four per tick |
| New parameter `MAX_WAIT_SEC`, default 0 (no limit), for `WAIT_FOR_RUNNING` rows; new event `RowWaitExceeded` (warning low) | None while the parameter is 0 |
| `SeqRun` gains `lateMs` | Ground displays of the event |

The new parameter commands take the opcodes after `VALIDATE_TABLE`, the new events and the new channel the
identifiers after the existing ones, and the new parameter the identifier after `LATE_TOLERANCE_SEC`, so no
opcode, event, channel or parameter identifier of the earlier design changes. The table file does not
change: it holds no row state.

## 8. Tests

### 8.1 Unit-test list

| Test | Description | Requirements |
|---|---|---|
| `StartupLoad` | The table file named by `TABLE_FILE` is loaded by the first tick before a row is evaluated, or by the first command before it is handled; the file is read once, also when that command is `LOAD_TABLE`. | REQ-SeqScheduler-001 |
| `RowFields` | Every row field survives a load, save and reload unchanged, for each configured row count tried. | REQ-SeqScheduler-002, REQ-SeqScheduler-004 |
| `TableFileForm` | The bytes `SAVE_TABLE` writes equal the header and rows serialized by the generated serializers of `TableFileHeader` and `Row`, then the digest: the file's length is 3 + the sum of the rows' serialized sizes + the digest length, a row with a name of k characters takes 22 + k bytes, a name of `FileNameStringSize` characters is held whole, and no row state is in the file. A file written by the test with the same serializers loads the same table. | REQ-SeqScheduler-070, REQ-SeqScheduler-032, REQ-SeqScheduler-023 |
| `LoadBadRowBytes` | With a valid checksum, a load and a `VALIDATE_TABLE` each fail with `ROW_CONTENT`, and the table is unchanged, for a row with: a name length of `FileNameStringSize` + 1 with its characters present; a name length greater than the bytes left; a time base of 4, which is no member of `TimeBase`; a mode and a busy policy one above their last members; an enabled byte of 0x02, one above the last member of `Fw.Enabled`, and one of 0xFF, the true of a bool; a NUL character inside the name; a last row ending past the start of the checksum. The same row with the fault removed loads. | REQ-SeqScheduler-071, REQ-SeqScheduler-003, REQ-SeqScheduler-065 |
| `LoadRowsNotEndingAtChecksum` | With a valid checksum, a file whose header counts one row more than it holds, and a file with one byte after its last row, each fail with `SIZE` on load and validate; a file shorter than header and checksum by one byte fails with `SIZE`; a valid file cut by one byte and one with a byte appended fail with `CHECKSUM`; a file whose last row could be read to its end only with bytes of the checksum fails with `ROW_CONTENT`. | REQ-SeqScheduler-003, REQ-SeqScheduler-065 |
| `LoadOldVersionFile` | A file of the earlier format (version 1) and one of version 3, each with a valid checksum, fail with `VERSION`; a version 2 file whose version byte is changed and whose checksum is not computed again fails with `CHECKSUM`. | REQ-SeqScheduler-003 |
| `Configure` | The table has the row count given to `configure`, and returns its memory on `cleanup`; `configure` asserts on each argument out of range and on a second call. | REQ-SeqScheduler-004 |
| `ConfigureAllocation` | `configure` takes one allocation from the given allocator, `cleanup` returns it once, and a short allocation asserts. | REQ-SeqScheduler-004 |
| `DefaultTableFile` | The default name is used when `TABLE_FILE` is not set or empty, and `TABLE_FILE` when it is set, for load and save. | REQ-SeqScheduler-001, REQ-SeqScheduler-032 |
| `ShortTableFile` | A file of zero rows, some rows and every row loads; the rows it does not hold are empty and never come due. A file of zero rows replaces a filled table with an empty one. A file of zero bytes fails with `SIZE`. | REQ-SeqScheduler-051, REQ-SeqScheduler-054, REQ-SeqScheduler-003 |
| `LongTableFile` | A file with more rows than the table loads the rows that fit with `WARNING_LO`; the same file with an unknown mode in a row beyond the table fails with `ROW_CONTENT`. | REQ-SeqScheduler-052, REQ-SeqScheduler-071 |
| `MissingTableFile` | A missing file at the start-up load, by the first tick or by a first `LOAD_TABLE`, gives an empty table with `WARNING_LO`, which can be edited; on a later `LOAD_TABLE` it is a load failure. | REQ-SeqScheduler-053, REQ-SeqScheduler-003 |
| `LoadFailures` | Each load-failure reason, with each `ROW_CONTENT` condition of §4.2, warns once; at start-up it leaves an empty table. | REQ-SeqScheduler-003 |
| `SetRowAfterFailedLoad` | After a failed start-up load a row set by command is `PENDING`, runs when due, and can be saved. | REQ-SeqScheduler-003 |
| `CommandedLoad` | A load command replaces the table, discarding unsaved edits. | REQ-SeqScheduler-005 |
| `LoadKeepsOrigins` | A relative row comes due on the same tick whether or not a load command comes first. | REQ-SeqScheduler-047 |
| `AbsoluteDue` | An `ABSOLUTE` row is run when due, is `EXECUTING` until the completion report of `OK` and `EXECUTED` after it, with run and completion events and no `SeqFailed`; `SeqRun` gives the milliseconds the row was found past due, zero for a row found at its time. | REQ-SeqScheduler-006, REQ-SeqScheduler-012, REQ-SeqScheduler-020, REQ-SeqScheduler-040, REQ-SeqScheduler-077, REQ-SeqScheduler-078 |
| `AbsoluteOtherBase` | An `ABSOLUTE` row stays `PENDING` while system time has another base. | REQ-SeqScheduler-007 |
| `StartRelativeDue` | A `START_RELATIVE` row is due its delay after the first tick. | REQ-SeqScheduler-008, REQ-SeqScheduler-010 |
| `TimeBaseRelativeDue` | A `TIME_BASE_RELATIVE` row is due its delay after its base's first tick, also when the base goes and returns. | REQ-SeqScheduler-009, REQ-SeqScheduler-010, REQ-SeqScheduler-011 |
| `TickRounding` | Relative delays round up to whole ticks and ignore system-time jumps. | REQ-SeqScheduler-010 |
| `TicksWhileBusy` | Ticks arriving while one is queued or being handled queue no second message and are all counted by the next handled tick. | REQ-SeqScheduler-010 |
| `FirstTickStandsForSeveral` | A first handled tick that stands for several is recorded as tick 1 with its time moved back, and a `START_RELATIVE` row comes due from that tick. | REQ-SeqScheduler-010 |
| `DisableThenEnableSkipsWaiting` | A waiting row is `SKIPPED` by the disable command itself and is not run when the component is enabled again before the next tick. | REQ-SeqScheduler-058 |
| `LoadBeforeFirstTick` | A load command handled before the first tick leaves the first tick as tick 1 and relative rows due on the same ticks. | REQ-SeqScheduler-008, REQ-SeqScheduler-010 |
| `TimeBaseRecordFull` | A base beyond `SeqSchedulerTimeBases` warns once while it stays the base that found the record full, and its rows stay `PENDING`. | REQ-SeqScheduler-009 |
| `TimeBaseWarningThrottle` | `TimeBaseNotRecorded` is emitted at most 8 times until a successful load clears the throttle. White box: the test overwrites recorded bases, because the default `TimeBase` enumeration leaves only one base unrecorded. | REQ-SeqScheduler-009 |
| `WaitForRunning` | A `WAIT_FOR_RUNNING` row waits for the running sequence and runs after either completion status. | REQ-SeqScheduler-013, REQ-SeqScheduler-014 |
| `CancelRunning` | A `CANCEL_RUNNING` row sends one cancel, none while one is pending, and runs once the cancelled sequence is reported complete. | REQ-SeqScheduler-013, REQ-SeqScheduler-015 |
| `SkipWhenRunning` | A `SKIP_WHEN_RUNNING` row due while a sequence runs is `SKIPPED` with `WARNING_LO`; with none running it is run. | REQ-SeqScheduler-013, REQ-SeqScheduler-016, REQ-SeqScheduler-012 |
| `SameTickOrder` | Rows found due on one tick are handled in the order they came due, then index, an `ABSOLUTE` and a relative row included. | REQ-SeqScheduler-017 |
| `DueOrderEarlyTicks` | An `ABSOLUTE` row found past its time, within the tolerance, on tick 1 is handled ahead of a row that comes due on that tick: its place in the order is below zero. | REQ-SeqScheduler-017 |
| `WaitingOrder` | Several waiting rows run one per completion report, in the order they came due, then index, whichever tick each was found on. | REQ-SeqScheduler-045, REQ-SeqScheduler-017 |
| `WaitingNotLate` | With `MAX_WAIT_SEC` at its default of zero, and with the parameter not valid, a row that waits beyond the late tolerance, for 1000 ticks, still runs, with no `RowWaitExceeded`. | REQ-SeqScheduler-014, REQ-SeqScheduler-021, REQ-SeqScheduler-076 |
| `NoCompletion` | With no completion report, waiting rows stay waiting for any number of ticks; a load during the run frees no row before the completion report. | REQ-SeqScheduler-014, REQ-SeqScheduler-030 |
| `WaitEndedRejudged` | A waiting row returned to `PENDING` by a load is judged again: a late row is skipped, others follow their busy policy again. | REQ-SeqScheduler-021, REQ-SeqScheduler-013 |
| `CancelSameTick` | A `CANCEL_RUNNING` row found due on the same tick as an earlier row, with no sequence running, skips that row and is run; no cancel is sent. | REQ-SeqScheduler-060, REQ-SeqScheduler-015, REQ-SeqScheduler-017 |
| `SecondCancelWaits` | A second `CANCEL_RUNNING` row due while a cancel is pending skips the first, sends no cancel, and runs on the completion report. | REQ-SeqScheduler-060, REQ-SeqScheduler-015 |
| `CancelSkipsAhead` | A due `CANCEL_RUNNING` row cancels the running sequence and skips every due row ahead of it, waiting or newly due, with `WARNING_LO`. | REQ-SeqScheduler-060, REQ-SeqScheduler-015, REQ-SeqScheduler-014 |
| `CancelLastOfSeveralDue` | Several rows wait and a `CANCEL_RUNNING` row comes due after all of them: every waiting row is skipped, one cancel is sent, and the cancel row runs on the completion report. | REQ-SeqScheduler-060, REQ-SeqScheduler-015, REQ-SeqScheduler-017 |
| `CancelBetweenDue` | A `CANCEL_RUNNING` row due between other due rows: the rows ahead of it are skipped, the cancel row runs first, and the rows after it run after it in order, one per completion report, whether they came due before or after the cancel was sent. | REQ-SeqScheduler-060, REQ-SeqScheduler-015, REQ-SeqScheduler-045, REQ-SeqScheduler-017 |
| `TwoCancelsDue` | Two `CANCEL_RUNNING` rows among several due rows: every row ahead of the later one, the earlier cancel row and the rows between them included, is skipped; one cancel is sent. | REQ-SeqScheduler-060, REQ-SeqScheduler-015 |
| `FailedLoadKeepsTable` | A failed load command leaves the rows, their states, the due rows and the row counts as they were, for failures found before any row is read (`CHECKSUM`, `VERSION`) and for failures found after rows were read into the load copy (`ROW_CONTENT`, `SIZE`); a row due afterwards is run. | REQ-SeqScheduler-003 |
| `UnsolicitedDone` | A completion with no sequence running raises `WARNING_LO` and changes nothing. | REQ-SeqScheduler-018 |
| `RunRefused` | A run reported complete with `EXECUTION_ERROR` leaves the row `FAILED`, not `EXECUTED`, with `SeqCompleted` and then `SeqFailed` carrying the row and `EXECUTION_ERROR`, and that report frees later rows. | REQ-SeqScheduler-014, REQ-SeqScheduler-073 |
| `ExecutingReplaced` | A load or a `SET_ROW` on the `EXECUTING` row leaves its sequence running; the completion report does not change the replaced row. | REQ-SeqScheduler-020, REQ-SeqScheduler-028, REQ-SeqScheduler-030 |
| `LateRow` | A row found over the tolerance past due, `ABSOLUTE` by system time or relative by ticks, is `SKIPPED` with `WARNING_LO`, and with no event on the first tick handled after a load. | REQ-SeqScheduler-021, REQ-SeqScheduler-056 |
| `ToleranceFloor` | A tolerance below the tick period acts as one tick period. | REQ-SeqScheduler-044 |
| `DisabledRowSkipped` | A disabled row reaching its time is `SKIPPED` with `ACTIVITY_LO`, and with no event on the first tick handled after a load. | REQ-SeqScheduler-022, REQ-SeqScheduler-056 |
| `ComponentDisabled` | While the component is disabled no row is run or upcoming, due rows are `SKIPPED`, and rows whose time passes are `SKIPPED`; the running sequence is unaffected; enabling restores dispatch. Every row's enabled flag reads the same before the disable, while disabled and after the enable. | REQ-SeqScheduler-058 |
| `ReportActiveRow` | The command reports the next-due row's index, time due and file name, and `NoActiveRow` when none is upcoming. | REQ-SeqScheduler-057 |
| `LoadedRowStates` | Every loaded row starts `PENDING`, whatever its state when saved; a past row, one that had been `EXECUTED` included, is `SKIPPED` on the next tick with no event. | REQ-SeqScheduler-023, REQ-SeqScheduler-056 |
| `ReloadWithinTolerance` | A load within `LATE_TOLERANCE_SEC` after a row's due time runs the row again; when its first sequence is still running the row follows its busy policy against it, a `CANCEL_RUNNING` row cancelling its own first run. | REQ-SeqScheduler-023, REQ-SeqScheduler-021, REQ-SeqScheduler-015 |
| `EnableByIndex` | A row is enabled and disabled by index without changing its state. | REQ-SeqScheduler-025, REQ-SeqScheduler-029 |
| `EnableByName` | Every row naming a file is enabled or disabled by one command, states unchanged. | REQ-SeqScheduler-026, REQ-SeqScheduler-029 |
| `SetRow` | One command sets time, mode, file name and busy policy, enables the row whether it was enabled, disabled or empty, and returns the row to `PENDING`. | REQ-SeqScheduler-027, REQ-SeqScheduler-028 |
| `SetWaitingRow` | Setting or disabling a waiting row removes it from the due rows. | REQ-SeqScheduler-028, REQ-SeqScheduler-022 |
| `EditsDuringSequence` | No edit or load changes the running sequence or its completion handling. | REQ-SeqScheduler-030 |
| `SaveTable` | Edits reach the file only on save; the file holds no row state and ends at the last non-empty row; `TableSaved` gives the number of rows written; the component enable is not saved. | REQ-SeqScheduler-031, REQ-SeqScheduler-032, REQ-SeqScheduler-072 |
| `SaveEmptyTable` | A table whose rows are all empty, after `CLEAR_TABLE`, after a missing start-up file and after a failed start-up load, is saved as a file of zero rows with `TableSaved` giving zero rows, and that file loads an empty table. | REQ-SeqScheduler-032, REQ-SeqScheduler-051 |
| `ClearTable` | `CLEAR_TABLE` empties every row and the due rows, for rows in each state, and `TableCleared` gives the number that were not empty; no row comes due afterwards; the table file is byte for byte as before; a row set afterwards runs when due; relative origins are kept. | REQ-SeqScheduler-063, REQ-SeqScheduler-054, REQ-SeqScheduler-031 |
| `ClearDuringSequence` | `CLEAR_TABLE` while a sequence is running and rows wait sends no cancel; the completion is reported by `SeqCompleted`, sets no row state and frees the component; no waiting row is run. | REQ-SeqScheduler-063, REQ-SeqScheduler-030 |
| `ValidateGoodFile` | `VALIDATE_TABLE` on a valid file whose sequence files exist succeeds with `TableValidated`, for the file named in the command and, with an empty name, for the file a load would read; a file of zero rows is valid. | REQ-SeqScheduler-068, REQ-SeqScheduler-064 |
| `ValidateTouchesNothing` | After a `VALIDATE_TABLE` of each outcome the table fields, row states, enabled flags, due rows, upcoming order, load state, telemetry counts, the file validated and the table file are as before, also while a row waits and a sequence runs. As first command it is preceded by the start-up load. | REQ-SeqScheduler-064, REQ-SeqScheduler-001 |
| `ValidateCorruptFile` | `VALIDATE_TABLE` fails with `TableValidationFailed` and the reason for each load-failure reason of §4.2, a missing file and a file of zero bytes included, and emits nothing else. | REQ-SeqScheduler-065 |
| `ValidateRowsOver` | `VALIDATE_TABLE` on a file with one row more than the table fails with `TableValidationRowsOver` and both counts; a file with exactly as many rows passes. | REQ-SeqScheduler-066, REQ-SeqScheduler-068 |
| `ValidateSeqFileNotOpened` | `VALIDATE_TABLE` fails with `TableValidationSeqFileNotOpened` naming the row, the file and the status for each row, enabled or disabled, whose sequence file is absent, up to four, and `TableValidationSeqFilesNotReported` with the rest: with four such rows four events and no count, with five four events and a count of one. Empty rows and rows beyond the table are not checked; an over-long file with an absent sequence file reports both faults. A sequence file that exists without read permission is reported with its status (skipped when the tests run as root). | REQ-SeqScheduler-067, REQ-SeqScheduler-066 |
| `ValidateDelaysTicks` | Ticks counted while a `VALIDATE_TABLE` is handled are handled after it: a row that came due meanwhile within `LATE_TOLERANCE_SEC` is run, one beyond it is `SKIPPED` with `RowLate`. | REQ-SeqScheduler-064, REQ-SeqScheduler-021, REQ-SeqScheduler-010 |
| `LoadNotionalSeqFiles` | A table file whose rows name sequence files that do not exist loads, at the start-up load and on `LOAD_TABLE`, with `TableLoaded` and no warning, while `VALIDATE_TABLE` of the same file fails with `TableValidationSeqFileNotOpened`; such a row is run when due and becomes `FAILED` on the sequencer's error report. | REQ-SeqScheduler-069, REQ-SeqScheduler-067, REQ-SeqScheduler-073 |
| `SaveFailures` | A save that cannot open or rename its file fails, warns with the reason, and leaves no temporary file after a failed rename. | REQ-SeqScheduler-033 |
| `SaveWriteFailureKeepsFile` | A save whose write fails warns with `WRITE`, leaves the old file byte for byte and removes its temporary file. Runs only where `/dev/full` exists (skipped on macOS). | REQ-SeqScheduler-033 |
| `ArgumentErrors` | Each argument error of §5.1, enabling an empty-named row included, fails with `WARNING_HI`, table unchanged. | REQ-SeqScheduler-034 |
| `DumpTable` | The data product holds one record per row, in index order, with each row's state, each of the five states read at least once. | REQ-SeqScheduler-019, REQ-SeqScheduler-035, REQ-SeqScheduler-059 |
| `DumpTruncated` | A container that fills before the last row is sent with the rows that fit and `WARNING_LO`. | REQ-SeqScheduler-059 |
| `DumpNoBuffer` | A refused product buffer fails the command with `WARNING_HI`. | REQ-SeqScheduler-036 |
| `QueryByPosition` | A query with argument i returns the i-th upcoming row's time due and file, ordered by when they will come due, then index. | REQ-SeqScheduler-037, REQ-SeqScheduler-039 |
| `QueryRelative` | A `START_RELATIVE` row's time due is the first tick's system time plus its time, a `TIME_BASE_RELATIVE` row's the time of its base's first tick plus its time; neither moves when system time or the time base changes. | REQ-SeqScheduler-046, REQ-SeqScheduler-061 |
| `QueryLargeTable` | On a full table of 2048 rows every position returns the row the order gives, and the position after the last is invalid. | REQ-SeqScheduler-037, REQ-SeqScheduler-038, REQ-SeqScheduler-039 |
| `QueryAfterEdit` | Each of `SET_ROW`, `SET_ROW_ENABLED`, `SET_SEQ_ENABLED`, `SET_ENABLED`, `CLEAR_TABLE` and a load changes what a query returns without a tick in between. | REQ-SeqScheduler-037, REQ-SeqScheduler-039 |
| `QueryStaleOrder` | A row changed since the order was built is passed over by a query, and a reply of `false` leaves the caller's time as it was. | REQ-SeqScheduler-037, REQ-SeqScheduler-038 |
| `LoadExchange` | Each of three loads in a row replaces the whole table: rows beyond the file are empty, every state is `PENDING`, and a row that was in no earlier order is upcoming. That a load makes an emptied order the one read until the new order is built is verified by inspection: only a query from another thread between the exchange and the rebuild can see it. | REQ-SeqScheduler-005, REQ-SeqScheduler-023, REQ-SeqScheduler-039 |
| `QueryWaitingAfterBaseChange` | A waiting `ABSOLUTE` row stays upcoming, in the query, `NextRow` and `REPORT_ACTIVE_ROW`, after system time changes to another time base, and runs on the completion report. | REQ-SeqScheduler-039 |
| `QueryFromSecondThread` | Queries through the guarded port from a second thread, while the component thread sets rows, ticks, saves and loads, return only rows the test set. | REQ-SeqScheduler-037 |
| `SkipEventsBounded` | One tick or disable command that skips more rows than its event limit emits the per-row events of §7 and one `RowSkipsNotReported` with the rest: three for skips by a cancel row, four at a disable command, two while disabled and two as late; three rows skipped for exceeding `MAX_WAIT_SEC` get two `RowWaitExceeded` and a count of one; four rows skipped as busy get four events and no count; a tick with disabled, cancelled and busy skips reports each kind. | REQ-SeqScheduler-021, REQ-SeqScheduler-022, REQ-SeqScheduler-058, REQ-SeqScheduler-075 |
| `ToleranceParameterInvalid` | A `LATE_TOLERANCE_SEC` that is not valid counts as one tick period. | REQ-SeqScheduler-021 |
| `ToleranceDefault` | With no stored parameter value the tolerance is the default of 2 s: a row found 2 s past due is run, one found 3 s past due is `SKIPPED` with `RowLate`. | REQ-SeqScheduler-021 |
| `QueryNotUpcoming` | Disabled, empty, non-`PENDING`, other-base `ABSOLUTE` and unknown-origin rows are not upcoming. | REQ-SeqScheduler-039 |
| `QueryInvalid` | A query beyond the upcoming rows, on an empty table, or for a `START_RELATIVE` row before the first tick, is invalid. | REQ-SeqScheduler-038, REQ-SeqScheduler-039 |
| `Telemetry` | Every channel of §5.3 reports the value the table implies, `RowsFailed` the number of `FAILED` rows, which `RowsExecuted` does not count; `NextTimeDue` is zero in `TB_NONE` with no upcoming row. | REQ-SeqScheduler-041 |
| `TwoInstances` | Two instances in one test hold separate tables and run separate sequences. | REQ-SeqScheduler-042 |
| `ParamReread` | The table file name is resolved at each load, save and `VALIDATE_TABLE` with an empty file name; `LATE_TOLERANCE_SEC` is read each tick. | REQ-SeqScheduler-001, REQ-SeqScheduler-005, REQ-SeqScheduler-032, REQ-SeqScheduler-064 |
| `FailedByEachResponse` | For each member of `Fw.CmdResponse` other than `OK`, `BUSY` included, a completion report with that response sets the row `FAILED` and emits `SeqFailed`, `WARNING_LO`, with the row and that same response; the row is not run again on later ticks; `SET_ROW` returns it to `PENDING` and it runs when due. A report of `OK` emits no `SeqFailed`. | REQ-SeqScheduler-073, REQ-SeqScheduler-020, REQ-SeqScheduler-028 |
| `FailedRowReplaced` | A non-`OK` report for a row replaced by `SET_ROW`, a load or `CLEAR_TABLE` while its sequence ran emits `SeqFailed` with the row index the sequence was run from and the response, and changes no row's state. | REQ-SeqScheduler-073, REQ-SeqScheduler-030, REQ-SeqScheduler-020 |
| `CancelledRowFailed` | The row whose sequence a `CANCEL_RUNNING` row cancels becomes `FAILED` with `SeqFailed` on the cancel's error report, and the cancel row is then run. | REQ-SeqScheduler-073, REQ-SeqScheduler-015 |
| `RowWaitingEvent` | A `WAIT_FOR_RUNNING` row found due while a sequence runs, and one found due on the tick that runs another row ahead of it, each emit one `RowWaiting`, `ACTIVITY_HI`, with the row and the running row on that tick, and none on later ticks of the same wait, also after the running row has changed; a `SKIP_WHEN_RUNNING` row, a `CANCEL_RUNNING` row, a `WAIT_FOR_RUNNING` row skipped on the tick it is found due and a row that is run on the tick it is found due emit none; a waiting row returned to `PENDING` by a load and found due again while a sequence runs emits it again. | REQ-SeqScheduler-074 |
| `RowWaitingBounded` | Six `WAIT_FOR_RUNNING` rows found due on one tick while a sequence runs emit `RowWaiting` for the four of lowest index on that tick and for the other two on the next, each row once; with ten such rows the third tick reports the last two; when the running sequence is reported complete and another row is run between the first and second tick, the second tick's events give that row as the running row; a row of the six that is disabled before the second tick emits none. | REQ-SeqScheduler-079, REQ-SeqScheduler-074 |
| `MaxWaitSkips` | With `MAX_WAIT_SEC` of 5 and a 1 s tick, a waiting `WAIT_FOR_RUNNING` row still waits on the tick 5 s past its due time and is `SKIPPED` with `RowWaitExceeded`, `WARNING_LO`, naming it, on the tick 6 s past, for an `ABSOLUTE` and a relative row; the completion report that follows runs no row. A row that has waited for less is run on the tick after the completion report. A `CANCEL_RUNNING` row waiting 100 s for its cancel report is not skipped and is run on that report. | REQ-SeqScheduler-075, REQ-SeqScheduler-014, REQ-SeqScheduler-015 |
| `MaxWaitFirstTick` | With `MAX_WAIT_SEC` of 1 and `LATE_TOLERANCE_SEC` of 3, a row first found 2 s past due with no sequence running is run, and one first found 2 s past due while a sequence runs waits on that tick and is skipped with `RowWaitExceeded` on the next. | REQ-SeqScheduler-075 |
| `MaxWaitTimeChange` | A waiting `ABSOLUTE` row is skipped by the ticks counted since it came due: a jump of system time forward by an hour does not skip it early, and a change of time base does not keep it; a waiting row run after such a jump gives in `SeqRun` the lateness it was found with plus the ticks counted since. | REQ-SeqScheduler-078, REQ-SeqScheduler-075, REQ-SeqScheduler-077 |
| `MaxWaitBeforeRun` | A row past `MAX_WAIT_SEC` on the tick that follows the completion report is skipped with `RowWaitExceeded` naming it, not run, and the next due row within the limit is run on that tick. | REQ-SeqScheduler-075, REQ-SeqScheduler-017 |
| `MaxWaitReread` | `MAX_WAIT_SEC` is read each tick: set from 0 to 5 while a row has waited 10 s, the row is skipped on the next tick; set back to 0, a row waiting longer is kept. | REQ-SeqScheduler-075, REQ-SeqScheduler-076 |
| `SeqRunLateness` | `SeqRun` gives 0 for a relative row run on its due tick, 1500 for an `ABSOLUTE` row found 1.5 s past its time, 1 for one found 1999 µs past its time, and 7000 for a row run after waiting seven 1 s ticks past its due tick. | REQ-SeqScheduler-077, REQ-SeqScheduler-078 |
| `Ping` | A ping is echoed with its key. | — |
| `PingOnFullQueue` | Pings arriving on a full queue are dropped without an assertion; the queued ones are echoed. | — |
| `RandomOperations` | Random commands, ticks and completions keep the invariants: the table fields equal those a reference model of the commands holds, at most one row is `EXECUTING`, and the row counts add up. The model does not predict which row runs. | REQ-SeqScheduler-004, REQ-SeqScheduler-013, REQ-SeqScheduler-020, REQ-SeqScheduler-029 |

### 8.2 System tests

Run on the `Ref` deployment with two `SeqScheduler` instances (`seqSched`, `seqSchedB`), each with its own `Svc.CmdSequencer`.
The plan is [`plan.md`](../test/int/plan.md), generated from `plan.json` beside it.

Test fixture: `Ref::TimeBaseSetter`, a component of the `Ref` deployment with no thread or queue, placed between every component's time
port and `posixTime`. It returns the time of `posixTime` and, on command (`SET_TIME_BASE`, `CLEAR_TIME_BASE`), replaces
only the time base. It gives `Ref` more than one time base; it is not part of `Svc::SeqScheduler` and has no SDD.

Test fixture: `Ref::SeqQueryReporter`, a component of the `Ref` deployment with no thread or queue, one instance per scheduler
(`seqQuery` connected to `seqSched.queryIn`, `seqQueryB` to `seqSchedB.queryIn`). On command (`QUERY_UPCOMING(count)`) it
queries positions 0 to count - 1 in order, stops at the first invalid reply, raises one `UpcomingRow` event (position, time due,
file) per valid reply and ends with one `QueryDone` event (rows found, positions asked for). It gives `queryIn` a ground path;
it does not limit `count`, so the events of one command must fit the event queue of the deployment (30 in `Ref`: a command that
finds about 30 rows or more can lose events, its own and other components'). It is not part of
`Svc::SeqScheduler` and has no SDD.

<!-- fth:tests:begin -->
_Generated by `fth render-sdd-tests` from the plan — do not edit by hand; the package renderer fails when this table and the plan disagree._

| Test | Purpose | Requirements |
|---|---|---|
| L0-1 | The record's markers round-trip and the running image reports the manifest's versions. | — |
| L0-2 | Setting the override changes the time base of every component's records, and only the time base, until it is cleared. | — |
| L2-1 | A commanded load reads the table file and the dumped data product equals the authored table, field by field. | REQ-SeqScheduler-035, REQ-SeqScheduler-041, REQ-SeqScheduler-002, REQ-SeqScheduler-004, REQ-SeqScheduler-068, REQ-SeqScheduler-064, REQ-SeqScheduler-070 |
| L2-2 | An enabled ABSOLUTE row is run at its time and the sequencer runs its file to completion. | REQ-SeqScheduler-006, REQ-SeqScheduler-012, REQ-SeqScheduler-020, REQ-SeqScheduler-040 |
| L2-3 | An ABSOLUTE row in another time base stays pending, and is judged only once that base is reported. | REQ-SeqScheduler-007, REQ-SeqScheduler-021, REQ-SeqScheduler-006 |
| L2-4 | A START_RELATIVE row is run its delay after the first schedule tick, whenever the table was loaded. | REQ-SeqScheduler-008, REQ-SeqScheduler-041, REQ-SeqScheduler-047 |
| L2-5 | A TIME_BASE_RELATIVE row counts from its base's first tick, also while that base is not reported. | REQ-SeqScheduler-009, REQ-SeqScheduler-011, REQ-SeqScheduler-061, REQ-SeqScheduler-041 |
| L2-6 | Rows due together are run one at a time in the order they came due, then index, each after the previous is reported complete, successfully or not; each waiting row is reported once as waiting, the row whose sequence is refused is FAILED with the reported response, and each run reports how far past due it is. | REQ-SeqScheduler-013, REQ-SeqScheduler-014, REQ-SeqScheduler-017, REQ-SeqScheduler-045, REQ-SeqScheduler-012, REQ-SeqScheduler-040, REQ-SeqScheduler-041, REQ-SeqScheduler-019, REQ-SeqScheduler-020, REQ-SeqScheduler-073, REQ-SeqScheduler-074, REQ-SeqScheduler-076, REQ-SeqScheduler-077 |
| L2-7 | A due CANCEL_RUNNING row cancels the running sequence, the row waiting ahead of it is skipped, and the cancel row is run once the cancel is reported. | REQ-SeqScheduler-015, REQ-SeqScheduler-013, REQ-SeqScheduler-060, REQ-SeqScheduler-073 |
| L2-8 | A SKIP_WHEN_RUNNING row that comes due while a sequence is running is skipped with a warning, and is run when none is running. | REQ-SeqScheduler-016, REQ-SeqScheduler-013, REQ-SeqScheduler-012, REQ-SeqScheduler-019, REQ-SeqScheduler-020 |
| L2-9 | Enable, disable-by-name and row edits take effect on the rows named and on no other. | REQ-SeqScheduler-025, REQ-SeqScheduler-026, REQ-SeqScheduler-027, REQ-SeqScheduler-022, REQ-SeqScheduler-029, REQ-SeqScheduler-012, REQ-SeqScheduler-041 |
| L2-10 | Two scheduler instances run their own tables on their own sequencers without affecting each other. | REQ-SeqScheduler-042, REQ-SeqScheduler-012, REQ-SeqScheduler-040, REQ-SeqScheduler-022, REQ-SeqScheduler-026, REQ-SeqScheduler-034 |
| L2-11 | A row set by one command, with no enable command, is enabled and run at that time with that file, keeps its state through enable edits, and runs again once set again. | REQ-SeqScheduler-006, REQ-SeqScheduler-012, REQ-SeqScheduler-020, REQ-SeqScheduler-040, REQ-SeqScheduler-027, REQ-SeqScheduler-028, REQ-SeqScheduler-029 |
| L2-12 | A TIME_BASE_RELATIVE row in TB_SC_TIME counts from that base's first tick, unmoved by a later load or a later report of the base. | REQ-SeqScheduler-009, REQ-SeqScheduler-011, REQ-SeqScheduler-047, REQ-SeqScheduler-061 |
| L2-13 | On seqSchedB a CANCEL_RUNNING row that comes due between other due rows cancels the sequence running on schedSeqB only, the rows waiting ahead of it are skipped, and the row due after it is run after it. | REQ-SeqScheduler-015, REQ-SeqScheduler-042, REQ-SeqScheduler-060, REQ-SeqScheduler-045, REQ-SeqScheduler-013, REQ-SeqScheduler-073 |
| L2-14 | On seqSchedB waiting rows run in the order they came due, then by index, and a SKIP_WHEN_RUNNING row due meanwhile is skipped. Each waiting WAIT_FOR_RUNNING row is reported once as waiting, and each run reports how far past due it is; the row whose sequence is refused is FAILED and the row waiting behind it is run all the same. | REQ-SeqScheduler-016, REQ-SeqScheduler-045, REQ-SeqScheduler-014, REQ-SeqScheduler-013, REQ-SeqScheduler-017, REQ-SeqScheduler-042, REQ-SeqScheduler-074, REQ-SeqScheduler-076, REQ-SeqScheduler-077, REQ-SeqScheduler-073 |
| L2-15 | A disabled component runs no row and reports none upcoming, and changes no row's enabled flag: the flags dumped before the disable, while disabled and after the enable are the same; once enabled it reports the next-due row and runs it. | REQ-SeqScheduler-057, REQ-SeqScheduler-058, REQ-SeqScheduler-025, REQ-SeqScheduler-041 |
| L2-16 | The second instance, disabled, runs no row and reports none upcoming, and once enabled reports and runs its next-due row, while the first instance stays enabled and runs nothing. | REQ-SeqScheduler-057, REQ-SeqScheduler-058, REQ-SeqScheduler-042, REQ-SeqScheduler-041 |
| L2-17 | A row waiting for a running sequence when the component is disabled is skipped and does not run, also when the component is enabled again before the sequence completes. | REQ-SeqScheduler-058 |
| L2-18 | A clear command empties every row of the table in memory, leaves the table file and the running sequence alone, and no cleared row is run; the empty table is then saved as a file of zero rows, and a load of that file empties a table that holds a row. | REQ-SeqScheduler-063, REQ-SeqScheduler-032, REQ-SeqScheduler-051, REQ-SeqScheduler-030, REQ-SeqScheduler-031, REQ-SeqScheduler-005 |
| L2-19 | A validate command on a valid table file whose sequence files exist succeeds, for the table file and for another file named in the command, and changes neither the table in memory, with its unsaved edit, nor a file: the edited row is run afterwards. | REQ-SeqScheduler-064, REQ-SeqScheduler-068, REQ-SeqScheduler-031 |
| L2-20 | On the second instance a clear command empties the table in memory, so that a row set and due is not run; the empty table is saved as a file of zero rows, and a load of that file empties a table that holds a row, and a table whose only row that is not empty is row 2 is saved as a file of three rows; the first instance keeps its table. | REQ-SeqScheduler-063, REQ-SeqScheduler-051, REQ-SeqScheduler-032, REQ-SeqScheduler-042, REQ-SeqScheduler-072, REQ-SeqScheduler-005, REQ-SeqScheduler-031 |
| L2-21 | A query of the first instance returns the upcoming rows by position, ordered by time due and then by row index, leaves out a disabled row and a row of another time base, and is invalid beyond the last upcoming row. | REQ-SeqScheduler-037, REQ-SeqScheduler-038, REQ-SeqScheduler-039 |
| L2-22 | A query of the second instance is invalid when no row is upcoming, returns rows once they are set, and no longer returns a row that has run; a query of the first instance meanwhile finds none of them. | REQ-SeqScheduler-037, REQ-SeqScheduler-038, REQ-SeqScheduler-039, REQ-SeqScheduler-042 |
| L2-23 | On Ref.seqSchedB, two ABSOLUTE rows in another time base stay PENDING past the first row's time, and once that base is reported the first is skipped as late and the second is run at its time. | REQ-SeqScheduler-007, REQ-SeqScheduler-021, REQ-SeqScheduler-042 |
| L2-24 | With MAX_WAIT_SEC set to 10 on seqSched, a WAIT_FOR_RUNNING row more than that long past due behind a long sequence is SKIPPED with a warning naming it and is never run, while a row waiting for less is run when the long sequence is reported complete, its run event giving how far past due it is. | REQ-SeqScheduler-075, REQ-SeqScheduler-074, REQ-SeqScheduler-077, REQ-SeqScheduler-014, REQ-SeqScheduler-019 |
| L2-25 | With MAX_WAIT_SEC set to 12 on seqSchedB, a WAIT_FOR_RUNNING row more than that long past due behind a long sequence is SKIPPED with a warning naming it and is never run, while a row waiting for less is run when the long sequence is reported complete, its run event giving how far past due it is. | REQ-SeqScheduler-075, REQ-SeqScheduler-074, REQ-SeqScheduler-077, REQ-SeqScheduler-042 |
| L3-1 | A saved table is loaded at start-up with every row pending: a row whose time has passed is skipped with no event and a relative row is run. | REQ-SeqScheduler-023, REQ-SeqScheduler-032, REQ-SeqScheduler-056, REQ-SeqScheduler-021, REQ-SeqScheduler-008, REQ-SeqScheduler-069, REQ-SeqScheduler-058 |
| L5-1 | A load command naming a table file that is missing, truncated, or of zero bytes fails with its reason and leaves the table as it was: the row due afterwards is run. | REQ-SeqScheduler-003 |
| L5-2 | Edits and a load during a running sequence leave it running to completion, and its completion is still reported. | REQ-SeqScheduler-030, REQ-SeqScheduler-040 |
| L5-3 | A load command naming a table file with a wrong checksum fails, leaves the file untouched and the table as it was: the row due afterwards is run. | REQ-SeqScheduler-003 |
| L5-4 | seqSchedB warns of a completion it did not cause, and its edits leave its own running sequence alone. | REQ-SeqScheduler-030, REQ-SeqScheduler-018, REQ-SeqScheduler-042, REQ-SeqScheduler-028 |
| L5-5 | A validate command fails, with the fault named, on a missing table file, a truncated one, one with a wrong checksum, one with more rows than the table, and one whose rows name sequence files that do not exist; none of the five changes the table in memory; a load of the over-long file drops the rows beyond the table. | REQ-SeqScheduler-065, REQ-SeqScheduler-066, REQ-SeqScheduler-067, REQ-SeqScheduler-064, REQ-SeqScheduler-052, REQ-SeqScheduler-031 |
| L5-6 | A table file whose row names a sequence file that does not exist loads without a warning, although a validation of the same file fails; the row is run when due, the sequencer refuses the file, and the row is FAILED, not EXECUTED, with a warning that carries the sequencer's response. | REQ-SeqScheduler-069, REQ-SeqScheduler-067, REQ-SeqScheduler-040, REQ-SeqScheduler-073, REQ-SeqScheduler-019, REQ-SeqScheduler-041 |
| L5-7 | On the second instance a validate command fails on a missing table file on one with more rows than the table and on one whose row holds an unknown time mode, and succeeds on its own table file; the table in memory keeps its unsaved edit and the first instance reports nothing. | REQ-SeqScheduler-065, REQ-SeqScheduler-066, REQ-SeqScheduler-068, REQ-SeqScheduler-064, REQ-SeqScheduler-042, REQ-SeqScheduler-071 |
| L5-8 | A load command fails with ROW_CONTENT on a table file with a good checksum whose row holds a file name longer than a row can hold, an unknown time mode or an invalid enabled byte, with VERSION on a file of the earlier format, and with SIZE on one with a byte after its last row; a validation of the first fails the same way; the table stays as it was: the row due afterwards is run. | REQ-SeqScheduler-071, REQ-SeqScheduler-003, REQ-SeqScheduler-065 |
| L6-1 | The argument errors of SDD §5.1 that the procedure sends (row index, empty file name, time, unknown and empty sequence name) are rejected with their reason and change nothing in the table. | REQ-SeqScheduler-034, REQ-SeqScheduler-004, REQ-SeqScheduler-035 |
| L6-2 | A completion report for a sequence the scheduler did not run raises a warning and changes nothing. | REQ-SeqScheduler-018, REQ-SeqScheduler-040 |
| L7-1 | The saved table file and the dumped data product both equal the table the plan leaves behind. | REQ-SeqScheduler-032, REQ-SeqScheduler-035, REQ-SeqScheduler-027, REQ-SeqScheduler-025, REQ-SeqScheduler-056, REQ-SeqScheduler-023, REQ-SeqScheduler-031, REQ-SeqScheduler-028, REQ-SeqScheduler-029, REQ-SeqScheduler-005, REQ-SeqScheduler-002, REQ-SeqScheduler-070 |
<!-- fth:tests:end -->

Component Development Checklist: [checklist.md](checklist.md)
