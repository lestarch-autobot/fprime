# Events retained from CfdpManager: same name, identifier, arguments, severity and format.
# Throttles may differ: PlaybackSourcePathTooLong and PlaybackDestinationPathTooLong have one here.
# The identifier of each is its position in CfdpManager/Events.fppi.

event BuffersExhausted severity warning low \
    id 0x00 \
    format "Unable to allocate a PDU buffer" \
    throttle 10

event InvalidChannel(
    channelId: U8 @< Requested channel index
    maxChannelId: U8 @< Maximum channel index
) \
    severity warning low \
    id 0x01 \
    format "Invalid channel ID {}, maximum channel ID is {}"

event TxFileQueued(
    sourceFileName: string size MaxFilePathSize @< Source file to be sent
    transactionSeq: U32 @< Transaction sequence number
) \
    severity activity low \
    id 0x02 \
    format "TX file queued for {} (transaction {})"

event UnsupportedSendFileArguments(
    offset: U32 @< Offset of the send file request
    length: U32 @< Length of the send file request
) \
    severity warning low \
    id 0x03 \
    format "Invalid send file port request with offset {}, length {}"

event SendFileInitiateFail(
    sourceFileName: string size MaxFilePathSize @< Source file being sent
) \
    severity warning low \
    id 0x04 \
    format "Failed to initiate file send transfer for {}"

event PlaybackInitiated(
    sourceDirectory: string size MaxFilePathSize @< Source directory being sent
) \
    severity activity low \
    id 0x05 \
    format "Successfully initiated directory playback for {}"

event PollDirInitiated(
    sourceDirectory: string size MaxFilePathSize @< Source directory being sent
    pollId: U8 @< Channel poll index
) \
    severity activity low \
    id 0x06 \
    format "Successfully initiated directory poll for {} (index {})"

event PollDirStopped(
    channelId: U8 @< Channel index stopped
    pollId: U8 @< Channel poll index stopped
) \
    severity activity low \
    id 0x07 \
    format "Successfully stopped directory poll for channel {}, index {}"

event PollDirBusy(
    channelId: U8 @< Channel index
    pollId: U8 @< Poll index that is busy
) \
    severity warning low \
    id 0x08 \
    format "Cannot start directory poll - channel {} poll {} already in use"

event PollDirNotActive(
    channelId: U8 @< Channel index
    pollId: U8 @< Poll index requested
) \
    severity warning low \
    id 0x09 \
    format "Cannot stop directory poll - channel {} poll {} is not active"

event SetFlowState(
    channelId: U8 @< Channel being set
    flowState: Cfdp.Flow @< Flow state set
) \
    severity activity low \
    id 0x0A \
    format "Set channel {} to {}"

event InvalidChannelPoll(
    pollId: U8 @< Requested channel index
    maxPollId: U8 @< Maximum channel index
) \
    severity warning low \
    id 0x0B \
    format "Invalid poll ID {}, maximum poll ID is {}"

event InvalidPollInterval(
    interval: U32 @< Requested poll interval in seconds
) \
    severity warning low \
    id 0x0C \
    format "Invalid poll interval {} seconds, must be non-zero"

@ Destination path in a received Metadata PDU was rejected by the channel's rx_dir sandbox
event RxDestPathRejected(
    channelId: U8 @< CFDP channel number
    srcEid: U32 @< Source entity ID
    seqNum: U32 @< Transaction sequence number
    filename: string size MaxFilePathSize @< Destination path that was rejected
    rxDir: string size MaxFilePathSize @< Configured receive sandbox directory
    reason: Cfdp.RxDestPathRejectReason @< Why the path was rejected
) \
    severity warning high \
    id 0x1A \
    format "RX transaction {}:{}:{} rejected destination path {} for receive directory {}: {}"

event RxFileTooLarge(
    channelId: U8 @< CFDP channel number
    srcEid: U32 @< Source entity ID
    seqNum: U32 @< Transaction sequence number
    mdSize: U32 @< File size declared by the metadata PDU
    limit: U32 @< Largest receive file size accepted: the lesser of MaxRxFileSize and 2^31 - 1
) \
    severity warning low \
    id 0x26 \
    format "RX transaction {}:{}:{} metadata declares file size {}, above the receive limit {}"

event TxFileTooLarge(
    cfdpClass: Cfdp.Class @< CFDP class
    srcEid: U32 @< Source entity ID
    seqNum: U32 @< Transaction sequence number
    filename: string size MaxFilePathSize @< Oversized source file
    fileSize: U64 @< Actual source size in bytes
    maxSize: U64 @< Largest source file the CF engine sends: 2^31 - 1 octets
) \
    severity warning high \
    id 0x2F \
    format "TX class {} transaction {}:{} cannot transfer file {}: size {} bytes exceeds CFDP FileSize max {}"

event TxFileTransferCompleted(
    cfdpClass: Cfdp.Class @< CFDP class
    seqNum: U32 @< Transaction sequence number
    srcEid: U32 @< Source entity ID
    srcFile: string size MaxFilePathSize @< Source filename
    destEid: U32 @< Destination entity ID
    destFile: string size MaxFilePathSize @< Destination filename
    fileSize: U32 @< File size in bytes
) \
    severity activity high \
    id 0x3A \
    format "TX {} transaction {} completed, {}:{} -> {}:{}, {} bytes"

event TxFileTransferFailed(
    cfdpClass: Cfdp.Class @< CFDP class
    seqNum: U32 @< Transaction sequence number
    srcEid: U32 @< Source entity ID
    srcFile: string size MaxFilePathSize @< Source filename
    destEid: U32 @< Destination entity ID
    destFile: string size MaxFilePathSize @< Destination filename
    conditionCode: U8 @< Failure condition code
) \
    severity warning low \
    id 0x3B \
    format "TX {} transaction {} FAILED, {}:{} -> {}:{}, error code {}"

event RxFileTransferCompleted(
    cfdpClass: Cfdp.Class @< CFDP class
    seqNum: U32 @< Transaction sequence number
    srcEid: U32 @< Source entity ID
    srcFile: string size MaxFilePathSize @< Source filename
    destEid: U32 @< Destination entity ID
    destFile: string size MaxFilePathSize @< Destination filename
    fileSize: U32 @< File size in bytes
) \
    severity activity high \
    id 0x3C \
    format "RX {} transaction {} completed, {}:{} -> {}:{}, {} bytes"

event RxFileTransferFailed(
    cfdpClass: Cfdp.Class @< CFDP class
    seqNum: U32 @< Transaction sequence number
    srcEid: U32 @< Source entity ID
    srcFile: string size MaxFilePathSize @< Source filename
    destEid: U32 @< Destination entity ID
    destFile: string size MaxFilePathSize @< Destination filename
    conditionCode: U8 @< Failure condition code
) \
    severity warning low \
    id 0x3D \
    format "RX {} transaction {} FAILED, {}:{} -> {}:{}, error code {}"

@ Lengths precede the path so a truncated text log keeps the numbers. The entry
@ is read into a MaxFilePathSize buffer, so length is a lower bound for longer names.
event PlaybackSourcePathTooLong(
    length: FwSizeType @< Length of the combined <directory>/<entry> source path
    maxLength: FwSizeType @< Maximum file path length (MaxFilePathSize - 1)
    directory: string size MaxFilePathSize @< Playback source directory
    $entry: string size MaxFilePathSize @< Directory entry that was skipped
) \
    severity warning low \
    id 0x49 \
    format "Source path length {} exceeds maximum {}, skipped playback entry {}/{}" \
    throttle 10 every { seconds = 60 }

@ Lengths precede the path so a truncated text log keeps the numbers. The entry
@ is read into a MaxFilePathSize buffer, so length is a lower bound for longer names.
event PlaybackDestinationPathTooLong(
    length: FwSizeType @< Length of the combined <directory>/<entry> destination path
    maxLength: FwSizeType @< Maximum file path length (MaxFilePathSize - 1)
    directory: string size MaxFilePathSize @< Playback destination directory
    $entry: string size MaxFilePathSize @< Directory entry that was skipped
) \
    severity warning low \
    id 0x4A \
    format "Destination path length {} exceeds maximum {}, skipped playback entry {}/{}" \
    throttle 10 every { seconds = 60 }

@ Transaction was suspended
event TransactionSuspended(
    transactionSeq: Cfdp.TransactionSeq @< Transaction sequence number
    entityId: Cfdp.EntityId @< Entity ID
) \
    severity activity low \
    id 0x4D \
    format "Transaction ({}, {}) suspended"

@ Transaction was resumed
event TransactionResumed(
    transactionSeq: Cfdp.TransactionSeq @< Transaction sequence number
    entityId: Cfdp.EntityId @< Entity ID
) \
    severity activity low \
    id 0x4E \
    format "Transaction ({}, {}) resumed"

@ Transaction canceled
event TransactionCanceled(
    transactionSeq: Cfdp.TransactionSeq @< Transaction sequence number
    entityId: Cfdp.EntityId @< Entity ID
) \
    severity activity high \
    id 0x4F \
    format "Transaction ({}, {}) canceled"

@ Transaction abandoned
event TransactionAbandoned(
    transactionSeq: Cfdp.TransactionSeq @< Transaction sequence number
    entityId: Cfdp.EntityId @< Entity ID
) \
    severity activity high \
    id 0x50 \
    format "Transaction ({}, {}) abandoned"

@ Transaction not found for command
event TransactionNotFound(
    transactionSeq: Cfdp.TransactionSeq @< Transaction sequence number
    entityId: Cfdp.EntityId @< Entity ID
) \
    severity warning low \
    id 0x51 \
    format "Transaction ({}, {}) not found"

event ResetCounters(
    channelId: U8 @< Channel ID reset (0xFF indicates all channels)
) \
    severity activity high \
    id 0x52 \
    format "Reset telemetry counters for channel {}"

# ----------------------------------------------------------------------
# Events specific to CfCfdpManager, identifiers 0x80 and above
# ----------------------------------------------------------------------

@ An event of the CF engine of type CFE_EVS_EventType_ERROR that has no typed event (EngineEvents.fppi), or
@ that the engine raised with another text than its typed event has, forwarded as text.
@ cfEventId is the CF event identifier of cf_eventids.h and names the raising site.
event EngineError(
    cfEventId: U16 @< CF event identifier (cf_eventids.h)
    message: string size 160 @< Event text formatted from the arguments of the engine, truncated, non-printable octets replaced
) \
    severity warning low \
    id 0x80 \
    format "CF event {}: {}"

@ An event of the CF engine of type CFE_EVS_EventType_INFORMATION that has no typed event (EngineEvents.fppi), or
@ that the engine raised with another text than its typed event has, forwarded as text.
event EngineInfo(
    cfEventId: U16 @< CF event identifier (cf_eventids.h)
    message: string size 160 @< Event text formatted from the arguments of the engine, truncated, non-printable octets replaced
) \
    severity activity low \
    id 0x81 \
    format "CF event {}: {}"

@ An event of the CF engine of type CFE_EVS_EventType_DEBUG that has no typed event (EngineEvents.fppi), or
@ that the engine raised with another text than its typed event has, forwarded as text.
event EngineDebug(
    cfEventId: U16 @< CF event identifier (cf_eventids.h)
    message: string size 160 @< Event text formatted from the arguments of the engine, truncated, non-printable octets replaced
) \
    severity diagnostic \
    id 0x82 \
    format "CF event {}: {}"

@ Engine events beyond the per-cycle limit were not forwarded
event EngineEventsSuppressed(
    count: U32 @< Number of engine events not forwarded since the start of the previous cycle
) \
    severity warning low \
    id 0x83 \
    format "{} CF engine events suppressed in one cycle"

@ The CF engine could not be initialized; the component accepts no transfers
event EngineInitFailed(
    status: I32 @< Status returned by CF_CFDP_InitEngine
) \
    severity warning high \
    id 0x84 \
    format "CF engine initialization failed with status {}"

@ A parameter value the CF engine cannot honor is ignored
event ConfigUnsupported(
    channelId: U8 @< Channel whose value is ignored
    field: Cfdp.CfUnsupportedConfig @< Field that is ignored
) \
    severity warning high \
    id 0x85 \
    format "Channel {} configuration field {} is not supported and is ignored"

@ The temporary file of a failed reception was kept because rx_keep_incomplete is KEEP
event RxIncompleteFileKept(
    channelId: U8 @< Channel that received the file
    filename: string size MaxFilePathSize @< Temporary file that was kept
) \
    severity activity low \
    id 0x86 \
    format "Channel {} kept incomplete received file {}"

@ A received buffer was dropped before reaching the CF engine
event RxBufferDropped(
    channelId: U8 @< Channel the buffer arrived on
    reason: Cfdp.CfRxDropReason @< Why the buffer was dropped
    $size: FwSizeType @< Size of the buffer in bytes
) \
    severity warning low \
    id 0x87 \
    format "Channel {} dropped received buffer: {}, {} bytes" \
    throttle 10 every { seconds = 60 }

@ A command or fileIn request arrived while the CF engine is not initialized. A received buffer is
@ reported with RxBufferDropped, reason ENGINE_NOT_READY.
event EngineNotReady(
    kind: CfNotReadyRequest @< The kind of request that was refused
) \
    severity warning low \
    id 0x88 \
    format "CF engine is not initialized: refused {}"

@ A send to an entity other than the one its channel is bound to was refused, or a poll, a playback or a
@ send to it that had sent no PDU, accepted before the channel was bound, was stopped
event ChannelEntityMismatch(
    channelId: U8 @< Channel of the send
    boundEid: Cfdp.EntityId @< Entity the channel is bound to (ChannelPeers)
    destEid: Cfdp.EntityId @< Destination entity of the send
) \
    severity warning low \
    id 0x89 \
    format "Channel {} is bound to entity {}: send to entity {} refused or stopped"
