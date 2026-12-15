# Events with the same name as a CfdpManager event have the same arguments, severity and format.

event BuffersExhausted severity warning low \
    format "Unable to allocate a PDU buffer" \
    throttle 10

event InvalidChannel(
    channelId: U8 @< Requested channel index
    maxChannelId: U8 @< Maximum channel index
) \
    severity warning low \
    format "Invalid channel ID {}, maximum channel ID is {}"

event TxFileQueued(
    sourceFileName: string size MaxFilePathSize @< Source file to be sent
    transactionSeq: U32 @< Transaction sequence number
) \
    severity activity low \
    format "TX file queued for {} (transaction {})"

event UnsupportedSendFileArguments(
    offset: U32 @< Offset of the send file request
    length: U32 @< Length of the send file request
) \
    severity warning low \
    format "Invalid send file port request with offset {}, length {}"

event SendFileInitiateFail(
    sourceFileName: string size MaxFilePathSize @< Source file being sent
) \
    severity warning low \
    format "Failed to initiate file send transfer for {}"

event PlaybackInitiated(
    sourceDirectory: string size MaxFilePathSize @< Source directory being sent
) \
    severity activity low \
    format "Successfully initiated directory playback for {}"

event PollDirInitiated(
    sourceDirectory: string size MaxFilePathSize @< Source directory being sent
    pollId: U8 @< Channel poll index
) \
    severity activity low \
    format "Successfully initiated directory poll for {} (index {})"

event PollDirStopped(
    channelId: U8 @< Channel index stopped
    pollId: U8 @< Channel poll index stopped
) \
    severity activity low \
    format "Successfully stopped directory poll for channel {}, index {}"

event PollDirBusy(
    channelId: U8 @< Channel index
    pollId: U8 @< Poll index that is busy
) \
    severity warning low \
    format "Cannot start directory poll - channel {} poll {} already in use"

event PollDirNotActive(
    channelId: U8 @< Channel index
    pollId: U8 @< Poll index requested
) \
    severity warning low \
    format "Cannot stop directory poll - channel {} poll {} is not active"

event SetFlowState(
    channelId: U8 @< Channel being set
    flowState: Cfdp.Flow @< Flow state set
) \
    severity activity low \
    format "Set channel {} to {}"

event InvalidChannelPoll(
    pollId: U8 @< Requested channel index
    maxPollId: U8 @< Maximum channel index
) \
    severity warning low \
    format "Invalid poll ID {}, maximum poll ID is {}"

event InvalidPollInterval(
    interval: U32 @< Requested poll interval in seconds
) \
    severity warning low \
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
    format "RX transaction {}:{}:{} rejected destination path {} for receive directory {}: {}"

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
    format "RX {} transaction {} FAILED, {}:{} -> {}:{}, error code {}"

@ Transaction was suspended
event TransactionSuspended(
    transactionSeq: Cfdp.TransactionSeq @< Transaction sequence number
    entityId: Cfdp.EntityId @< Entity ID
) \
    severity activity low \
    format "Transaction ({}, {}) suspended"

@ Transaction was resumed
event TransactionResumed(
    transactionSeq: Cfdp.TransactionSeq @< Transaction sequence number
    entityId: Cfdp.EntityId @< Entity ID
) \
    severity activity low \
    format "Transaction ({}, {}) resumed"

@ Transaction canceled
event TransactionCanceled(
    transactionSeq: Cfdp.TransactionSeq @< Transaction sequence number
    entityId: Cfdp.EntityId @< Entity ID
) \
    severity activity high \
    format "Transaction ({}, {}) canceled"

@ Transaction abandoned
event TransactionAbandoned(
    transactionSeq: Cfdp.TransactionSeq @< Transaction sequence number
    entityId: Cfdp.EntityId @< Entity ID
) \
    severity activity high \
    format "Transaction ({}, {}) abandoned"

@ Transaction not found for command
event TransactionNotFound(
    transactionSeq: Cfdp.TransactionSeq @< Transaction sequence number
    entityId: Cfdp.EntityId @< Entity ID
) \
    severity warning low \
    format "Transaction ({}, {}) not found"

event ResetCounters(
    channelId: U8 @< Channel ID reset (0xFF indicates all channels)
) \
    severity activity high \
    format "Reset telemetry counters for channel {}"

# ----------------------------------------------------------------------
# Events specific to CfCfdpManager
# ----------------------------------------------------------------------

@ An event raised by the CF engine with CFE_EVS_EventType_ERROR, forwarded verbatim.
@ cfEventId is the CF event identifier of cf_eventids.h and names the single raising site.
event EngineError(
    cfEventId: U16 @< CF event identifier (cf_eventids.h)
    message: string size 160 @< Event text as formatted by the CF engine
) \
    severity warning low \
    format "CF event {}: {}"

@ An event raised by the CF engine with CFE_EVS_EventType_INFORMATION, forwarded verbatim
event EngineInfo(
    cfEventId: U16 @< CF event identifier (cf_eventids.h)
    message: string size 160 @< Event text as formatted by the CF engine
) \
    severity activity low \
    format "CF event {}: {}"

@ An event raised by the CF engine with CFE_EVS_EventType_DEBUG, forwarded verbatim
event EngineDebug(
    cfEventId: U16 @< CF event identifier (cf_eventids.h)
    message: string size 160 @< Event text as formatted by the CF engine
) \
    severity diagnostic \
    format "CF event {}: {}"

@ The CF engine could not be initialized; the component accepts no transfers
event EngineInitFailed(
    status: I32 @< Status returned by CF_CFDP_InitEngine
) \
    severity warning high \
    format "CF engine initialization failed with status {}"

@ A ChannelConfig value the CF engine cannot honor per channel was ignored
event ChannelConfigUnsupported(
    channelId: U8 @< Channel whose value is ignored
    field: Cfdp.CfUnsupportedConfig @< Field that is ignored
) \
    severity warning high \
    format "Channel {} ChannelConfig field {} differs from channel 0 and is ignored"

@ A write to a receive temporary file was refused because it would exceed MaxRxFileSize
event RxFileTooLarge(
    channelId: U8 @< Channel receiving the file
    endOffset: U64 @< File offset the write would have reached
    maxSize: U64 @< MaxRxFileSize
) \
    severity warning low \
    format "Channel {} refused receive write ending at {}, limit {}"

@ The temporary file of a failed reception was kept because rx_keep_incomplete is KEEP
event RxIncompleteFileKept(
    channelId: U8 @< Channel that received the file
    filename: string size MaxFilePathSize @< Temporary file that was kept
) \
    severity activity low \
    format "Channel {} kept incomplete received file {}"

@ A received buffer was dropped before reaching the CF engine
event RxBufferDropped(
    channelId: U8 @< Channel the buffer arrived on
    reason: Cfdp.CfRxDropReason @< Why the buffer was dropped
    $size: FwSizeType @< Size of the buffer in bytes
) \
    severity warning low \
    format "Channel {} dropped received buffer: {}, {} bytes" \
    throttle 10
