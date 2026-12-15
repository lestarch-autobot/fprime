# Svc::Ccsds::Cfdp::CfCfdpManager

## 1. Introduction

`CfCfdpManager` transfers files with the CCSDS File Delivery Protocol, Class 1 and Class 2.
Its protocol engine is the NASA cFS CF application engine, release `v7.0.2-rc2-oss`, compiled from unmodified source files.
The component presents the ports, commands, parameters and telemetry of `Svc::Ccsds::Cfdp::CfdpManager`, so a topology replaces one with the other by changing the instance type.
It exchanges whole CFDP PDUs with the same octets `CfdpManager` produces and accepts.

## 2. Requirements

| ID | Requirement | Verification |
|---|---|---|
| CFCFDP-001 | The component shall send and receive files using CFDP Class 1. | Unit Test |
| CFCFDP-002 | The component shall send and receive files using CFDP Class 2 with retransmission. | Unit Test |
| CFCFDP-003 | The component shall request retransmission of missing file data with NAK PDUs. | Unit Test |
| CFCFDP-004 | The component shall discard a received file whose checksum does not match. | Unit Test |
| CFCFDP-005 | The component shall run simultaneous transfers on `NumChannels` independent channels. | Unit Test |
| CFCFDP-006 | The component shall send every file of a commanded directory. | Unit Test |
| CFCFDP-007 | The component shall send new files of a polled directory at the commanded interval. | Unit Test |
| CFCFDP-008 | The component shall end a transaction that exceeds its ACK or NAK limit. | Unit Test |
| CFCFDP-009 | The component shall end a transaction idle longer than its inactivity timer. | Unit Test |
| CFCFDP-010 | The component shall move a sent file to `move_dir` when configured, instead of deleting. | Unit Test |
| CFCFDP-011 | The component shall start transfers from both commands and the `fileIn` port. | Unit Test |
| CFCFDP-012 | The component shall freeze and resume a channel on command. | Unit Test |
| CFCFDP-013 | The component shall process any received buffer without raising a FATAL assertion. | Unit Test |
| CFCFDP-014 | The component shall skip a directory entry whose path exceeds `MaxFilePathSize` without asserting. | Unit Test |
| CFCFDP-015 | The component shall accept an `ack_timer` or `inactivity_timer` of zero without asserting. | Unit Test |
| CFCFDP-016 | The component shall refuse to send a file larger than 2^31 - 1 octets. | Unit Test |
| CFCFDP-017 | The component shall suspend, resume, cancel and abandon a transaction on command. | Unit Test |
| CFCFDP-018 | The component shall report per-channel counters in the Table 3 telemetry each cycle. | Unit Test |
| CFCFDP-019 | The component shall report every transfer completion and failure with a Table 4 event. | Unit Test |
| CFCFDP-020 | The component shall report `fileIn` transfer completion on `fileDoneOut`. | Unit Test |
| CFCFDP-021 | The component shall reject a command naming an invalid channel or poll slot. | Unit Test |
| CFCFDP-022 | The component shall store a received file only inside `rx_dir` when `rx_dir` is set. | Unit Test |
| CFCFDP-023 | The component shall keep or delete an incomplete received file per `rx_keep_incomplete`. | Unit Test |
| CFCFDP-024 | The component shall refuse received file data beyond `MaxRxFileSize`. | Unit Test |
| CFCFDP-025 | The component shall drop a received buffer that is not a whole file-packet PDU. | Unit Test |
| CFCFDP-026 | The component shall send at most `max_outgoing_pdus_per_cycle` PDUs per channel per cycle. | Unit Test |
| CFCFDP-027 | The component shall stop sending on a channel when no PDU buffer is available. | Unit Test |
| CFCFDP-028 | The component shall emit PDUs octet-identical to `CfdpManager` for the same transfer. | Unit Test |
| CFCFDP-029 | The component shall accept every PDU `CfdpManager` emits. | Unit Test |
| CFCFDP-030 | The component shall have the ports, commands, parameters and telemetry of `CfdpManager`. | Unit Test |
| CFCFDP-031 | The component shall build the CF engine from source files identical to `v7.0.2-rc2-oss`. | Unit Test |
| CFCFDP-032 | The component shall forward every CF engine event as a Table 4 event. | Unit Test |
| CFCFDP-033 | The component shall apply a changed parameter by the next cycle. | Unit Test |
| CFCFDP-034 | The component shall complete transfers with a `CfdpManager` peer in both directions. | Integration Test |
| CFCFDP-035 | The component shall respond to `pingIn` on `pingOut` with the same key. | Unit Test |

### External References

| Document | Identifier / Revision | Type | Governs |
|---|---|---|---|
| CCSDS File Delivery Protocol (CFDP) | CCSDS 727.0-B-5 | Standard | PDU formats, Class 1 and Class 2 procedures |
| NASA cFS CF application | `nasa/CF` tag `v7.0.2-rc2-oss`, commit `c94f2f3f15db237e117ce7a13c58b4b645b2be39` | Other | protocol engine source, engine events and counters |
| `Svc::Ccsds::Cfdp::CfdpManager` SDD and model | `nasa/fprime` `devel` commit `4558a6e30c8` | ICD | ports, commands, parameters, telemetry, PDU octets |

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
| Engine | `cf/` | 48 files of `nasa/CF` `v7.0.2-rc2-oss`, octet-identical to the tag, listed with SHA-256 in `cf/SHA256SUMS` |

CF files not vendored are the cFE application shell: `cf_app.c`, `cf_cmd.c`, `cf_cmd_compat.c`, `cf_dispatch.c`, `cf_eds_dispatch.c` and `cf_cfdp_sbintf.c`.
The wrapper replaces them; `cf_cfdp_sbintf.c` is the engine's transport seam and its three functions are implemented in the shim on `Fw::Buffer`.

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
A full message queue asserts for `run1Hz`, `dataIn`, `dataReturnIn` and commands, and drops for `pingIn`, as in `CfdpManager`.

### 3.3 State

| Member | Values | Meaning |
|---|---|---|
| `m_app` | `CF_AppData_t*`, null before `configure` | The CF engine state of this instance, from the configured allocator |
| `m_engineReady` | bool | `CF_CFDP_InitEngine` succeeded |
| `m_fileInQueue` | `Os::Queue` of `fileQueueDepth` requests | `fileIn` requests awaiting the component thread |
| `m_fileInSeq` | transaction sequence numbers | Transactions started from `fileIn`, to route `fileDoneOut` |
| `m_txBuffer[ch]` | `Fw::Buffer` | Buffer of the PDU being encoded on a channel |
| `m_paramsDirty` | bool | A parameter changed since the engine configuration was last written |

The engine reaches its state through the one name `CF_AppData`.
The build defines that name as a call to a shim function that returns the state of the instance currently running, so the engine files stay unmodified and more than one instance can exist.
A process-wide mutex is held while any instance runs engine code, so the current-instance pointer and the engine state have one user at a time.

### 3.4 Configuration and Setup

Engine sizes come from `config/CfCfdpCfg.h`, a C header the engine includes in place of the cFS mission configuration.

```c
#define CF_NUM_CHANNELS 2            /* NumChannels */
#define CF_MAX_PDU_SIZE 1001         /* MaxPduSize */
#define CF_NAK_MAX_SEGMENTS 58       /* NakMaxSegments */
```

Each value has a `static_assert` in the wrapper against the `CfdpCfg.fpp` constant of the same meaning, so the two cannot drift.

```cpp
cfdpManager.configure(allocator, fileQueueDepth);   // same signature as CfdpManager
cfdpManager.cleanup();
```

```fpp
instance cfdpManager: Svc.Ccsds.Cfdp.CfCfdpManager base id 0x1000 queue size 30 stack size 64 * 1024 priority 20
```

Table 1 maps the parameters to the engine configuration. Parameter names, types and defaults are those of `CfdpManager`.

**Table 1 - Parameters**

| Parameter | Engine field | Note |
|---|---|---|
| `LocalEid` | `config.local_eid` | |
| `OutgoingFileChunkSize` | `config.outgoing_file_chunk_size` | |
| `RxCrcCalcBytesPerCycle` | `config.rx_crc_calc_bytes_per_wakeup` | |
| `PostInactivitySendRetries` | none | Accepted and telemetered; the engine has no equivalent |
| `FileInDefault*` | wrapper | Arguments of `fileIn` transfers |
| `ChannelConfig[ch].ack_limit`, `nack_limit`, `ack_timer`, `inactivity_timer`, `dequeue_enabled`, `move_dir`, `max_outgoing_pdus_per_cycle` | `channels[ch].config` | |
| `ChannelConfig[0].tmp_dir`, `fail_dir` | `config.tmp_dir`, `config.fail_dir` | One per engine; channel 0 is used, a differing channel raises `ChannelConfigUnsupported` |
| `ChannelConfig[ch].rx_dir`, `rx_keep_incomplete` | shim | Enforced in the file-move and file-remove calls of the shim |

**Table 2 - Commands**

The command set is `CfdpManager/Commands.fppi`, included by the model.

| Command | Engine call |
|---|---|
| `SendFile` | `CF_CFDP_TxFile` |
| `PlaybackDirectory` | `CF_CFDP_PlaybackDir` |
| `PollDirectory`, `StopPollDirectory` | writes `channels[ch].config.polldir[pollId]` |
| `SetChannelFlow` | writes `channels[ch].stat.frozen` |
| `SuspendResumeTransaction` | finds the transaction, writes `flags.com.suspended` |
| `CancelTransaction` | finds the transaction, `CF_CFDP_CancelTransaction` |
| `AbandonTransaction` | finds the transaction, `CF_CFDP_FinishTransaction` |
| `ResetCounters` | clears `channels[ch].stat.counters` |

**Table 3 - Telemetry**

The channel set is `CfdpManager/Telemetry.fppi`, included by the model.
`ChannelTelemetry[ch]` is copied from `channels[ch].stat` each cycle.
`recvEofCanceled`, `sentEofCanceled`, `faultRxEofError` and `faultTxEofError` have no engine counter; the wrapper counts them from end-of-transaction reports.

### 3.5 Port Handlers

#### run1Hz
Admitted when the engine is ready. It writes changed parameters to the engine configuration, starts queued `fileIn` requests, calls `CF_CFDP_CycleEngine` and writes telemetry.

#### dataIn
Admitted for a buffer that holds the `FW_PACKET_FILE` descriptor and one to `MaxPduSize` PDU octets; anything else raises `RxBufferDropped`. It passes the PDU to `CF_CFDP_ReceivePdu` for the channel and returns the buffer on `dataInReturn`.

#### dataReturnIn
Always admitted. It forwards the buffer to `bufferDeallocate` of the same index.

#### fileIn
Admitted when offset and length are zero and the request queue has room. It queues the request and returns the acceptance status.

#### pingIn
Always admitted. It returns the key on `pingOut`.

#### Commands
Each command is admitted when its channel, poll slot and interval arguments are in range, else it raises the Table 4 event and responds `VALIDATION_ERROR`. It performs the Table 2 engine call and responds `OK`, or `EXECUTION_ERROR` when the engine refuses.

#### Engine callbacks (shim)
`CF_CFDP_MsgOutGet` obtains a buffer from `bufferAllocate` unless the channel is frozen, the transaction suspended or the cycle limit reached, and `CF_CFDP_Send` writes the descriptor and sends it on `dataOut`.
`CFE_EVS_SendEvent` raises `EngineError`, `EngineInfo` or `EngineDebug`, and the end-of-transaction packet raises the transfer event and `fileDoneOut`.

## 4. Data Product Format

The component produces no data products.

## 5. Ground Interface

Commands, parameters and telemetry are Tables 1 to 3.

**Table 4 - Events**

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
| `RxFileTooLarge` | WARNING_LO | Received data would pass `MaxRxFileSize` |
| `RxIncompleteFileKept` | ACTIVITY_LO | A failed reception's file was kept |
| `RxBufferDropped` | WARNING_LO | A `dataIn` buffer was not a whole file-packet PDU |
| `ChannelConfigUnsupported` | WARNING_HI | A channel's `tmp_dir` or `fail_dir` differs from channel 0 |
| `EngineInitFailed` | WARNING_HI | `CF_CFDP_InitEngine` failed |
| `EngineError`, `EngineInfo`, `EngineDebug` | WARNING_LO, ACTIVITY_LO, DIAGNOSTIC | The engine raised a CF event of that type |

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

Differences from `CfdpManager` that a deployment can observe.

| Area | `CfdpManager` | `CfCfdpManager` |
|---|---|---|
| Protocol events | About 70 typed events | `EngineError`, `EngineInfo`, `EngineDebug` carrying the CF event identifier and text |
| Reception file | Destination opened directly when Metadata arrives first | Always a temporary file in `tmp_dir`, moved to the destination after the checksum passes |
| `rx_dir` rejection | Transaction ends when Metadata is handled | Transaction ends when the file would be moved; no octet is written outside `tmp_dir` before that |
| `rx_keep_incomplete = KEEP` | Incomplete file kept at the destination or temporary path | Incomplete file kept at its temporary path `<tmp_dir>/<source EID>_<sequence>.tmp` |
| `tmp_dir`, `fail_dir` | Per channel | Channel 0 value for all channels |
| `PostInactivitySendRetries` | Extra send attempts after inactivity | No effect |
| Largest file sent | `FileSize` maximum, 2^32 - 1 | 2^31 - 1, the engine's signed file offset |
| Engine storage | From the allocator, sized at run time | From the allocator, 351 600 octets at the default configuration |

| Out of scope | Owner |
|---|---|
| Authentication of PDU sources | Link and network layers |
| CRC-present, large-file and segment-metadata PDUs | Not supported by CF `v7.0.2-rc2-oss`; such PDUs are dropped |

## 8. Tests

Unit tests are in `test/ut`; integration tests are in `test/int`.

| ID | Title | Requirements | Pass rule |
|---|---|---|---|
| SYS-1 | Old-to-new and new-to-old transfer in one deployment | 028, 029, 034 | Received file SHA-256 equals sent file, both classes, both directions |
| SYS-2 | New-to-new cross-wire with injected loss | 002, 003, 008 | Class 2 files identical at 0 to 20 percent PDU loss |
| SYS-3 | Ground transfer with fprime-yamcs | 001, 002, 034 | Uplink and downlink files identical, both classes |

Unit-test list:

| Test | Requirements |
|---|---|
| Vendored file hashes equal `cf/SHA256SUMS` and the tag | 031 |
| Model dictionaries equal those of `CfdpManager` | 030 |
| Class 1 send, PDU octets compared with `CfdpManager` | 001, 028 |
| Class 2 send with NAK and FIN, PDU octets compared with `CfdpManager` | 002, 003, 028 |
| Class 1 and Class 2 receive of PDUs recorded from `CfdpManager` | 001, 002, 029 |
| Receive with checksum mismatch | 004 |
| Two channels transferring at once | 005 |
| Directory playback and polling | 006, 007, 010 |
| ACK limit, NAK limit, inactivity | 008, 009 |
| `fileIn` success, failure and queue full | 011, 020 |
| Freeze, suspend, resume, cancel, abandon, reset counters | 012, 017, 018 |
| Random and truncated PDUs, 100 000 buffers | 013, 025 |
| Over-long playback paths, zero timers, oversize source file | 014, 015, 016 |
| Command argument validation | 021 |
| `rx_dir` containment, `rx_keep_incomplete`, `MaxRxFileSize` | 022, 023, 024 |
| PDU throttle and buffer exhaustion | 026, 027 |
| Engine event forwarding and completion events | 019, 032 |
| Parameter update, ping | 033, 035 |
