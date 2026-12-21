module Svc {

  @ Runs command sequences at scheduled times from a table sized at configuration
  active component SeqScheduler {

    # ----------------------------------------------------------------------
    # Types
    # ----------------------------------------------------------------------

    @ How the time of a row is interpreted
    enum TimeMode : U8 {
      ABSOLUTE = 0 @< System time in the row's time base
      START_RELATIVE = 1 @< Delay after the first schedule tick
      TIME_BASE_RELATIVE = 2 @< Delay after the first tick reporting the row's time base
    }

    @ State of a row
    enum RowState : U8 {
      PENDING = 0 @< Not yet run or skipped
      EXECUTED = 1 @< Sequence was run and is reported complete with response OK
      SKIPPED = 2 @< Passed without a run
      EXECUTING = 3 @< Sequence was run and is not yet reported complete
      FAILED = 4 @< Sequence was run and is reported complete with a response other than OK
    }

    @ What a row does when it comes due while a sequence run by this component is running
    enum BusyPolicy : U8 {
      WAIT_FOR_RUNNING = 0 @< Run once the running sequence is reported complete
      CANCEL_RUNNING = 1 @< Cancel the running sequence, then run once it is reported complete
      SKIP_WHEN_RUNNING = 2 @< Become SKIPPED; the sequence is not run
    }

    @ Version of the table file format; a file of another version is not loaded
    dictionary constant TableFileVersion = 2

    @ Start of a table file
    dictionary struct TableFileHeader {
      version: U8 @< TableFileVersion
      rowCount: U16 @< Number of rows that follow
    }

    @ One row of the table, and one row of a table file; a row with an empty file name is an empty row
    struct Row {
      $time: Fw.TimeValue @< Time or delay of the row
      mode: TimeMode @< Interpretation of time
      fileName: string size FileNameStringSize @< Sequence file
      busyPolicy: BusyPolicy @< Action when due while a sequence is running
      enabled: Fw.Enabled @< Row is run when due
    } default { enabled = Fw.Enabled.DISABLED, busyPolicy = BusyPolicy.WAIT_FOR_RUNNING }

    @ One row of the table in memory and of the data product: the row and its state
    struct RowStatus {
      row: Row @< The row, as a table file holds it
      $state: RowState @< Row state; not held in the table file
    }

    @ Reason a table load failed
    enum LoadFailure : U8 {
      OPEN = 0 @< File cannot be opened, or does not exist on a load or validate command
      READ = 1 @< File cannot be read
      SIZE = 2 @< File shorter than a header and a checksum, or its rows do not end where its checksum starts
      VERSION = 3 @< File version is not supported
      CHECKSUM = 4 @< Checksum does not match
      ROW_CONTENT = 5 @< A row does not deserialize or holds an invalid value
    }

    @ Reason a table save failed
    enum SaveFailure : U8 {
      OPEN = 0 @< File cannot be opened
      WRITE = 1 @< File cannot be written
      RENAME = 2 @< Written file cannot be renamed onto the table file
    }

    @ Why a row whose time passed was skipped as disabled
    enum SkipCause : U8 {
      ROW_DISABLED = 0 @< The row was disabled when its time passed
      SCHEDULER_DISABLED = 1 @< The component was disabled when the row's time passed
      WAITING_AT_DISABLE = 2 @< The row was waiting for a running sequence when the component was disabled
    }

    @ Reason a command was rejected
    enum CmdRejection : U8 {
      ROW_INDEX = 0 @< Row index out of range
      FILE_NAME = 1 @< Empty sequence file name, or enabling a row that has none
      NO_MATCH = 2 @< No row holds the sequence file name
      TIME = 3 @< Microseconds above 999999
    }

    # ----------------------------------------------------------------------
    # General ports
    # ----------------------------------------------------------------------

    @ Schedule tick; counted on the caller's thread, at most one tick message is queued at a time
    sync input port run: Svc.Sched

    @ Handles the ticks counted since the last one handled
    internal port runInternal()

    @ Completion report from the attached sequencer
    async input port seqDoneIn: Fw.CmdResponse

    @ Query for an upcoming row; guarded: read on the caller's thread while the component thread edits the table
    guarded input port queryIn: Svc.SeqSchedulerQuery

    @ Runs a sequence on the attached sequencer
    output port seqRunOut: Svc.CmdSeqIn

    @ Health ping; a ping arriving on a full queue is dropped
    async input port pingIn: Svc.Ping drop

    @ Health ping reply
    output port pingOut: Svc.Ping

    @ Sequence cancel to the attached sequencer
    output port seqCancelOut: Svc.CmdSeqCancel

    # ----------------------------------------------------------------------
    # Commands
    # ----------------------------------------------------------------------

    @ Load the table from the table file
    async command LOAD_TABLE

    @ Write the table, without row states, to the table file; a table of empty rows is written as a file of zero rows
    async command SAVE_TABLE

    @ Enable or disable a row
    async command SET_ROW_ENABLED(
      row: FwSizeType @< Row index
      enabled: Fw.Enabled @< New enabled flag
    )

    @ Enable or disable every row holding a sequence file name
    async command SET_SEQ_ENABLED(
      fileName: string size FileNameStringSize @< Sequence file
      enabled: Fw.Enabled @< New enabled flag
    )

    @ Set a row and enable it; the row returns to PENDING
    async command SET_ROW(
      row: FwSizeType @< Row index
      $time: Fw.TimeValue @< Time or delay; microseconds 0 to 999999
      mode: TimeMode @< Interpretation of time
      fileName: string size FileNameStringSize @< Sequence file
      busyPolicy: BusyPolicy @< Action when due while a sequence is running
    )

    @ Produce a data product of the table
    async command DUMP_TABLE

    @ Report the next-due row in an event
    async command REPORT_ACTIVE_ROW

    @ Enable or disable the whole component; while disabled every row is treated as disabled; no row's enabled flag is changed
    async command SET_ENABLED(
      enabled: Fw.Enabled @< New enabled flag
    )

    @ Make every row of the table in memory empty; the table file is not changed
    async command CLEAR_TABLE opcode 0x0C

    @ Check a table file and the sequence files it names; the table in memory and the file are not changed
    async command VALIDATE_TABLE(
      fileName: string size FileNameStringSize @< Table file to check; empty for the file LOAD_TABLE would read
    ) opcode 0x0D

    # ----------------------------------------------------------------------
    # Parameters
    # The opcodes are given so that they stay those of the design before CLEAR_TABLE and VALIDATE_TABLE
    # ----------------------------------------------------------------------

    @ Table file path; when not set or empty, the default table file given to configure is used
    param TABLE_FILE: string size FileNameStringSize default "" \
      set opcode 0x08 \
      save opcode 0x09

    @ Seconds past due within which a row is still run; the default is two
    @ periods of a 1 Hz tick (SDD 3.5.1)
    param LATE_TOLERANCE_SEC: U32 default 2 \
      set opcode 0x0A \
      save opcode 0x0B

    @ Seconds past due beyond which a waiting WAIT_FOR_RUNNING row is skipped;
    @ 0, or a parameter that is not valid, is no limit (SDD 3.5.2)
    param MAX_WAIT_SEC: U32 default 0 \
      set opcode 0x0E \
      save opcode 0x0F


    # ----------------------------------------------------------------------
    # Events
    # ----------------------------------------------------------------------

    @ Table loaded
    event TableLoaded(fileName: string size FileNameStringSize, rows: FwSizeType) \
      severity activity high format "Loaded sequence schedule table {}: {} rows"

    @ Table file not found at the start-up load: the table is empty
    event TableFileMissing(fileName: string size FileNameStringSize) \
      severity warning low format "Sequence schedule table {} not found: table is empty"

    @ Table file holds more rows than the table; the rows that fit were loaded
    event TableFileRowsDropped(fileName: string size FileNameStringSize, fileRows: FwSizeType, tableRows: FwSizeType) \
      severity warning low format "Sequence schedule table {} holds {} rows: only {} loaded"

    @ Table load failed
    event TableLoadFailed(fileName: string size FileNameStringSize, reason: LoadFailure) \
      severity warning high format "Failed to load sequence schedule table {}: {}"

    @ Table saved
    event TableSaved(fileName: string size FileNameStringSize, rows: FwSizeType) \
      severity activity high format "Saved sequence schedule table {}: {} rows"

    @ Table save failed
    event TableSaveFailed(fileName: string size FileNameStringSize, reason: SaveFailure) \
      severity warning high format "Failed to save sequence schedule table {}: {}"

    @ Sequence of a row run
    event SeqRun(
      row: FwSizeType
      fileName: string size FileNameStringSize
      lateMs: U64 @< Whole milliseconds by which the run is past the row's due time, on the tick count
    ) \
      severity activity high format "Row {} ran sequence {}, {} ms past due"

    @ Sequence of a row completed
    event SeqCompleted(row: FwSizeType, response: Fw.CmdResponse) \
      severity activity high format "Row {} sequence completed: {}"

    @ Cancel of a running sequence sent for a due CANCEL_RUNNING row
    event SeqCancelled(cancelledRow: FwSizeType, row: FwSizeType) \
      severity activity high format "Row {} sequence cancelled for row {}"

    @ Completion report received while no sequence run by this component is running
    event SeqDoneUnexpected(response: Fw.CmdResponse) \
      severity warning low format "Completion report with no sequence running: {}"

    @ SKIP_WHEN_RUNNING row came due while a sequence was running
    event RowSkippedBusy(row: FwSizeType, runningRow: FwSizeType) \
      severity warning low format "Row {} skipped: row {} sequence running"

    @ Due row skipped because a CANCEL_RUNNING row came due after it
    event RowSkippedByCancel(row: FwSizeType, cancelRow: FwSizeType) \
      severity warning low format "Row {} skipped: row {} due after it cancels"

    @ Row found late and skipped; not emitted on the first tick handled after a table load
    event RowLate(row: FwSizeType) \
      severity warning low format "Row {} skipped: found past its due time"

    @ Time of a disabled row passed; not emitted on the first tick handled after a table load
    event RowSkippedDisabled(row: FwSizeType, cause: SkipCause) \
      severity activity low format "Row {} skipped: {}"

    @ Rows were skipped on one tick or by one disable command beyond the rows that each got an event
    event RowSkipsNotReported(count: FwSizeType) \
      severity warning low format "{} more rows skipped without an event each"

    @ A reported time base was not recorded: SeqSchedulerTimeBases bases are already recorded
    @ Throttle is cleared at each successful load
    event TimeBaseNotRecorded(timeBase: TimeBase) \
      severity warning high format "Time base {} not recorded: record full" throttle 8


    @ Row enabled flag set
    event RowEnabledSet(row: FwSizeType, enabled: Fw.Enabled) \
      severity activity high format "Row {} enabled flag set to {}"

    @ Rows holding a sequence file enabled or disabled
    event SeqEnabledSet(fileName: string size FileNameStringSize, enabled: Fw.Enabled, rows: FwSizeType) \
      severity activity high format "Sequence {} enabled flag set to {} in {} rows"

    @ Row set and enabled
    event RowSet(row: FwSizeType, $time: Fw.TimeValue, mode: TimeMode, fileName: string size FileNameStringSize, busyPolicy: BusyPolicy) \
      severity activity high format "Row {} set: time {} mode {} sequence {} busy policy {}"

    @ Command rejected
    event CmdRejected(opCode: FwOpcodeType, reason: CmdRejection) \
      severity warning high format "Command {} rejected: {}"

    @ The next-due row, reported on command
    event ActiveRow(row: FwSizeType, timeDue: Fw.TimeValue, fileName: string size FileNameStringSize) \
      severity activity high format "Row {} is next, due at {}: sequence {}"

    @ No row is upcoming, reported on command
    event NoActiveRow() \
      severity activity high format "No row is upcoming"

    @ Component enabled or disabled
    event EnabledSet(enabled: Fw.Enabled) \
      severity activity high format "Sequence scheduler enabled flag set to {}"

    @ Table data product sent
    event TableDumped() \
      severity activity high format "Table data product sent"

    @ The product container filled before the last row; the rows that fit were sent
    event TableDumpTruncated(rowsSent: FwSizeType, rows: FwSizeType) \
      severity warning low format "Table data product holds {} of {} rows"

    @ No buffer granted for the table data product
    event TableDumpFailed() \
      severity warning high format "No buffer granted for the table data product"

    @ Every row of the table in memory made empty
    event TableCleared(rows: FwSizeType) \
      severity activity high format "Table cleared: {} rows emptied"

    @ The table file and the sequence files it names passed validation
    event TableValidated(fileName: string size FileNameStringSize, rows: FwSizeType) \
      severity activity high format "Table file {} is valid: {} rows"

    @ Validation: the table file fails a check of a load
    event TableValidationFailed(fileName: string size FileNameStringSize, reason: LoadFailure) \
      severity warning high format "Table file {} is not valid: {}"

    @ Validation: the table file holds more rows than the table
    event TableValidationRowsOver(fileName: string size FileNameStringSize, fileRows: FwSizeType, tableRows: FwSizeType) \
      severity warning high format "Table file {} is not valid: it holds {} rows, the table {}"

    @ Validation: the sequence file of a row cannot be opened for reading; at most four per command
    event TableValidationSeqFileNotOpened(row: FwSizeType, fileName: string size FileNameStringSize, status: Os.FileStatus) \
      severity warning high format "Table file is not valid: sequence file of row {} cannot be opened: {} ({})"

    @ Validation: rows with a sequence file that cannot be opened, beyond those that each got an event
    event TableValidationSeqFilesNotReported(count: FwSizeType) \
      severity warning high format "{} more rows with a sequence file that cannot be opened"

    # The events below follow the earlier ones so that the earlier identifiers stay as they were

    @ Sequence of a row reported complete with a response other than OK; the row is
    @ FAILED unless it was replaced while its sequence ran
    event SeqFailed(row: FwSizeType, response: Fw.CmdResponse) \
      severity warning low format "Row {} sequence failed: {}"

    @ WAIT_FOR_RUNNING row came due while a sequence was running and waits; once
    @ per wait, at most four per tick
    event RowWaiting(row: FwSizeType, runningRow: FwSizeType) \
      severity activity high format "Row {} waiting: row {} sequence running"

    @ Waiting WAIT_FOR_RUNNING row found more than MAX_WAIT_SEC past due and skipped
    event RowWaitExceeded(row: FwSizeType) \
      severity warning low format "Row {} skipped: past due beyond the maximum wait"

    # ----------------------------------------------------------------------
    # Telemetry
    # ----------------------------------------------------------------------

    @ Index of the soonest upcoming row; the table row count when none
    telemetry NextRow: FwSizeType

    @ Time due of that row
    telemetry NextTimeDue: Fw.TimeValue

    @ A table load has succeeded, with or without a file; unchanged by a failed load command, CLEAR_TABLE and VALIDATE_TABLE
    telemetry TableLoaded: bool

    @ The component is enabled
    telemetry Enabled: Fw.Enabled

    @ Row whose sequence was last reported complete; not written until there is one
    telemetry LastExecutedRow: FwSizeType

    @ Row whose sequence is running or being cancelled; the table row count when none
    telemetry RunningRow: FwSizeType

    @ Count of due rows waiting for the running sequence to be reported complete
    telemetry RowsWaiting: FwSizeType

    @ Count of PENDING rows that are not empty
    telemetry RowsPending: FwSizeType

    @ Count of EXECUTED rows
    telemetry RowsExecuted: FwSizeType

    @ Count of SKIPPED rows
    telemetry RowsSkipped: FwSizeType

    @ Count of FAILED rows
    telemetry RowsFailed: FwSizeType

    # ----------------------------------------------------------------------
    # Data products
    # ----------------------------------------------------------------------

    @ One row of the current table; one record per row, in index order
    product record RowRecord: RowStatus id 0

    @ Container of the current table
    product container TableContainer id 0 default priority 10

    # ----------------------------------------------------------------------
    # Special ports
    # ----------------------------------------------------------------------

    time get port timeCaller
    command reg port cmdRegOut
    command recv port cmdIn
    command resp port cmdResponseOut
    text event port logTextOut
    event port logOut
    telemetry port tlmOut
    param get port prmGetOut
    param set port prmSetOut
    product get port productGetOut
    product send port productSendOut
  }
}
