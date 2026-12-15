# Svc::Ccsds::Cfdp::CfCfdpManager

## 1. Introduction

`CfCfdpManager` transfers files with the CCSDS File Delivery Protocol, Class 1 and Class 2.
Its protocol engine is the NASA cFS CF application engine, release `v7.0.2-rc2-oss`, compiled from unmodified source files.
The component presents the ports, commands, parameters and telemetry of `Svc::Ccsds::Cfdp::CfdpManager`, so a topology replaces one with the other by changing the instance type.
It frames PDUs as `CfdpManager` does and interoperates with it; the PDU field values that differ are listed in Table 6.

## 2. Requirements

| ID | Requirement | Verification |
|---|---|---|
| CFCFDP-001 | The component shall send and receive files using CFDP Class 1 per CCSDS 727.0-B-5. | Unit Test, System Test |
| CFCFDP-002 | The component shall send and receive files using CFDP Class 2 per CCSDS 727.0-B-5. | Unit Test, System Test |
| CFCFDP-003 | The component shall request retransmission of missing file data with NAK PDUs. | Unit Test |
| CFCFDP-004 | The component shall report a reception whose checksum does not match as failed and not store it at its destination path. | Unit Test |
| CFCFDP-005 | The component shall run at least one send and one receive transfer at once on each of `NumChannels` channels. | Unit Test, System Test |
| CFCFDP-006 | The component shall send every regular file of a commanded directory. | Unit Test |
| CFCFDP-007 | The component shall send each file present in a polled directory every commanded interval. | Unit Test |
| CFCFDP-008 | The component shall end, as failed, a transaction whose ACK timer expires `ack_limit` times. | Unit Test |
| CFCFDP-009 | The component shall end, as failed, a transaction idle longer than `inactivity_timer`. | Unit Test |
| CFCFDP-010 | The component shall move a sent file requested with `DELETE` to `move_dir` when `move_dir` is set, else delete it. | Unit Test |
| CFCFDP-011 | The component shall start transfers from the `SendFile` command and from the `fileIn` port. | Unit Test, System Test |
| CFCFDP-012 | The component shall send no PDU on a channel while it is frozen by `SetChannelFlow`. | Unit Test |
| CFCFDP-013 | The component shall process any received buffer without raising a FATAL assertion. | Unit Test |
| CFCFDP-014 | The component shall skip and report a playback or poll entry whose source or destination path exceeds `MaxFilePathSize`, and continue with the remaining entries. | Unit Test |
| CFCFDP-015 | The component shall treat an `ack_timer` or `inactivity_timer` of zero as expired on the first cycle after it is armed. | Unit Test |
| CFCFDP-016 | The component shall refuse a source file larger than 2^31 - 1 octets without sending a PDU, reporting completion, or deleting or moving the file. | Unit Test |
| CFCFDP-017 | The component shall stop sending PDUs for a suspended transaction until it is resumed. | Unit Test |
| CFCFDP-018 | The component shall end a canceled transaction with the protocol close-out PDUs. | Unit Test |
| CFCFDP-019 | The component shall end an abandoned transaction without sending a PDU. | Unit Test |
| CFCFDP-020 | The component shall report the Table 3 counters of each channel every cycle. | Unit Test |
| CFCFDP-021 | The component shall report every transfer completion and failure with a Table 4 transfer event. | Unit Test |
| CFCFDP-022 | The component shall report the result of each accepted `fileIn` request on `fileDoneOut`. | Unit Test |
| CFCFDP-023 | The component shall reject, with `VALIDATION_ERROR` and a Table 4 event, a command whose channel is at or above `NumChannels`, whose poll slot is at or above `MaxPollingDirPerChan`, or whose poll interval is zero. | Unit Test |
| CFCFDP-024 | The component shall move a received file to its destination only when the destination resolves inside `rx_dir`, when `rx_dir` is set. | Unit Test |
| CFCFDP-025 | The component shall end, as failed, a reception whose destination resolves outside a set `rx_dir` when its Metadata PDU is processed. | Unit Test |
| CFCFDP-026 | The component shall leave the temporary file of a failed reception in `tmp_dir` when `rx_keep_incomplete` is `KEEP`, else delete it. | Unit Test |
| CFCFDP-027 | The component shall end, as failed, a reception whose declared or received size exceeds the lesser of `MaxRxFileSize` and 2^31 - 1 octets. | Unit Test |
| CFCFDP-028 | The component shall drop and report a received buffer that fails a Table 5 admission check. | Unit Test |
| CFCFDP-029 | The component shall send at most `max_outgoing_pdus_per_cycle` PDUs per channel per cycle. | Unit Test |
| CFCFDP-030 | The component shall defer a PDU to a later cycle, without failing the transaction, when no buffer is available. | Unit Test |
| CFCFDP-031 | The component shall emit PDUs octet-identical to `CfdpManager` in the Table 7 reference transfers, except the Table 6 fields. | Unit Test |
| CFCFDP-032 | The component shall complete reception of the Table 7 reference transfers from PDUs recorded from `CfdpManager`. | Unit Test |
| CFCFDP-033 | The component shall complete transfers with a `CfdpManager` peer in both directions and both classes. | System Test |
| CFCFDP-034 | A topology shall build and run with `CfCfdpManager` substituted for `CfdpManager` with no other change. | System Test |
| CFCFDP-035 | The commands, parameters and telemetry channels shall have the names, identifiers, types and defaults of `CfdpManager`. | Unit Test |
| CFCFDP-036 | Each event retained from `CfdpManager` shall have its name, identifier, arguments and severity. | Unit Test |
| CFCFDP-037 | Each parameter shall have the effect stated in Table 1. | Unit Test |
| CFCFDP-038 | The component shall report a parameter value Table 1 marks unsupported, and continue. | Unit Test |
| CFCFDP-039 | The `cf/` source files shall be octet-identical to `nasa/CF` commit `c94f2f3f15db237e117ce7a13c58b4b645b2be39`. | Inspection |
| CFCFDP-040 | The component shall report each CF engine event with its CF event identifier, at most `EngineEventsPerCycle` per cycle. | Unit Test |
| CFCFDP-041 | The component shall apply a changed parameter to transactions started after the next cycle. | Unit Test |
| CFCFDP-042 | The component shall report an engine initialization failure and reject commands, `fileIn` requests and received buffers until initialized. | Unit Test |
| CFCFDP-043 | The component shall end, as failed, a transfer on a file open, read, write, seek or rename error. | Unit Test |
| CFCFDP-044 | The component shall respond to `pingIn` on `pingOut` with the same key. | Unit Test |

CFCFDP-039 is verified by inspection because it is a property of the source tree: the `cf-vendor-check` test compares `cf/` with `cf/SHA256SUMS`, and the delivery record compares it with a fresh clone of the commit.

### External References

| Document | Identifier / Revision | Type | Governs |
|---|---|---|---|
| CCSDS File Delivery Protocol (CFDP) | CCSDS 727.0-B-5 | Standard | PDU formats, Class 1 and Class 2 procedures |
| NASA cFS CF application | `nasa/CF` tag `v7.0.2-rc2-oss`, commit `c94f2f3f15db237e117ce7a13c58b4b645b2be39` | Other | protocol engine source, engine events and counters |
| `Svc::Ccsds::Cfdp::CfdpManager` SDD and model | `nasa/fprime` `devel` commit `4558a6e30c8` | ICD | ports, commands, parameters, telemetry, PDU framing |

## 3. Design

### 3.1 Component Diagram

```
                +--------------------------------------------+
   run1Hz : Svc.Sched  []                                    [] pingOut : Svc.Ping
   pingIn : Svc.Ping   []                                    [] dataOut[NumChannels] : Fw.BufferSend
 dataIn[NumChannels]   []          CfCfdpManager             [] bufferAllocate[NumChannels] : Fw.BufferGet
   : Fw.BufferSend      |            (active)                [] bufferDeallocate[NumChannels] : Fw.BufferSend
 dataReturnIn[NumChannels] []                                [] dataInReturn[NumChannels] : Fw.BufferSend
   : Fw.BufferSend      |                                    [] fileDoneOut : Svc.SendFileComplete
   fileIn : Svc.SendFileRequest []                            |
                +--------------------------------------------+
   Special ports: command, event, telemetry, time, parameter get/set
```

The component is three layers. Only the first two are new code.

| Layer | Location | Content |
|---|---|---|
| Wrapper | `CfCfdpManager.cpp/.hpp` | F Prime handlers, command logic, parameter push, telemetry, events |
| Shim | `Shim/` | The cFE and OSAL declarations and functions the engine uses, implemented on `Os::` and the wrapper |
| Engine | `cf/` | 48 source files of `nasa/CF` `v7.0.2-rc2-oss` and its `LICENSE`, octet-identical to the tag, hashed in `cf/SHA256SUMS` |

`cf/.clang-format` is the one file in `cf/` that is not from the tag; it disables formatting so no tool rewrites the engine.
The CF files not vendored are the cFE application shell: `cf_app.c`, `cf_cmd.c`, `cf_cmd_compat.c`, `cf_dispatch.c`, `cf_eds_dispatch.c`, `cf_cfdp_sbintf.c`, and the headers only they use.
The wrapper replaces them. `cf_cfdp_sbintf.c` is the engine's transport seam; the shim implements its three functions on `Fw::Buffer`.

### 3.2 Ports

| Name | Kind | Type | Purpose |
|---|---|---|---|
| `run1Hz` | async input | `Svc.Sched` | Cycles the engine once per second |
| `pingIn` | async input, drop | `Svc.Ping` | Health ping |
| `pingOut` | output | `Svc.Ping` | Health ping reply |
| `dataOut` | output [NumChannels] | `Fw.BufferSend` | PDU toward the remote entity |
| `dataReturnIn` | async input [NumChannels] | `Fw.BufferSend` | Sent PDU buffer coming back |
| `bufferAllocate` | output [NumChannels] | `Fw.BufferGet` | Gets a buffer for an outgoing PDU |
| `bufferDeallocate` | output [NumChannels] | `Fw.BufferSend` | Frees an outgoing PDU buffer |
| `dataIn` | async input [NumChannels] | `Fw.BufferSend` | PDU from the remote entity |
| `dataInReturn` | output [NumChannels] | `Fw.BufferSend` | Returns the received buffer |
| `fileIn` | guarded input | `Svc.SendFileRequest` | File send request from a component |
| `fileDoneOut` | output | `Svc.SendFileComplete` | Result of a `fileIn` request |

`fileIn` is guarded because its caller needs the acceptance status synchronously; the request is queued and started on the component thread.
A full message queue asserts for `run1Hz`, `dataIn`, `dataReturnIn` and commands, and drops for `pingIn`, as in `CfdpManager`; the topology sizes the queue for the link's PDU burst.

### 3.3 State

| Member | Values | Meaning |
|---|---|---|
| `m_app` | `CF_AppData_t*`, null before `configure` | The CF engine state, from the configured allocator |
| `m_engineReady` | bool | `CF_CFDP_InitEngine` succeeded |
| `m_fileInQueue` | `Os::Queue` of `fileQueueDepth` requests | `fileIn` requests awaiting the component thread |
| `m_fileInSeq[]` | `NumChannels * MaxCommandedPlaybackFilesPerChan` sequence numbers | Transactions started from `fileIn`, to route `fileDoneOut` |
| `m_txBuffer` | `Fw::Buffer` | Buffer of the one PDU the engine is encoding; returned on `bufferDeallocate` if the engine asks for another before sending, and at `cleanup` |
| `m_paramsDirty` | bool | A parameter changed since the engine configuration was last written |
| `m_engineEventCount` | 0 to `EngineEventsPerCycle`, then counts suppressed | Engine events forwarded this cycle |

All engine entry is on the component thread: every port that reaches the engine is async, and `fileIn` only queues.
The engine reaches its state through the one name `CF_AppData` (`cf/fsw/src/cf_app.h`).
The build defines `CF_AppData` as `(*CfCfdp_Shim_AppData())` for the engine and shim sources only, so the state is the allocator's memory and no engine file is edited.
One instance may exist per process; `configure` asserts on a second, because the shim holds one current-instance pointer.

### 3.4 Configuration and Setup

```cpp
// same as CfdpManager
void configure(Fw::MemAllocator& allocator, FwSizeType fileQueueDepth, FwEnumStoreType memId = 0);
void cleanup();
```

```fpp
instance cfdpManager: Svc.Ccsds.Cfdp.CfCfdpManager base id 0x1000 queue size 30 stack size 64 * 1024 priority 20
```

`configure` asserts when the allocator returns less than `sizeof(CF_AppData_t)` or is called twice.
`CF_CFDP_InitEngine` failure raises `EngineInitFailed` and leaves the engine not ready.

**Build.** The engine and the C part of the shim compile as C99 in the component's module; the wrapper and the rest of the shim as C++14, including engine headers inside `extern "C"`.
Engine files compile with the engine's own warning set, not the F Prime one, since they may not be edited.
The shim exports the `CFE_*` and `OS_*` symbols the engine calls, so the component cannot be linked with cFE or OSAL.

| Engine build definition | Value | Reason |
|---|---|---|
| `CF_AppData` | `(*CfCfdp_Shim_AppData())` | Engine state from the allocator |
| `CF_DEBUG_BUILD` | defined | Enables `CF_Assert`; the shim's `assert.h` maps it to `FW_ASSERT` and `OS_printf` tracing to nothing |

Engine sizes come from `Shim/cf_platform_cfg.h` and the other `Shim/cf_*.h` configuration headers the engine includes by name.
Each is derived from the `CfdpCfg.fpp` constant of the same meaning, with a `static_assert` in the wrapper.

| Engine macro | `CfdpCfg.fpp` constant | Default |
|---|---|---|
| `CF_NUM_CHANNELS` | `NumChannels` | 2 |
| `CF_MAX_PDU_SIZE` | `MaxPduSize` | 1001 |
| `CF_NAK_MAX_SEGMENTS` | `NakMaxSegments` | 58 |
| `CF_PDU_MAX_TLV` | `MaxTlv` | 4 |
| `CF_R2_CRC_CHUNK_SIZE` | `R2CrcChunkSize` | 1024 |
| `CF_FILENAME_MAX_LEN`, `CFE_MISSION_MAX_PATH_LEN`, `CFE_MISSION_MAX_FILE_LEN`, `OS_MAX_PATH_LEN` | `MaxFilePathSize` | 200 |
| `CF_MAX_SIMULTANEOUS_RX` | `MaxSimultaneousRx` | 5 |
| `CF_MAX_COMMANDED_PLAYBACK_FILES_PER_CHAN` | `MaxCommandedPlaybackFilesPerChan` | 10 |
| `CF_MAX_COMMANDED_PLAYBACK_DIRECTORIES_PER_CHAN` | `MaxCommandedPlaybackDirectoriesPerChan` | 2 |
| `CF_MAX_POLLING_DIR_PER_CHAN` | `MaxPollingDirPerChan` | 5 |
| `CF_NUM_TRANSACTIONS_PER_PLAYBACK` | `NumTransactionsPerPlayback` | 5 |
| `CF_NUM_HISTORIES_PER_CHANNEL` | `NumHistoriesPerChannel` | 256 |
| `CF_EntityId_t`, `CF_TransactionSeq_t` | `EntityId`, `TransactionSeq` | `U32` |

`sizeof(CF_AppData_t)` is the engine storage; the unit test `EngineStorage` records it and fails above 512 KiB at the default configuration.

**Table 1 - Parameters**

Names, types and defaults are `CfdpManager/Parameters.fppi`, included by the model.
A changed value is written to the engine at the start of the next cycle and applies to transactions started after that.

| Parameter | Effect | Range handling |
|---|---|---|
| `LocalEid` | `config.local_eid` | |
| `OutgoingFileChunkSize` | `config.outgoing_file_chunk_size` | clamped to 1 and the File Data capacity of `MaxPduSize` |
| `RxCrcCalcBytesPerCycle` | `config.rx_crc_calc_bytes_per_wakeup` | 0 is replaced by `R2CrcChunkSize` |
| `PostInactivitySendRetries` | Unsupported: no effect | a non-default value raises `ConfigUnsupported` |
| `FileInDefault*` | Arguments of `fileIn` transfers | channel at or above `NumChannels` fails the request |
| `ChannelConfig[ch].ack_limit`, `ack_timer`, `inactivity_timer`, `move_dir` | `channels[ch].config` | |
| `ChannelConfig[ch].max_outgoing_pdus_per_cycle` | Enforced in the shim's `CF_CFDP_MsgOutGet` | 0 sends nothing, as in `CfdpManager` |
| `ChannelConfig[ch].nack_limit` | Unsupported: the engine bounds NAK rounds with `ack_limit` | a value other than `ack_limit` raises `ConfigUnsupported` |
| `ChannelConfig[ch].dequeue_enabled` | Unsupported: the engine always dequeues | `DISABLED` raises `ConfigUnsupported` |
| `ChannelConfig[ch].tmp_dir`, `fail_dir` | `config.tmp_dir`, `config.fail_dir` from channel 0 | a channel that differs from channel 0 raises `ConfigUnsupported` |
| `ChannelConfig[ch].rx_dir`, `rx_keep_incomplete` | Enforced by the wrapper and shim, section 3.6 | |

`ConfigUnsupported` is raised once per change of the offending value.

**Table 2 - Commands**

Names, opcodes and arguments are `CfdpManager/Commands.fppi`, included by the model.
The engine has no command layer once `cf_cmd.c` is left out, so the wrapper performs each command with the engine function or field that `cf_cmd.c` uses.

| Command | Engine call or field | `cf_cmd.c` function mirrored |
|---|---|---|
| `SendFile` | `CF_CFDP_TxFile` | `CF_TxFileCmd` |
| `PlaybackDirectory` | `CF_CFDP_PlaybackDir` | `CF_PlaybackDirCmd` |
| `PollDirectory`, `StopPollDirectory` | `channels[ch].config.polldir[pollId]` | table load |
| `SetChannelFlow` | `channels[ch].stat.frozen` | `CF_FreezeCmd`, `CF_ThawCmd` |
| `SuspendResumeTransaction` | `CF_FindTransactionBySequenceNumber`, `flags.com.suspended` | `CF_DoSuspRes` |
| `CancelTransaction` | `CF_CFDP_CancelTransaction` | `CF_CancelCmd` |
| `AbandonTransaction` | `CF_CFDP_FinishTransaction` | `CF_AbandonCmd` |
| `ResetCounters` | `channels[ch].stat.counters` | `CF_ResetCountersCmd` |

**Table 3 - Telemetry**

Channel names, identifiers and types are `CfdpManager/Telemetry.fppi`, included by the model.
`ChannelTelemetry[ch]` is written every cycle; the `PRM_` channels mirror parameters on change.

| `ChannelTelemetry` field | Source |
|---|---|
| `sentPdu`, `sentFileDataBytes`, `sentNakSegmentRequests`, `recvPdu`, `recvFileDataBytes`, `recvNakSegmentRequests` | `channels[ch].stat.counters.sent`, `.recv` |
| `recvErrors`, `recvDropped`, `recvSpurious` | `counters.recv.error`, `.dropped`, `.spurious` (16-bit in the engine) |
| `faultFileOpen`, `faultFileRead`, `faultFileSeek`, `faultFileWrite`, `faultDirectoryRead`, `faultCrcMismatch`, `faultAckLimit`, `faultInactivityTimer` | `counters.fault` (16-bit in the engine) |
| `faultFileRename`, `faultFileSizeMismatch` | counted by the shim from the CF event identifiers of those faults |
| `faultNakLimit` | always 0; the engine counts NAK exhaustion in `faultAckLimit` |
| `recvEofCanceled`, `sentEofCanceled`, `faultRxEofError`, `faultTxEofError` | counted per EOF PDU by the wrapper in `dataIn` and by the shim in `CF_CFDP_Send` |
| `queueFree`, `queueTxActive`, `queueTxWaiting`, `queueRx`, `queueHistory` | lengths of the channel's engine queues |
| `playbackCounter`, `pollCounter` | busy playback and poll slots of the channel |

### 3.5 Port Handlers

#### run1Hz
Admitted when the engine is ready. It writes changed parameters to the engine configuration, starts queued `fileIn` requests, calls `CF_CFDP_CycleEngine`, raises `EngineEventsSuppressed` if the cycle's limit was passed, and writes telemetry.
A `fileIn` request the engine refuses raises `SendFileInitiateFail` and reports `STATUS_ERROR` on `fileDoneOut`.

#### dataIn
Admitted when the engine is ready and the buffer passes Table 5; otherwise `RxBufferDropped` or `EngineNotReady` is raised.
It starts the engine decoder on the PDU octets with `CF_CFDP_DecodeStart`, calls `CF_CFDP_ReceivePdu` for the channel, applies the receive policy of section 3.6 to the transaction the PDU belongs to, and returns the buffer on `dataInReturn` in every case.

**Table 5 - Received buffer admission**

| Check | Drop reason |
|---|---|
| Size at least the packet descriptor plus the 4-octet fixed PDU header | `TOO_SHORT` |
| Packet descriptor is `FW_PACKET_FILE` | `NOT_FILE_PACKET` |
| PDU size at most `MaxPduSize` | `TOO_LONG` |
| Version field is 1 | `BAD_VERSION` |
| CRC flag is 0 | `CRC_FLAG` |
| Large-file flag is 0 | `LARGE_FILE_FLAG` |
| Header length plus data-length field equals the PDU size | `LENGTH_MISMATCH` |

The engine does not check the version or the CRC flag; these checks keep `CfdpManager`'s header validation.

#### dataReturnIn
Always admitted. It forwards the buffer to `bufferDeallocate` of the same index.

#### fileIn
Admitted when the engine is ready, offset and length are zero, the names fit `MaxFilePathSize` and the request queue has room. It queues the request and returns the acceptance status.

#### pingIn
Always admitted. It returns the key on `pingOut`.

#### Commands
Each command is admitted when the engine is ready and its channel, poll slot and interval arguments are in range, else it raises the Table 4 event and responds `VALIDATION_ERROR`. It performs the Table 2 engine call and responds `OK`, or `EXECUTION_ERROR` when the engine refuses or the transaction or poll slot is in the wrong state.

### 3.6 Shim

The shim is the engine's only way out of the component.

| Engine call | Shim behavior |
|---|---|
| `CF_CFDP_MsgOutGet` | Returns null when the channel is frozen, the transaction suspended, or `max_outgoing_pdus_per_cycle` reached; else gets a `MaxPduSize` buffer from `bufferAllocate`, raising `BuffersExhausted` and returning null if none. Null ends the channel's sending for the cycle. |
| `CF_CFDP_Send` | Writes the `FW_PACKET_FILE` descriptor before the PDU, sets the buffer size, sends on `dataOut`, counts the PDU. |
| `CF_CFDP_ReceiveMessage` | Nothing; PDUs enter through `dataIn`. |
| `CFE_EVS_SendEvent` | Formats the text with `vsnprintf` into 160 octets, replaces non-printable octets, raises `EngineError`, `EngineInfo` or `EngineDebug` up to `EngineEventsPerCycle` (8) per cycle, counts the rest. |
| End-of-transaction packet (`CFE_SB_TransmitBuffer` of `CF_EOT_TLM_MID`) | Raises the Table 4 transfer event and, for a `fileIn` transaction, `fileDoneOut`. |
| Housekeeping and other software-bus calls | Nothing; `CFE_SB_CreatePipe` and `CFE_SB_SubscribeLocal` return success. |
| `OS_OpenCreate`, `OS_read`, `OS_write`, `OS_lseek`, `OS_close` | `Os::File` in a table of `CF_NUM_TRANSACTIONS` handles. `OS_lseek` to the end fails above 2^31 - 1 octets and raises `TxFileTooLarge`. `OS_lseek` and `OS_write` fail when the position would pass the receive limit of CFCFDP-027. |
| `OS_mv`, `OS_remove`, `OS_FileOpenCheck` | `Os::FileSystem`, after the receive policy below. |
| `OS_DirectoryOpen`, `OS_DirectoryRead`, `OS_DirectoryClose` | `Os::Directory` in a table sized for every playback and poll slot. An entry whose source or destination path would exceed `MaxFilePathSize` is skipped with `PlaybackSourcePathTooLong` or `PlaybackDestinationPathTooLong`; the destination directory is that of the playback whose directory handle matches. |
| `CFE_TIME_GetTime`, `CFE_ES_PerfLog*`, `OS_TaskDelay`, counting semaphores | Time from `timeCaller`; the rest do nothing. |
| `CF_Assert` | `FW_ASSERT`. |

**Receive policy.** The shim finds the receive transaction of a path by comparing it with `CF_CFDP_GetTempName` of each active receive transaction, a loop bounded by `CF_NUM_TRANSACTIONS`. A path that matches none is a send-side path and is not subject to the policy.

| Point | Rule |
|---|---|
| `dataIn`, after the Metadata PDU of a transaction is processed | A destination outside a set `rx_dir`, or a declared size above the receive limit, raises `RxDestPathRejected` or `RxFileTooLarge` and ends the transaction with filestore rejection. |
| `OS_mv` of a receive temporary file | Refused if the destination is outside a set `rx_dir`; this repeats the check for a transaction whose Metadata PDU arrives last. |
| `OS_remove` of a receive temporary file | Skipped with `RxIncompleteFileKept` when `rx_keep_incomplete` is `KEEP`. |

Containment is textual, as in `CfdpManager`: the destination is normalized and must have `rx_dir` as a path prefix; symbolic links are not resolved.

**Assertions.** `CF_Assert` is enabled, so engine invariants are checked as `CfdpManager`'s are.
The receive limit keeps every file offset the engine handles at or below 2^31 - 1, which makes the offset-overflow assertion of `cf_chunk.c` unreachable from a PDU.
The unit test `FuzzReceive` drives random, truncated and field-mutated PDUs through `dataIn` with assertions enabled; an assertion reachable from a PDU is a defect of the shim's admission checks.

### 3.7 Updating the Vendored Tag

1. Replace the files of `cf/` from the new tag and regenerate `cf/SHA256SUMS`.
2. Build. A new cFE or OSAL symbol fails the link; add it to the shim.
3. Compare `cf_cmd.c` and `cf_cfdp_sbintf.c` of the new tag with the previous one and carry changes into Table 2 and the three transport functions.
4. Run the unit tests and the Table 8 system tests; they are the re-validation procedure.

The wrapper reads or writes these engine internals: `CF_AppData.engine`, `config`, `channels[].config`, `channels[].stat`, `seq_num`, `in.rx_pdudata`, `in.decode`, `out`, and `flags.com.suspended` and `history` of a transaction.

## 4. Data Product Format

The component produces no data products.

## 5. Ground Interface

Commands, parameters and telemetry are Tables 1 to 3.

**Table 4 - Events**

Events retained from `CfdpManager` keep their identifier; new events are 0x80 and above.

| Event | Severity | Raised when |
|---|---|---|
| `BuffersExhausted` | WARNING_LO | `bufferAllocate` returned no buffer |
| `InvalidChannel`, `InvalidChannelPoll`, `InvalidPollInterval` | WARNING_LO | A command argument is out of range |
| `TxFileQueued` | ACTIVITY_LO | `SendFile` started a transaction |
| `SendFileInitiateFail` | WARNING_LO | The engine refused a send or playback |
| `UnsupportedSendFileArguments` | WARNING_LO | `fileIn` asked for a partial file |
| `PlaybackInitiated`, `PollDirInitiated`, `PollDirStopped` | ACTIVITY_LO | The command succeeded |
| `PollDirBusy`, `PollDirNotActive` | WARNING_LO | The poll slot is in the wrong state |
| `SetFlowState` | ACTIVITY_LO | `SetChannelFlow` succeeded |
| `TransactionSuspended`, `TransactionResumed` | ACTIVITY_LO | `SuspendResumeTransaction` succeeded |
| `TransactionCanceled`, `TransactionAbandoned`, `ResetCounters` | ACTIVITY_HI | The command succeeded |
| `TransactionNotFound` | WARNING_LO | No transaction matches the command |
| `TxFileTransferCompleted`, `RxFileTransferCompleted` | ACTIVITY_HI | A transaction ended with no error |
| `TxFileTransferFailed`, `RxFileTransferFailed` | WARNING_LO | A transaction ended with an error |
| `RxDestPathRejected` | WARNING_HI | A received destination resolves outside `rx_dir` |
| `RxFileTooLarge` | WARNING_LO | A Metadata PDU declares a size above the receive limit |
| `TxFileTooLarge` | WARNING_HI | A source file is larger than 2^31 - 1 octets |
| `PlaybackSourcePathTooLong`, `PlaybackDestinationPathTooLong` | WARNING_LO | A directory entry was skipped |
| `EngineError`, `EngineInfo`, `EngineDebug` | WARNING_LO, ACTIVITY_LO, DIAGNOSTIC | The engine raised a CF event of that type |
| `EngineEventsSuppressed` | WARNING_LO | More than `EngineEventsPerCycle` engine events in a cycle |
| `EngineInitFailed` | WARNING_HI | `CF_CFDP_InitEngine` failed |
| `EngineNotReady` | WARNING_LO | A request arrived before the engine was initialized |
| `ConfigUnsupported` | WARNING_HI | A Table 1 unsupported value is set |
| `RxIncompleteFileKept` | ACTIVITY_LO | A failed reception's file was kept |
| `RxBufferDropped` | WARNING_LO | A `dataIn` buffer failed Table 5 |

## 6. Example Uses

```mermaid
sequenceDiagram
    participant G as Ground
    participant M as CfCfdpManager
    participant E as CF engine
    participant C as Com stack
    G->>M: SendFile
    M->>E: CF_CFDP_TxFile
    loop each run1Hz
        M->>E: CF_CFDP_CycleEngine
        E->>M: CF_CFDP_MsgOutGet
        M->>C: bufferAllocate
        E->>M: CF_CFDP_Send
        M->>C: dataOut (Metadata, File Data, EOF)
    end
    C->>M: dataIn (EOF-ACK, FIN)
    M->>E: CF_CFDP_ReceivePdu
    E->>M: end-of-transaction packet
    M->>G: TxFileTransferCompleted
```

## 7. Idiosyncrasies

**Table 6 - PDU field values that differ from `CfdpManager`**

Framing, header layout and every other field are the same. The table is closed by the octet-comparison unit tests: a difference not listed fails them.

| PDU | Field | `CfdpManager` | `CfCfdpManager` | CCSDS 727.0-B-5 |
|---|---|---|---|---|
| ACK of EOF | Directive subtype code | 1 | 0 | 0 |
| Metadata, Class 2 | Closure requested | 1 | 0 | 0 in acknowledged mode |
| EOF and FIN with an error condition | Fault-location entity ID TLV length | `sizeof(EntityId)` | smallest that holds the ID | either |

**Other differences a deployment can observe**

| Area | `CfdpManager` | `CfCfdpManager` |
|---|---|---|
| Events | 84 typed events | 28 of them retained with the same identifier; protocol detail arrives as `EngineError`, `EngineInfo`, `EngineDebug` with the CF event identifier and text |
| Reception file | Destination opened directly when Metadata arrives first | Always a temporary file in `tmp_dir`, moved to the destination after the checksum passes; `tmp_dir` needs room for every reception in progress |
| `rx_keep_incomplete = KEEP` | Incomplete file kept at the destination or temporary path | Kept at `<tmp_dir>/<source EID>_<sequence>.tmp`; a later reception with the same source and sequence number overwrites it |
| Temporary names | Per channel | One `tmp_dir`; two channels receiving the same source EID and sequence number at once share a file |
| `tmp_dir`, `fail_dir` | Per channel | Channel 0 value for all channels |
| `nack_limit` | Bounds NAK rounds | No effect; `ack_limit` bounds them and `faultNakLimit` stays 0 |
| `dequeue_enabled` | Gates pending transfers | No effect |
| `PostInactivitySendRetries` | Extra send attempts after inactivity | No effect |
| Largest file | 2^32 - 1 octets | 2^31 - 1 octets sent or received, the engine's signed file offset |
| Zero-length source file | Refused | Sent |
| Instances per process | Any | One |
| Engine storage | From the allocator | From the allocator, `sizeof(CF_AppData_t)`, 351 600 octets at the default configuration on a 64-bit host |
| Linking | Any | Not together with cFE or OSAL |

**Security**

| Item | Statement |
|---|---|
| Untrusted input | `dataIn` buffers. Table 5 and the engine's decoder bound every read by the PDU length. |
| Authentication | None in CFDP; the link and network layers own it. |
| `rx_dir` empty | Receptions may be stored anywhere the process can write, as in `CfdpManager`. Set `rx_dir`. |
| Symbolic links | Not resolved by the containment check, as in `CfdpManager`. |
| Event text | File names from PDUs appear in engine events; non-printable octets are replaced and the rate is capped per cycle. |
| Queue overflow | A PDU burst beyond the queue size asserts, as in `CfdpManager`. |

## 8. Tests

Unit tests are in `test/ut`; system tests are in `test/int`.

**Table 7 - Reference transfers**

Each is run on `CfdpManager` and on `CfCfdpManager` with the same parameters, local entity 42, peer 43, first sequence number, and the same scripted peer PDUs; the emitted PDUs are compared octet by octet in order.

| # | Role | Class | File | Scripted peer behavior |
|---|---|---|---|---|
| R1 | Sender | 1 | 3000 octets | none |
| R2 | Sender | 2 | 3000 octets | ACK of EOF, FIN, complete |
| R3 | Sender | 2 | 3000 octets | NAK of two segments, then ACK of EOF and FIN |
| R4 | Sender | 2 | 3000 octets | cancel command after the first File Data PDU |
| R5 | Receiver | 1 | 3000 octets | Metadata, File Data, EOF |
| R6 | Receiver | 2 | 3000 octets | Metadata, File Data, EOF, ACK of FIN |
| R7 | Receiver | 2 | 3000 octets | second File Data PDU withheld until NAK |
| R8 | Receiver | 2 | 3000 octets | EOF with a wrong checksum |
| R9 | Sender, Receiver | 2 | 100 octets | entity IDs 255, 256, 65535, 65536; sequence numbers 255, 256, 65535, 65536 |

**Table 8 - System tests**

| ID | Title | Requirements | Pass rule |
|---|---|---|---|
| SYS-1 | `CfdpManager` and `CfCfdpManager` cross-wired in one deployment | 001, 002, 005, 033 | Received file SHA-256 equals sent file, both classes, both directions, two channels at once |
| SYS-2 | Two `CfCfdpManager` deployments cross-wired with injected loss | 002, 003, 008 | Class 2 files identical at 0, 5, 10 and 20 percent PDU loss |
| SYS-3 | Ground transfer with fprime-yamcs | 001, 002, 011 | Uplink and downlink files identical, both classes |
| SYS-4 | `FileHandlingCfdp` subtopology with the instance type swapped | 034 | Deployment builds; `SendFile` downlink completes; `test/int` passes |

**Unit tests**

| Test | Requirements |
|---|---|
| `cf-vendor-check`: `cf/` equals `cf/SHA256SUMS` | 039 |
| Dictionary comparison of commands, parameters, telemetry and retained events with `CfdpManager` | 035, 036 |
| Table 7 R1 to R4, R9: emitted octets | 001, 002, 018, 031 |
| Table 7 R5 to R9: emitted octets and stored file | 001, 002, 003, 004, 031, 032 |
| Two channels sending and receiving at once | 005 |
| Directory playback and polling, `move_dir`, `DELETE` | 006, 007, 010 |
| ACK limit, inactivity, zero timers | 008, 009, 015 |
| `fileIn` success, engine refusal, queue full, partial file | 011, 022 |
| Freeze, suspend, resume, cancel, abandon, reset counters, telemetry | 012, 017, 018, 019, 020 |
| `FuzzReceive`: 100 000 random, truncated and mutated PDUs; zero-length File Data; offset plus length overflow | 013 |
| Table 5, one test per row | 028 |
| Over-long playback source and destination entries | 014 |
| Source file of 2^31 octets (sparse) | 016 |
| Command argument validation, wrong-state commands | 023 |
| `rx_dir` at Metadata and at move, `rx_keep_incomplete`, receive limit declared and received | 024, 025, 026, 027 |
| PDU limit per cycle including 0, buffer exhaustion | 029, 030 |
| Completion events, engine event forwarding and cap | 021, 040 |
| Table 1, one test per row including unsupported values | 037, 038, 041 |
| Engine not initialized; file open, read, write, seek, rename errors | 042, 043 |
| Ping, `EngineStorage` | 044 |
