# Svc::Ccsds::Cfdp::CfCfdpManager

## 1. Introduction

`CfCfdpManager` transfers files with the CCSDS File Delivery Protocol, Class 1 and Class 2.
Its protocol engine is the NASA cFS CF application engine, release `v7.0.2-rc2-oss`, compiled from unmodified source files.
The component presents the ports, commands, parameters and telemetry of `Svc::Ccsds::Cfdp::CfdpManager`, so a topology replaces one with the other by changing the instance type and the name of the schedule port, `run` in place of `run1Hz`.
It adds to that interface the rate of the schedule port (an argument of `configure`), the `fileAnnounce` port and the `ChannelPeers` parameter; each is optional and its default is the behavior of `CfdpManager`.
It frames PDUs as `CfdpManager` does and interoperates with it; the PDU field values that differ in the Table 7 reference transfers are listed in Table 6.

## 2. Requirements

| ID | Requirement | Verification | Design |
|---|---|---|---|
| CFCFDP-001 | The component shall send and receive files using CFDP Class 1 per CCSDS 727.0-B-5. | Unit Test, System Test | 3.1 (engine), 3.5 |
| CFCFDP-002 | The component shall send and receive files using CFDP Class 2 per CCSDS 727.0-B-5. | Unit Test, System Test | 3.1 (engine), 3.5 |
| CFCFDP-003 | The component shall request retransmission of missing file data with NAK PDUs. | Unit Test | 3.1 (engine), 3.6 |
| CFCFDP-004 | The component shall report a reception whose checksum does not match as failed and not store it at its destination path. | Unit Test | 3.1 (engine), 3.6 |
| CFCFDP-005 | The component shall run at least one send and one receive transfer at once on each of `NumChannels` channels. | Unit Test, System Test | 3.2, 3.3, 3.4 |
| CFCFDP-006 | The component shall send every regular file of a commanded directory. | Unit Test | Table 2, 3.6 |
| CFCFDP-007 | The component shall send each file present in a polled directory every commanded interval and remove it from the directory after a successful transfer. | Unit Test | Table 2, 3.6 |
| CFCFDP-008 | The component shall end, as failed, a transaction whose ACK timer expires `ack_limit` times. | Unit Test | Table 1 |
| CFCFDP-009 | The component shall end, as failed, a transaction idle longer than `inactivity_timer`. | Unit Test | Table 1 |
| CFCFDP-010 | The component shall move a sent file requested with `DELETE` to `move_dir` when `move_dir` is set, else delete it. | Unit Test | Table 1 |
| CFCFDP-011 | The component shall start transfers from the `SendFile` command and from the `fileIn` port. | Unit Test, System Test | Table 2, 3.5 |
| CFCFDP-012 | The component shall send no PDU on a channel while it is frozen by `SetChannelFlow`. | Unit Test | Table 2, 3.6 |
| CFCFDP-013 | The component shall process any received buffer without raising a FATAL assertion. | Unit Test | 3.5, Table 4 |
| CFCFDP-014 | The component shall skip and report a playback or poll entry whose source or destination path is longer than `MaxFilePathSize` - 1 characters, and continue with the remaining entries. | Unit Test | 3.6, Table 5 |
| CFCFDP-015 | The component shall treat an `ack_timer` or `inactivity_timer` of zero as expired on the first cycle after it is armed. | Unit Test | Table 1 |
| CFCFDP-016 | The component shall refuse a source file larger than 2^31 - 1 octets without sending a PDU, reporting success, or deleting or moving the file, whether started by command, `fileIn`, playback or polling. | Unit Test | 3.6 |
| CFCFDP-017 | The component shall stop sending PDUs for a suspended transaction until it is resumed. | Unit Test | Table 2, 3.6 |
| CFCFDP-018 | The component shall end a canceled transaction with the protocol close-out PDUs. | Unit Test | Table 2 |
| CFCFDP-019 | The component shall end an abandoned transaction without sending a PDU. | Unit Test | Table 2, 3.6 |
| CFCFDP-020 | The component shall report the Table 3 counters of each channel every cycle. | Unit Test | Table 3 |
| CFCFDP-021 | The component shall report every transfer completion and failure with a Table 5 transfer event. | Unit Test | Table 5 |
| CFCFDP-022 | The component shall report the result of each accepted `fileIn` request on `fileDoneOut`. | Unit Test | 3.5 |
| CFCFDP-023 | The component shall reject, with `VALIDATION_ERROR` and a Table 5 event, a command whose channel is at or above `NumChannels` (except `ResetCounters` with channel `0xFF`, which resets every channel, as in `CfdpManager`), whose poll slot is at or above `MaxPollingDirPerChan`, or whose poll interval is zero. | Unit Test | Table 2, Table 5 |
| CFCFDP-024 | The component shall move a received file to its destination only when the destination resolves inside `rx_dir`, when `rx_dir` is set. | Unit Test | Table 1, 3.6 |
| CFCFDP-025 | The component shall end, as failed, a reception whose destination resolves outside a set `rx_dir` when its Metadata PDU is processed. | Unit Test | Table 1, 3.6 |
| CFCFDP-026 | The component shall leave the temporary file of a failed reception in `tmp_dir` when `rx_keep_incomplete` is `KEEP`, else delete it. | Unit Test | Table 1, 3.6 |
| CFCFDP-027 | The component shall end, as failed, a reception whose declared or received size exceeds the lesser of `MaxRxFileSize` and 2^31 - 1 octets. | Unit Test | 3.5, 3.6 |
| CFCFDP-028 | The component shall drop and report a received buffer that fails a Table 4 admission check. | Unit Test | Table 4 |
| CFCFDP-029 | The component shall send at most `max_outgoing_pdus_per_cycle` PDUs per channel per cycle. | Unit Test | Table 1, 3.6 |
| CFCFDP-030 | The component shall defer a PDU to a later cycle, without failing the transaction, when no buffer is available. | Unit Test | 3.6 |
| CFCFDP-031 | The component shall emit PDUs octet-identical to `CfdpManager` in the Table 7 reference transfers, except the Table 6 fields. | Unit Test | 3.6, Table 6 |
| CFCFDP-032 | The component shall complete reception of the Table 7 reference transfers from PDUs recorded from `CfdpManager`. | Unit Test | 3.5, Table 4 |
| CFCFDP-033 | The component shall complete transfers with a `CfdpManager` peer in both directions and both classes. | System Test | 3.1, section 7 |
| CFCFDP-034 | A topology with one `CfdpManager` instance shall build and run with `CfCfdpManager` substituted for it with no other change. | System Test | 3.2, Tables 1 to 3 and 5 |
| CFCFDP-035 | The commands, parameters and telemetry channels shall have the names, identifiers, types and defaults of `CfdpManager`. | Unit Test | Tables 1 to 3 |
| CFCFDP-036 | Each event retained from `CfdpManager` shall have its name, identifier, arguments and severity. | Unit Test | Table 5 |
| CFCFDP-037 | Each parameter shall have the observable effect stated in Table 1. | Unit Test | Table 1 |
| CFCFDP-038 | The component shall report a parameter value Table 1 marks unsupported, and continue. | Unit Test | Table 1 |
| CFCFDP-039 | The `cf/` source files shall be octet-identical to `nasa/CF` commit `c94f2f3f15db237e117ce7a13c58b4b645b2be39`. | Inspection | 3.1, 3.7 |
| CFCFDP-040 | The component shall report each CF engine event with its CF event identifier, at most `EngineEventsPerCycle` (8, `Types.fpp`) per cycle. | Unit Test | 3.6, Table 5 |
| CFCFDP-041 | The component shall apply a changed parameter no later than the next cycle. | Unit Test | 3.4, Table 1 |
| CFCFDP-042 | The component shall report an engine initialization failure and reject commands, `fileIn` requests and received buffers until initialized. | Unit Test | 3.3, 3.4, 3.5 |
| CFCFDP-043 | The component shall end, as failed, a transfer on a file open, read, write, seek or rename error. | Unit Test | 3.6 |
| CFCFDP-044 | The component shall respond to `pingIn` on `pingOut` with the same key. | Unit Test | 3.2, 3.5 |
| CFCFDP-045 | The component shall move the source file of a playback or poll transfer that fails after its source file was opened to `fail_dir` when `fail_dir` is set, else leave it in place; a transfer whose source file cannot be opened, is already open, cannot be sought or is too large shall leave the file in place. | Unit Test | Table 1, 3.5, section 7 |
| CFCFDP-046 | The component shall hold the state of the engine in at most 512 KiB of storage at the default configuration. | Unit Test | 3.4 |
| CFCFDP-047 | The component shall time `ack_timer`, `inactivity_timer`, the hold of a finished transaction and the poll interval in seconds when its `run` port is invoked at the rate, in cycles per second, given to `configure`. | Unit Test, System Test | 3.4, 3.5, SYS-5 |
| CFCFDP-048 | The component shall announce on `fileAnnounce` the destination path of each file it receives and stores, once, after the move of the file to its destination has succeeded. | Unit Test | 3.2, 3.5 (`dataIn`) |
| CFCFDP-049 | The component shall, on a channel bound to a remote entity by `ChannelPeers`, start no send to another entity and drop a received PDU of another entity: it shall refuse such a send request, and stop a poll, a playback and a send that has sent no PDU, accepted before the binding, each with `ChannelEntityMismatch`. | Unit Test | Table 1, Table 4, 3.5 |
| CFCFDP-050 | The component shall take the number of channels from `NumChannels` and the configuration files named in section 3.4, with no value in component source that fixes it. | Unit Test, Inspection | 3.4 |
| CFCFDP-051 | The component shall raise each event of the vendored CF engine sources as an F Prime event of its own, with the arguments of the engine event as typed event arguments, and shall forward as text an engine event it has no such event for. | Unit Test | 3.6, Table 5a |

Hardware I/O: not applicable. The component touches no hardware; files go through `Os::File`, `Os::FileSystem` and `Os::Directory`, and PDUs through the buffer ports, so there is no hardware I/O constraint to require.
The Design column names the section or table of this document that holds the design of the requirement; "engine" is the vendored CF engine of section 3.1.

CFCFDP-039 covers the content of the 48 files taken from the tag and of its `LICENSE`, not their file modes; `cf/.clang-format` and `cf/SHA256SUMS` are additions. Origin, license and copyright of the tree are in `ATTRIBUTION.md`.
It is verified by inspection because it is a property of the source tree: the `cf-vendor-check` test compares `cf/` with `cf/SHA256SUMS` and `cf/SHA256SUMS` with the digest held in `VendorCheck.cmake`, and the delivery record compares it with a fresh clone of the commit.

### External References

| Document | Identifier / Revision | Type | Governs |
|---|---|---|---|
| CCSDS File Delivery Protocol (CFDP) | CCSDS 727.0-B-5 | Standard | PDU formats, Class 1 and Class 2 procedures |
| NASA cFS CF application | `nasa/CF` tag `v7.0.2-rc2-oss`, commit `c94f2f3f15db237e117ce7a13c58b4b645b2be39` | Other | protocol engine source, engine events and counters |
| `Svc::Ccsds::Cfdp::CfdpManager` SDD and model | `nasa/fprime` `devel` commit `61a345ae931` | ICD | ports, commands, parameters, telemetry, PDU framing |

## 3. Design

### 3.1 Component Diagram

```
                                          ┌──────────────────────────┐
                          run : Svc.Sched ▢                          ▢ pingOut : Svc.Ping
                        pingIn : Svc.Ping ▢                          ▢ dataOut[NumChannels] : Fw.BufferSend
      dataIn[NumChannels] : Fw.BufferSend ▢      CfCfdpManager       ▢ bufferAllocate[NumChannels] : Fw.BufferGet
dataReturnIn[NumChannels] : Fw.BufferSend ▢         (active)         ▢ bufferDeallocate[NumChannels] : Fw.BufferSend
             fileIn : Svc.SendFileRequest ▢                          ▢ dataInReturn[NumChannels] : Fw.BufferSend
                                          │                          ▢ fileDoneOut : Svc.SendFileComplete
                                          │                          ▢ fileAnnounce : Svc.FileAnnounce
                                          └──────────────────────────┘
   Special ports: command, event, telemetry, time, parameter get/set
```

The component is three layers. Only the first two are new code.

| Layer | Location | Content |
|---|---|---|
| Wrapper | `CfCfdpManager.cpp/.hpp` | F Prime handlers, command logic, parameter push, telemetry, events |
| Shim | `Shim/` | The cFE and OSAL declarations and functions the engine uses, implemented on `Os::` and the wrapper |
| Engine | `cf/` | 48 source files of `nasa/CF` `v7.0.2-rc2-oss` and its `LICENSE`, octet-identical to the tag, hashed in `cf/SHA256SUMS` |

`cf/.clang-format` and `cf/SHA256SUMS` are the two files in `cf/` that are not from the tag; `.clang-format` disables formatting so no tool rewrites the engine. `VendorCheck.cmake` holds the digest of each.
The CF files not vendored are the cFE application shell: `cf_app.c`, `cf_cmd.c`, `cf_cmd_compat.c`, `cf_dispatch.c`, `cf_eds_dispatch.c`, `cf_cfdp_sbintf.c`, and the headers only they use; the default configuration table `fsw/tables/cf_def_config.c`; and the EDS variants `config/eds_cf_*.h`. The tag's unit tests (`unit-test/`), documentation (`docs/`), EDS (`eds/`), cFS build files and repository files are not vendored either: 49 of the tag's 140 files are.
The wrapper replaces them. Six vendored configuration headers (`cf/config/default_cf_interface_cfg_values.h`, `default_cf_internal_cfg_values.h`, `default_cf_platform_cfg.h`, `default_cf_tbl.h`, `default_cf_tbldefs.h`, `default_cf_tblstruct.h`) are not compiled: `Shim/` supplies the configuration; they are kept as the upstream defaults the shim values are compared with. `cf_cfdp_sbintf.c` is the engine's transport seam; the shim implements its three functions on `Fw::Buffer`.

### 3.2 Ports

| Name | Kind | Type | Purpose |
|---|---|---|---|
| `run` | async input | `Svc.Sched` | Cycles the engine once. Invoked at the rate given to `configure` (section 3.4); `run1Hz` in `CfdpManager` |
| `pingIn` | async input, drop | `Svc.Ping` | Health ping |
| `pingOut` | output | `Svc.Ping` | Health ping reply |
| `dataOut` | output [NumChannels] | `Fw.BufferSend` | PDU toward the remote entity |
| `dataReturnIn` | async input [NumChannels] | `Fw.BufferSend` | Sent PDU buffer coming back |
| `bufferAllocate` | output [NumChannels] | `Fw.BufferGet` | Gets a buffer for an outgoing PDU |
| `bufferDeallocate` | output [NumChannels] | `Fw.BufferSend` | Frees an outgoing PDU buffer |
| `dataIn` | guarded input [NumChannels] | `Fw.BufferSend` | PDU from the remote entity; queued for the component thread on the internal port `pduIn` |
| `dataInReturn` | output [NumChannels] | `Fw.BufferSend` | Returns the received buffer |
| `fileIn` | guarded input | `Svc.SendFileRequest` | File send request from a component |
| `fileDoneOut` | output | `Svc.SendFileComplete` | Result of a `fileIn` request |
| `fileAnnounce` | output | `Svc.FileAnnounce` | Destination path of a file received and stored, as `Svc.FileUplink` announces it; not in `CfdpManager`. May be left unconnected |

`fileIn` is guarded because its caller needs the acceptance status synchronously; the request is queued and started on the component thread.
`dataIn` is guarded and does no engine work: under the component guard it reads the number of queued messages and either queues the buffer on the internal port `pduIn` or records it in a list of 32 buffers held for return.
Received PDUs may hold all of the queue except a reserve of one quarter of its depth, and no fewer than 4 messages, which is left to `run`, `dataReturnIn`, `pingIn` and commands; a burst of PDUs of up to the queue depth less the reserve, plus the 32 buffers held for return, therefore cannot make the next message of another port find the queue full.
The component thread returns the held buffers on `dataInReturn`, each with `RxBufferDropped` reason `QUEUE_FULL`, before it handles the next `pduIn` or `run` message, and in `cleanup()`. `cleanup()` does not return buffers still queued on `pduIn`: the deployment stops the senders of `dataIn` and lets the component thread empty its queue before it stops the thread. `dataIn` never calls `dataInReturn`: a sender such as `Svc.FprimeRouter` holds its own guard while it calls `dataIn` and takes that guard again in its return port, so a return in its context would deadlock. `dataInReturn` is therefore always called from the component thread, as in `CfdpManager`.
When the list is full the buffer is queued on `pduIn` into the reserve. `pduIn` has an overflow hook that asserts, for a queue that is full as well, as the async `dataIn` of `CfdpManager` does. The topology sizes the queue so that its depth, less the reserve, plus 32 is at least the number of buffers the senders of `dataIn` can have outstanding at once, which their buffer pool bounds; the reserve then stays free for the other ports.
A full message queue still asserts for `run`, `dataReturnIn` and commands, and drops for `pingIn`, as in `CfdpManager`; the topology sizes the queue so that the reserve holds the messages those ports can queue between two dispatches. `run` queues one message a cycle: while a handler runs for `t` seconds, `t * ticksPerSecond` of them. The reserve is therefore at least the longest handler time in seconds times the rate, plus the messages of the other ports; a stall the reserve of 4 takes at one cycle a second (4 s) asserts after 0.4 s at 10 and 40 ms at 100. The longest handler times are a move across file systems, the checksum of `RxCrcCalcBytesPerCycle` octets, and a directory read.

### 3.3 State

| Member | Values | Meaning |
|---|---|---|
| `m_storage` | pointer, null before `configure` | `CfBridge_Storage` from the configured allocator: the engine state `CF_AppData_t` and the bridge state below |
| `m_allocator`, `m_allocatorId` | allocator and memory ID | Used to return `m_storage` at `cleanup` |
| `m_configured` | bool | `configure` was called; it is called once, also after `cleanup` |
| `m_engineReady` | bool | `CF_CFDP_InitEngine` succeeded |
| `m_paramsLoaded` | bool | `loadParameters` has run; before it no `ConfigUnsupported` is raised |
| `m_refused[]`, `m_refusedCount` | 32 entries of channel and `Fw::Buffer`; under the component guard | `dataIn` buffers held for return by the component thread |
| `m_paramsDirty` | atomic bool | A parameter changed since the engine configuration was last written |
| `m_fileInQueue`, `m_fileInQueueDepth` | `Os::Queue` of `fileQueueDepth` requests | `fileIn` requests awaiting the component thread |
| `m_fileInTransactions[]` | `NumChannels * MaxCommandedPlaybackFilesPerChan` entries: in use, channel, sequence number | Transactions started from `fileIn`, to route `fileDoneOut`. A record is matched by channel and sequence number: after the engine's 32-bit sequence counter wraps (2^32 sends of one instance), the end of another send of the channel with the number of a `fileIn` send that is still running is reported as its result |
| `m_txBuffer`, `m_txBufferHeld`, `m_txChannel` | `Fw::Buffer`, bool, channel | Buffer of the one PDU the engine is encoding; returned on `bufferDeallocate` if the engine asks for another before sending, and at `cleanup` |
| `m_engineEventCount` | 0 to `EngineEventsPerCycle`, then counts suppressed | Engine events raised since the start of the last cycle: in it and in the PDUs and commands handled until the next |
| `m_unsupported[]` | per channel: one bit per `CfUnsupportedConfig` value | Unsupported fields already reported |
| `m_files[]`, `m_directories[]` | one slot per transaction and per playback or poll directory | Files and directories the engine has open |
| `s_instance` | static pointer | The instance attached to the engine during an engine call, under the engine lock |
| `s_lockStorage` | static storage of one `Os::Mutex` | The engine lock, constructed in it on first use and never destroyed |
| `m_ticksPerSecond` | 1 or more | Rate of the `run` port given to `configure` (section 3.4) |

Bridge state in `CfBridge_Storage` (`Shim/CfBridge.c`), after `CF_AppData_t app`. The bridge holds no pointer to it: it asks the wrapper for the storage of the instance in the engine (`CfShim_Storage`), so `s_instance` alone says which instance that is:

| Member | Meaning |
|---|---|
| `eot` | The one end-of-transaction packet the engine builds at a time |
| `pending[]` | Per channel: the head of the pending queue the engine may start this cycle, to report a setup failure |
| `extra[]` | Per channel: 32-bit counters accumulated from the engine's 16-bit counters |
| `maxOutgoingPdus[]` | Per channel: PDU limit of the cycle |
| `paused[]`, `pausedBy[]`, `numPaused` | Playbacks made to look full for the rest of a cycle |
| `currentChannel`, `inCycle`, `abandoning` | Context of the engine call in progress |
| `abandoned[]` | Per transaction: held after an Abandon, so `CfBridge_ReceivePdu` gives the engine no PDU of the peer for it; set by Abandon, cleared at the start of the first cycle in which the transaction is no longer held |

All engine entry from ports is on the component thread: every port that reaches the engine is async or the internal port `pduIn`, and `fileIn` and `dataIn` only queue the request or the buffer, or record the buffer for return. `configure`, `loadParameters` (`parametersLoaded`), `cleanup` and the destructor enter the engine on the thread of their caller, under the same process-wide mutex; the deployment calls them before the component task starts and after it has stopped. `cleanup` returns held buffers and reports open `fileIn` transfers through the output ports, so the deployment calls it while the connected components exist; the `cleanup` that the destructor runs for an instance that was not cleaned up is for an idle instance, which holds nothing to return. The destructor also runs `deinit`, as that of `CfdpManager` does. A deployment whose instance has static storage calls `cleanup` and `deinit` before the process exits: the queues are released through the allocator that `Fw::MemAllocatorRegistry` returns, a function-local static that may be destroyed before a static instance is, and a destructor that still has queues to release then aborts the exiting process.
The engine reaches its state through the one name `CF_AppData` (`cf/fsw/src/cf_app.h`).
The build defines `CF_AppData` as `(*CfBridge_AppData())` for the engine and shim sources only, so the state is the allocator's memory and no engine file is edited.
A process may hold several instances. Each instance owns its engine storage. The engine reaches its state through `CF_AppData` and calls the shim without naming an instance, so every handler that enters the engine first attaches its own instance to both, under one process-wide mutex held for that handler. Instances on different threads therefore take turns in the engine, and one instance delays another by at most one handler. The mutex is held over that handler's file operations and its synchronous output port calls, so the delay is the time of the PDUs, directory entries (`DirectoryEntriesPerRead` for each open directory) and checksum octets of one cycle plus the time those file operations and connected components take; the deployment bounds the latter. Instances that can receive the same source entity ID and sequence number need different `tmp_dir`, because the temporary name is made of those two numbers only; so do instances whose `fail_dir` or `move_dir` can hold the same file name.

### 3.4 Configuration and Setup

```cpp
// as CfdpManager, and the rate of the run port
void configure(Fw::MemAllocator& allocator, FwSizeType fileQueueDepth, FwEnumStoreType memId = 0, U32 ticksPerSecond = 1);
void cleanup();
```

```fpp
instance cfdpManager: Svc.Ccsds.Cfdp.CfCfdpManager base id 0x1000 queue size 30 stack size 64 * 1024 priority 20
```

`configure` is called after `init`, before or after the parameters are loaded: called before, as in the `FileHandlingCfdp` subtopology, the engine starts with the values the parameters have before they are loaded, creates that `tmp_dir`, raises no `ConfigUnsupported`, and takes the loaded values when `loadParameters` returns (`parametersLoaded`), before any command or PDU is handled. It asserts when the allocator returns less than `CfBridge_StorageSize()`, when the component queue holds 4 messages or fewer (`dataIn` keeps that many for the other ports, section 3.2), or when it is called twice; an instance is configured once, also after `cleanup`.
**Rate of the `run` port.** `ticksPerSecond` is the number of times the topology invokes `run` in a second: the rate of the rate group the port is connected to. The wrapper gives it to the engine as `ticks_per_second`, the engine's own configuration of its timers (`cf_timer.c`: a timer of `s` seconds counts `s * ticks_per_second` cycles), so every time of Table 1 and of the commands stays in seconds at any rate. Zero asserts. The default, 1, is `CfdpManager`'s 1 Hz.
A rate that is not the rate of the connected rate group scales every timer by the ratio of the two, and nothing in the component can detect it: the value is a fact of the topology, set where the connection is made.
The engine counts a timer in 32 bits of cycles. A time of more than `(2^32 - 1) / ticksPerSecond` seconds (half of that for `ack_timer`, since the engine holds a finished transaction for twice `ack_timer`) is limited to that, about 497 days at 100 cycles a second and 248 days for `ack_timer`, and does not wrap.
What is counted per cycle stays per cycle, and so scales with the rate: `max_outgoing_pdus_per_cycle`, `RxCrcCalcBytesPerCycle`, `EngineEventsPerCycle`, `DirectoryEntriesPerRead`, one pending send started per channel, and the telemetry write. A deployment that raises the rate and wants the same PDUs or checksum octets a second divides those two parameters by the rate.
The engine does each step of a transaction in one cycle, so the times of section 7 that are counted in cycles shrink with the rate: at 10 cycles a second a Class 1 reception holds its place `2 * ack_timer` seconds and about 0.6 s, where at 1 it holds it `2 * ack_timer + 6` seconds.

`CF_CFDP_InitEngine` failure raises `EngineInitFailed` and leaves the engine not ready. With the shim of this component the engine functions it calls cannot fail, so the branch is defensive and no unit test reaches it; the not-ready behavior of CFCFDP-042 is tested before `configure` and after `cleanup`.

**Build.** The engine and the C part of the shim compile as C99 in the component's module; the wrapper and `CfShim.cpp` as C++14. The C++ sources include only `Shim/CfBridge.h` and `Shim/cfe.h`, never an engine header; `Shim/CfBridge.c` is the only new source file of the module that includes engine headers; `test/ut/EngineAccess.c` does so for the unit tests, and the `Shim/cf_*.h` configuration headers forward to the vendored defaults. The engine's `CF_FILENAME_MAX_PATH` is 0 by design (`CFCFDP_MAX_FILE_NAME_SIZE` equals `MaxFilePathSize`), so the precision the engine gives the directory part of a joined name is inactive; the size of the engine's buffer and the length checks of the wrapper (temporary names, playback entries, `move_dir` and `fail_dir` targets) bound those names.
Engine files compile with the F Prime warning set less the warning classes they raise (three; `-Wformat-truncation` with GCC; with Clang `-Wstrict-prototypes` and `-Wnewline-eof`, which the engine headers raise and which are therefore also off for `Shim/CfBridge.c`, and `-Wunused-function` for `cf_codec.c`; `CMakeLists.txt`), since they may not be edited; any other diagnostic still stops the build.
The module defines the engine's `CF_*` symbols and the `CFE_*` and `OS_*` symbols the engine calls, with the shim's meaning. It must not be used in a cFS-hosted deployment, nor in a process that also holds cFE, OSAL or the CF application: a static link fails on the duplicates, but a dynamic loader may bind the engine's calls to the other definition without a diagnostic. With GCC and Clang these symbols have hidden visibility, so a shared object built from the module does not export them.
The unit tests call four of the names the module hides (`CfBridge_AppData`, `CfBridge_StorageSize`, `CFE_EVS_SendEvent`, `CF_CList_Traverse`), so they link with the module as a static library only.
The engine's include path and definitions apply to the C sources only.
Static analysis: the coding-standard scans (JPL-standard CodeQL, cppcheck) see `cf/` as part of the build; findings there are not fixed in place (CFCFDP-039) and are dispositioned against the upstream tag, as for other imported code. `cf/` stays in the security scan, since it parses PDUs.

| Engine build definition | Value | Reason |
|---|---|---|
| `CF_AppData` | `(*CfBridge_AppData())` | Engine state from the allocator |
| `CF_DEBUG_BUILD` | defined | Enables `CF_Assert`; `Shim/assert.h` maps `assert` to `FW_CASSERT`. `Shim/cfe.h` maps `OS_printf` tracing to nothing |

Engine sizes come from `Shim/cf_platform_cfg.h` and the other `Shim/cf_*.h` configuration headers the engine includes by name.
Their values are literals in `config/CfCfdpEngineCfg.h` (`default/config`), because the engine is C, reads macros and tests two of them in `#if`. Each must equal the `CfdpCfg.fpp` constant of the same meaning; a `static_assert` in the wrapper fails the build when one does not.
A project that overrides `CfdpCfg.fpp` with other sizes therefore gets a compile error in this component until its `CfCfdpEngineCfg.h` holds the same values; it overrides that header in its configuration directory, as it does `CfdpCfg.fpp`.

**Number of channels (CFCFDP-050).** No value in the component fixes it. A project that changes `NumChannels` changes, in its configuration: `CFCFDP_NUM_CHANNELS` and `CFCFDP_PER_CHANNEL` in `CfCfdpEngineCfg.h` (the second repeats its argument once per channel for the engine's per-channel lists; a wrong count fails the build in `CfBridge.c`), and `CfDefaultChannelConfig` and `CfDefaultChannelPeers` in `CfCfdpManagerCfg.fpp` (the parameter defaults, one element per channel; a wrong count fails the FPP check). The engine takes 1 to 250 channels (`cf_verify.h`).
Each channel adds its transactions, histories and chunk lists to the engine storage: about 177 000 octets a channel at the other default sizes on x86-64 Linux (about 533 000 octets at 3 channels), so the 512 KiB of CFCFDP-046 is for the default 2. `ChannelConfig` is one parameter with four path strings a channel, and the framework serializes a parameter into `FW_PARAM_BUFFER_MAX_SIZE` octets (`FW_COM_BUFFER_MAX_SIZE`, 512 by default, less the parameter identifier and the packet descriptor): the more channels, the shorter the paths that a value can hold, or the larger that buffer must be. The unit tests need two or more channels (a `static_assert` says so) and were run at 3 channels: all pass but two tests that give every channel the longest `tmp_dir`, which no longer fits the parameter buffer; the storage bound of CFCFDP-046 is checked at the default 2 channels only.
`CfdpManager` is compiled in the same build and fixes `NumChannels` at 2 in its own `Parameters.fppi` (nasa/fprime#6597): until that is resolved there, a build with another value fails in `CfdpManager`, not in this component.

| Engine macro | `CfdpCfg.fpp` constant | Default |
|---|---|---|
| `CF_NUM_CHANNELS` | `NumChannels` | 2 |
| `CF_MAX_PDU_SIZE` | `MaxPduSize` | 1001 |
| `CF_NAK_MAX_SEGMENTS` | `NakMaxSegments` | 58 |
| `CF_PDU_MAX_TLV` | fixed at 4 by `cf_logical_pdu.h`; the wrapper asserts `MaxTlv == 4` | 4 |
| `CF_R2_CRC_CHUNK_SIZE` | `R2CrcChunkSize` | 1024 |
| `CF_FILENAME_MAX_LEN`, `CFE_MISSION_MAX_PATH_LEN`, `CFE_MISSION_MAX_FILE_LEN`, `OS_MAX_PATH_LEN` | `MaxFilePathSize` | 200 |
| `CF_MAX_SIMULTANEOUS_RX` | `MaxSimultaneousRx` | 5 |
| `CF_MAX_COMMANDED_PLAYBACK_FILES_PER_CHAN` | `MaxCommandedPlaybackFilesPerChan` | 10 |
| `CF_MAX_COMMANDED_PLAYBACK_DIRECTORIES_PER_CHAN` | `MaxCommandedPlaybackDirectoriesPerChan` | 2 |
| `CF_MAX_POLLING_DIR_PER_CHAN` | `MaxPollingDirPerChan` | 5 |
| `CF_NUM_TRANSACTIONS_PER_PLAYBACK` | `NumTransactionsPerPlayback` | 5 |
| `CF_NUM_HISTORIES_PER_CHANNEL` | `NumHistoriesPerChannel` | 256 |
| `CF_EntityId_t`, `CF_TransactionSeq_t` | `EntityId`, `TransactionSeq` | `U32` |

`CfBridge_StorageSize()` (`sizeof(CfBridge_Storage)`: `CF_AppData_t` and the bridge state) is the engine storage; the unit test `EngineStorage` records it and fails above 512 KiB at the default configuration.

**Table 1 - Parameters**

Names, types, defaults and order, and so identifiers, are those of `CfdpManager/Parameters.fppi`, followed by `ChannelPeers`. The component has its own `Parameters.fppi` because `CfdpManager`'s gives `ChannelConfig` a default of two elements; here that default is `CfDefaultChannelConfig` of `CfCfdpManagerCfg.fpp`, with the same values. Unit tests compare the two files and the two defaults.
A changed value is written to the engine at the start of the next cycle; the engine reads its configuration live, so running transactions see it too.
`tmp_dir` is the exception: the engine rebuilds temporary names from it, so it is written only while no reception is active. The directory is then created when it does not exist, as the engine does at initialization for the value it starts with.

| Parameter | Field | Engine field | Observable effect | Range handling |
|---|---|---|---|---|
| `LocalEid` | | `config.local_eid` | Source entity ID of sent PDUs; destination ID accepted on receive | a change applies at the next cycle. Sends in progress carry the new source entity ID in their later PDUs, which the peer no longer takes for the same transaction: a Class 2 send ends at its ACK limit, and a Class 1 send is reported complete although the peer stores no file. Receptions in progress are not affected: a PDU of a transaction the engine holds is accepted whatever its destination entity. New transactions addressed to the old entity ID are not accepted. `CfdpManager` behaves the same in the four cases (measured once, no unit test). Change it when no transfer is active |
| `OutgoingFileChunkSize` | | `config.outgoing_file_chunk_size` | Data octets per File Data PDU | 0 is replaced by 1 and a value above `MaxPduSize` by `MaxPduSize`; the engine then limits each File Data PDU to the space left after its header |
| `RxCrcCalcBytesPerCycle` | | `config.rx_crc_calc_bytes_per_wakeup` | Cycles between the last PDU of a Class 2 reception and its FIN | 0 is replaced by `R2CrcChunkSize`; a value above 1 048 576 by 1 048 576, which bounds the checksum work of one cycle. The engine checksums whole chunks of `R2CrcChunkSize` (1024) octets: one cycle checksums the value rounded up to a multiple of `R2CrcChunkSize` |
| `PostInactivitySendRetries` | | none | Unsupported: no effect | a non-default value raises `ConfigUnsupported` with channel 0 |
| `FileInDefaultChannel` | | none | Channel of `fileIn` transfers | a channel at or above `NumChannels` fails the request with `InvalidChannel` and `STATUS_INVALID` |
| `FileInDefaultDestEntityId` | | none | Destination entity of `fileIn` transfers | on a bound channel, an entity other than the bound one fails the request (`ChannelPeers`) |
| `FileInDefaultClass` | | none | Class of `fileIn` transfers | |
| `FileInDefaultKeep` | | none | Whether the source file of a `fileIn` transfer is kept | |
| `FileInDefaultPriority` | | none | Priority of `fileIn` transfers | |
| `ChannelConfig` | `[ch].ack_limit` | `channels[ch].config.ack_limit` | ACK timer expiries before the transaction fails | |
| `ChannelConfig` | `[ch].ack_timer`, `inactivity_timer` | `channels[ch].config` | Seconds before retransmission and before the inactivity failure (CFCFDP-047) | 0 expires on the first cycle after the timer is armed (CFCFDP-015); a value above what the engine counts at the rate is limited (section 3.4) |
| `ChannelConfig` | `[ch].move_dir` | `channels[ch].config.move_dir` | A sent file requested with `DELETE` is moved here after its transfer, or deleted when this is empty; CFCFDP-010 | when `move_dir`, "/" and the file name do not fit `MaxFilePathSize` the move is refused and the source file stays in place; `CfdpManager` deletes it. The engine holds `MaxFilePathSize - 1` characters of `move_dir` and of `fail_dir`: a value of `MaxFilePathSize` characters loses its last one. A target of `MaxFilePathSize - 1` characters that ends in the character the engine marks a cut name with (`$`) is taken as cut and refused |
| `ChannelConfig` | `[ch].max_outgoing_pdus_per_cycle` | none; shim `CF_CFDP_MsgOutGet` | CFCFDP-029 | 0 sends nothing, as in `CfdpManager` |
| `ChannelConfig` | `[ch].nack_limit` | none | Unsupported: the engine bounds NAK rounds with `ack_limit` | a value other than `ack_limit` raises `ConfigUnsupported` |
| `ChannelConfig` | `[ch].dequeue_enabled` | none | Unsupported: the engine always dequeues | `DISABLED` raises `ConfigUnsupported` |
| `ChannelConfig` | `[ch].tmp_dir`, `fail_dir` | `config.tmp_dir`, `config.fail_dir` from channel 0 | Directory of reception temporary files; directory the source file of a playback or poll transfer is moved to when the transfer fails after the file was opened, left in place when this is empty (CFCFDP-045) | a channel that differs from channel 0 raises `ConfigUnsupported`; an empty `tmp_dir` or one longer than `MaxFilePathSize` - 32 (or `FileNameStringSize` - 31 where that is less) is replaced by the default and raises `ConfigUnsupported`; when `fail_dir`, "/" and the file name do not fit `MaxFilePathSize` the move is refused and the file stays in the polled directory |
| `ChannelConfig` | `[ch].rx_dir`, `rx_keep_incomplete` | none; section 3.6 | CFCFDP-024 to 026 | |
| `ChannelPeers` | `[ch].bound`, `entity` | none; wrapper | When `bound` is `ENABLED` the channel starts no send to an entity other than `entity` and takes no PDU of one (CFCFDP-049). A `SendFile`, `PlaybackDirectory` or `PollDirectory` command for another destination is refused with `VALIDATION_ERROR` and `ChannelEntityMismatch`, a `fileIn` request with `STATUS_INVALID` on `fileDoneOut` and the same event, and a received PDU of another entity is dropped (Table 4). What was accepted before the channel was bound is stopped at the start of the next cycle, each with `ChannelEntityMismatch`: a poll to another entity is stopped as by `StopPollDirectory`, a playback reads no further entry of its directory, and a send that has sent no PDU is abandoned and reported with `TxFileTransferFailed`: one that waits on the pending queue, and one the engine has made active of which no PDU has left (no buffer, a PDU budget of zero, or suspended). Not in `CfdpManager` | default `DISABLED`: any entity, as `CfdpManager`. Received PDUs and send requests read it at once, a parameter set included. Transfers that have sent a PDU to another entity are not ended: they lose the PDUs of their peer, a Class 2 transfer ends at its timers, and a Class 1 send in progress sends its remaining PDUs; an operator who must stop those abandons them. No telemetry channel reports the binding: the telemetry dictionary is `CfdpManager`'s |

`ConfigUnsupported` is raised when a field goes from supported to unsupported, at `configure` or at a parameter update; it is not raised again while the field stays unsupported, also when its value changes.

**Table 2 - Commands**

Names, opcodes and arguments are `CfdpManager/Commands.fppi`, included by the model.
The engine has no command layer once `cf_cmd.c` is left out, so the wrapper performs each command with the engine function or field that `cf_cmd.c` uses.

| Command | Engine call or field | `cf_cmd.c` function mirrored |
|---|---|---|
| `SendFile` | `CF_CFDP_TxFile` | `CF_TxFileCmd` |
| `PlaybackDirectory` | `CF_CFDP_PlaybackDir` | `CF_PlaybackDirCmd` |
| `PollDirectory`, `StopPollDirectory` | `channels[ch].config.polldir[pollId]` | table load |
| `SetChannelFlow` | `channels[ch].stat.frozen` | `CF_FreezeCmd`, `CF_ThawCmd` |
| `SuspendResumeTransaction` | `CF_FindTransactionBySequenceNumber`, `flags.com.suspended` | `CF_SuspendCmd`, `CF_ResumeCmd` (`CF_SuspRes_CommonHandler`) |
| `CancelTransaction` | `CF_CFDP_CancelTransaction` | `CF_CancelCmd` |
| `AbandonTransaction` | `CF_CFDP_FinishTransaction` | `CF_AbandonCmd` |
| `ResetCounters` | `channels[ch].stat.counters`; channel `0xFF` resets every channel | `CF_ResetCountersCmd` |

**Table 3 - Telemetry**

Channel names, identifiers and types are `CfdpManager/Telemetry.fppi`, included by the model.
`ChannelTelemetry[ch]` is written every cycle. Engine counters that are 16-bit are accumulated by difference, modulo 2^16, into the 32-bit fields each cycle, so the fields do not wrap at 65 536; the `PRM_` channels mirror parameters on change.

| `ChannelTelemetry` field | Source |
|---|---|
| `sentPdu`, `sentFileDataBytes`, `sentNakSegmentRequests`, `recvPdu`, `recvFileDataBytes`, `recvNakSegmentRequests` | `channels[ch].stat.counters.sent`, `.recv` |
| `recvErrors`, `recvSpurious` | `counters.recv.error`, `.spurious` |
| `recvDropped` | `counters.recv.dropped`, plus each PDU the bridge does not give to the engine: File Data of a reception in or past its checksum, and a PDU for an abandoned transaction the engine holds; these are not counted in `recvPdu` or `recvSpurious` |
| `faultFileOpen`, `faultFileRead`, `faultFileSeek`, `faultFileWrite`, `faultDirectoryRead`, `faultCrcMismatch`, `faultAckLimit`, `faultInactivityTimer` | `counters.fault` |
| `faultFileRename`, `faultFileSizeMismatch` | counted by the shim from the CF event identifiers of those faults, before the per-cycle event limit is applied; `faultFileSizeMismatch` also counts each reception refused with `RxFileTooLarge`, each reception ended by a write or seek past the receive limit or the file size its Metadata PDU declared, and each ended by a Metadata PDU that declares less than was already received. A reception that has already ended for another reason is not counted and keeps its condition code; `RxFileTooLarge` is still raised for it |
| `faultNakLimit` | always 0; the engine counts NAK exhaustion in `faultAckLimit` |
| `recvEofCanceled`, `sentEofCanceled`, `faultRxEofError`, `faultTxEofError` | counted per EOF PDU by the bridge in `CfBridge_ReceivePdu`, for a PDU a transaction decoded, and by the shim in `CF_CFDP_Send` |
| `queueFree`, `queueTxActive`, `queueTxWaiting`, `queueRx`, `queueHistory` | lengths of the channel's engine queues |
| `playbackCounter`, `pollCounter` | busy playback and poll slots of the channel |

### 3.5 Port Handlers

#### run
Admitted when the engine is ready. It raises `EngineEventsSuppressed` when more engine events than the limit were raised since the previous cycle started, in that cycle or in the PDUs and commands handled after it, and restarts the count. It then writes changed parameters to the engine configuration, stops the polls, the playbacks and the sends that have sent no PDU of a bound channel to another entity (`CfBridge_StopSendToOther`, Table 1 `ChannelPeers`), starts queued `fileIn` requests, records the head of each channel's pending queue, calls `CF_CFDP_CycleEngine`, reports setup failures, and writes telemetry. A count pending at `cleanup` is not reported.

The engine starts at most the head of each channel's pending queue per cycle, and frees it without an end-of-transaction packet when its source file cannot be opened, is already open, cannot be sought or is too large.
After the cycle, a recorded send whose transaction no longer has its history, direction and sequence number, and for which no end-of-transaction packet was seen is a setup failure: the wrapper raises `TxFileTransferFailed` with condition code filestore rejection (4), or cancel request received (15) when the send was canceled while it was pending, and, for a `fileIn` transaction, reports `STATUS_ERROR` on `fileDoneOut`.
The engine's free path does not release the transaction's count against `MaxCommandedPlaybackFilesPerChan` (`stat.num_cmd_tx`) or against its playback or poll slot (`num_ts`); only `CF_CFDP_FinishTransaction` does (`cf_cfdp.c`, `CF_CFDP_TxFile`, `CF_CFDP_ProcessPlaybackDirectory`, `CF_CFDP_RecycleTransaction`).
Left alone, ten such commanded sends would block the channel and one such file would stop its playback or poll slot, so on a setup failure the wrapper decrements the recorded transaction's `num_cmd_tx` or `num_ts`, asserting it is above zero.
Every started send therefore ends in exactly one transfer event. A too-large file raises `TxFileTooLarge` and then `TxFileTransferFailed`.
A `fileIn` request the engine refuses raises `SendFileInitiateFail` and reports `STATUS_ERROR` on `fileDoneOut`; one whose `FileInDefaultChannel` is at or above `NumChannels` raises `InvalidChannel` as well and reports `STATUS_INVALID`.
`cleanup` reports `STATUS_ERROR` on `fileDoneOut` for every `fileIn` request still queued and every `fileIn` transfer still running, since it ends them; it raises no transfer event.

#### dataIn
Admitted when the buffer passes Table 4; otherwise `RxBufferDropped` is raised with the reason of the first check that fails.
It starts the engine decoder on the PDU octets with `CF_CFDP_DecodeStart`, calls `CF_CFDP_ReceivePdu` for the channel, applies the receive policy of section 3.6 to the transaction the PDU belongs to, and returns the buffer on `dataInReturn` in every case.

**Table 4 - Received buffer admission**

| Check | Drop reason |
|---|---|
| The engine is initialized | `ENGINE_NOT_READY` |
| Size at least the packet descriptor plus the 4-octet fixed PDU header | `TOO_SHORT` |
| Packet descriptor is `FW_PACKET_FILE` | `NOT_FILE_PACKET` |
| Version field is 1 | `BAD_VERSION` |
| CRC flag is 0 | `CRC_FLAG` |
| Large-file flag is 0 | `LARGE_FILE_FLAG` |
| Header length plus data-length field is at most the PDU size; only that many octets are given to the engine | `LENGTH_MISMATCH` |
| PDU size at most `MaxPduSize` | `TOO_LONG` |
| A PDU with `LocalEid` as its source entity is admitted only as a PDU of a file receiver (direction toward the sender) addressed to another entity, which is what the peer of a send of this component sends. With the direction toward the receiver, or with `LocalEid` also as destination entity, it is dropped: the engine opens a reception for any unknown transaction addressed to `LocalEid` and does not read the direction bit, and that reception would have the source entity and sequence number of a send of this component, so the PDUs and the `CancelTransaction`, `AbandonTransaction` and `SuspendResumeTransaction` commands of the send would find it. `CfdpManager` admits it. | `SOURCE_IS_LOCAL` |
| The source entity and sequence number of the PDU are not those of a send that waits on a pending queue of the channel, or of any channel when the source entity is `LocalEid`; such a send carries the `LocalEid` of the time it was queued. Such a send has sent nothing, so no peer knows it; the engine would give it the PDU, and a Finished PDU would end it with no end-of-transaction packet | `SEND_NOT_STARTED` |
| The channel is not bound (`ChannelPeers`), or the remote entity of the PDU is the entity it is bound to. The remote entity is that of the transaction the engine holds on the channel with the source entity and sequence number of the PDU, since the engine gives the PDU to it whatever its direction and destination say; with no such transaction it is the source entity of a PDU of a file sender and the destination entity of a PDU of a file receiver | `OTHER_ENTITY` |
| No reception with the same source entity and sequence number is active on another channel | `DUPLICATE_TRANSACTION` |
| The PDU is of a transaction the engine holds on the channel, or is a Metadata, File Data or EOF PDU of a sender. The engine opens a reception for any other PDU that names the local entity as destination: the ACK of the FIN of a reception that ended at its inactivity timer would open a second reception, which truncates the temporary file kept from the first and sends a FIN of its own, which a `CfdpManager` peer acknowledges again without end | `NO_TRANSACTION` |
| The component queue holds less than its depth less the reserve, counting the messages of every port (checked by `dataIn` in the context of the sender, section 3.2); the buffer is returned by the component thread | `QUEUE_FULL` |

When the engine moves the temporary file of a reception to its destination (`OS_mv` of the shim, after the path check of section 3.6) and the move succeeds, the wrapper announces the destination on `fileAnnounce`, with the name as stored. This is in the handling of the PDU or of the cycle that completes the file, under the engine lock, and before `RxFileTransferCompleted`. It is tied to the move and not to that event because a Class 2 reception can still be reported as failed after its file is stored (abandon, cancel, or inactivity while it waits for the ACK of its FIN): the file is announced once all the same. The component connected to `fileAnnounce` must not call back into this component.

The engine does not check the version or the CRC flag; those two checks keep `CfdpManager`'s header validation.
The `DUPLICATE_TRANSACTION` check exists because the engine has one temporary directory: without it two channels would write one temporary file. The rows are in the order the checks are made, except `QUEUE_FULL`, which `dataIn` checks first; the first check that fails gives the reason.

#### dataReturnIn
Always admitted. It forwards the buffer to `bufferDeallocate` of the same index.

#### fileIn
Admitted when the engine is ready, offset and length are zero, the names fit `MaxFilePathSize` and the request queue has room. It queues the request and returns `STATUS_OK`; otherwise it returns `STATUS_INVALID`, or `STATUS_BUSY` when the queue is full, as `CfdpManager` does.

#### pingIn
Always admitted. It returns the key on `pingOut`.

#### Commands
Each command is admitted when the engine is ready, else it raises `EngineNotReady` with the kind of request and responds `EXECUTION_ERROR`; and when its channel, poll slot and interval arguments are in range, else it raises the Table 5 event and responds `VALIDATION_ERROR`. It performs the Table 2 engine call and responds `OK`, or `EXECUTION_ERROR` when the engine refuses or the transaction or poll slot is in the wrong state. `StopPollDirectory` of a poll that is not active raises `PollDirNotActive` and responds `OK`, as `CfdpManager` does, so that a sequence may stop a poll before it starts it.
A `SendFile`, `PlaybackDirectory` or `PollDirectory` name that does not fit `MaxFilePathSize` also responds `VALIDATION_ERROR`. With the default configuration a command string holds `FW_CMD_STRING_MAX_SIZE` (40) characters, fewer than `MaxFilePathSize` (200), so the check is defensive and no unit test reaches it; it applies in a deployment whose command strings are at least as long as a file path.
The engine has one DEBUG event, for finishing a transaction that is already free (`CfResetFreedXactDbg`); the unit test of `EngineDebug` raises an event of that type with an identifier that has no typed event.

### 3.6 Shim

The shim is the engine's only way out of the component.

| Engine call | Shim behavior |
|---|---|
| `CF_CFDP_MsgOutGet` | Returns null when the channel is frozen, the transaction suspended, or `max_outgoing_pdus_per_cycle` reached; else asks `bufferAllocate` for `MaxPduSize` plus the octets of the packet descriptor (the size of the PDU is not known yet; the descriptor is `FW_PACKET_FILE` in the width of `FwPacketDescriptorType`, 2 octets by default), raising `BuffersExhausted` and returning null if none or a smaller one is returned. Null ends the channel's sending for the cycle. |
| `CF_CFDP_Send` | Writes the `FW_PACKET_FILE` descriptor before the PDU, sets the buffer size, sends on `dataOut`, counts the PDU. |
| `CF_CFDP_ReceiveMessage` | Receives no PDU, since PDUs enter through `dataIn`; records the channel being cycled, which the fault counters and the pending-send record use. |
| `CFE_EVS_SendEvent` | Gives the engine's event identifier, text and arguments to the wrapper. Up to `EngineEventsPerCycle` (8) per period, which is a cycle and the PDUs and commands handled until the next, the wrapper raises the typed event of the identifier (Table 5a) with the arguments read from the engine's argument list; see "Engine events" below. An identifier without a typed event, or one raised with another text than its typed event was generated from, is forwarded as `EngineError`, `EngineInfo` or `EngineDebug`: the text formatted with `Fw::ExternalString` into 160 octets (a longer text is cut), non-printable octets replaced. Events beyond the limit are counted and reported by `EngineEventsSuppressed`. Two events also raise a counter the engine does not keep (`faultFileRename`, `faultFileSizeMismatch`) |
| End-of-transaction packet (`CFE_SB_TransmitBuffer` of `CF_EOT_TLM_MID`) | Raises the Table 5 transfer event and, for a `fileIn` transaction, `fileDoneOut`. |
| Housekeeping and other software-bus calls | Nothing; `CFE_SB_CreatePipe` and `CFE_SB_SubscribeLocal` return success. |
| `OS_OpenCreate`, `OS_read`, `OS_write`, `OS_lseek`, `OS_close` | `Os::File` in a table of `CF_NUM_TRANSACTIONS` handles. `OS_lseek` to the end of a file above 2^31 - 1 octets fails and raises `TxFileTooLarge`; the engine then frees the transaction without moving or deleting the file. `OS_lseek` and `OS_write` of the temporary file of a reception fail when the position would pass the receive limit of CFCFDP-027 or, once the Metadata PDU has arrived, the file size it declared; the reception then ends with file size error (condition code 6) and counts `faultFileSizeMismatch`, as in `CfdpManager`, beside the engine's `faultFileSeek` or `faultFileWrite`. |
| `OS_mv`, `OS_remove`, `OS_FileOpenCheck`, `OS_mkdir` | `Os::FileSystem`, after the receive policy below. `OS_mv` fails for a target that the engine cut to `MaxFilePathSize` - 1 characters and marked with `$`. |
| `OS_DirectoryOpen`, `OS_DirectoryRead`, `OS_DirectoryClose` | `Os::Directory` in a table sized for every playback and poll slot. An entry whose source or destination path is longer than `MaxFilePathSize` - 1 characters (the engine holds a path in `MaxFilePathSize` octets, terminator included) is skipped with `PlaybackSourcePathTooLong` or `PlaybackDestinationPathTooLong`; the destination directory is that of the playback whose directory handle matches. |
| `CFE_ES_PerfLog*`, `OS_TaskDelay`, counting semaphores | Do nothing. The engine reads no clock: its timers count cycles. |
| `CF_Assert` | `Shim/assert.h` maps `assert` to `FW_CASSERT` of `Fw/Types/CAssert.h`. `Shim/` is a private include directory of the module. |

**Receive policy.** The shim finds the receive transaction of a path by comparing it with `CF_CFDP_GetTempName` of each active receive transaction, a loop bounded by `CF_NUM_TRANSACTIONS`. A path that matches none is a send-side path and is not subject to the policy.

| Point | Rule |
|---|---|
| `dataIn`, after the Metadata PDU of a transaction is processed | A destination outside a set `rx_dir`, or a declared size above the receive limit, raises `RxDestPathRejected` or `RxFileTooLarge` and ends the transaction; a declared size below what was already received ends it with file size error and no event of its own (`CfdpManager`: `RxDataPastMdSize`), with filestore rejection (condition code 4) for the destination and file size error (condition code 6) for the declared size. |
| `OS_mv` of a receive temporary file | Refused, with `RxDestPathRejected`, if the destination is outside a set `rx_dir`; this repeats the Metadata check for an `rx_dir` that was changed while the reception was in progress. |
| `OS_remove` of a receive temporary file | Skipped with `RxIncompleteFileKept` when `rx_keep_incomplete` is `KEEP`. |

Containment is textual, as in `CfdpManager`: the destination is normalized and must have `rx_dir` as a path prefix; symbolic links are not resolved. The normalized `rx_dir` and destination are each held in `Os::FilePathUtils::MAX_PATH_LENGTH` octets (`FileNameStringSize`); on a platform that sets this below `MaxFilePathSize`, a destination or `rx_dir` that does not fit is refused as one that cannot be resolved. On such a platform the shim also refuses every file and directory call of the engine (open, remove, move, create directory, open directory) with a path longer than `FileNameStringSize` characters. The engine handles the refusal as a failure of that call, except that of create directory, whose result neither it nor the bridge reads (a `tmp_dir` too long for its temporary names is replaced before, Table 1): `Os::File::open` asserts on a longer path, also when `Os::FileSystem::moveFile` copies between file systems, and `CfdpManager` does not make this check.

**Engine state the wrapper corrects.** These behaviors of the unmodified engine are corrected from the bridge and the shim. `Shim/CfBridge.c` is authoritative; each row has a unit test:

| Engine behavior | Correction | Test |
|---|---|---|
| A chunk list is never emptied: `CF_CFDP_RecycleTransaction` returns it to the free list of the channel as it is, so a transaction starts with the ranges of the one that used the list last (the 51st of a channel and direction with the delivered sizes). A reception sees no gap where the earlier file had data, sends no NAK and fails its checksum; a send answers a NAK with ranges an earlier send was asked for | Every chunk list on a free list (`channels[].cs[]`) is emptied with `CF_ChunkListReset` after each cycle; the engine recycles only in its cycle | `RxPath.ChunkListOfAnEarlierReceptionHidesNoGap`, `Control.EndedSendThatOwesRetransmissions*` |
| A history taken for a new transaction keeps the status of the transaction that used it last, so a send can start as failed | The status of the histories a new transaction can take before the next cycle (the first `CF_NUM_TRANSACTIONS_PER_CHANNEL` of each history queue) is cleared, with the two file names, after each cycle; that of every send that waits and was not canceled after each cycle, for the send of a playback or poll that took, inside the cycle, the history of a transaction recycled in it | `HistoryReuse`, `Control.CanceledPendingSendReportsCancelNotFilestore` |
| A NAK for Metadata that arrives after the end-of-transaction report of a send makes the engine encode into a transaction that is closing, which asserts | `flags.tx.send_md` is cleared when the end-of-transaction report of a send is taken, for the send that ends (of the channel, with its sequence number, neither waiting nor held, its file just closed; after the sequence counter wraps another send may have the number), and each cycle for a held send | `FuzzReceive.NakForMetadata*`, `FuzzReceive.SeedThat*`, `FuzzReceive.EndOfASend*` |
| A retransmission that cannot seek or read is tried again at every PDU of every cycle until the peer gives up | A send in progress is failed with read failure and `flags.tx.fd_nak_pending` is cleared; for a send that has ended see the abandon row | `FileErrors.SeekErrorFailsTheSend` |
| A first transmission of File Data that cannot seek or read is tried again in the same cycle while the count of buffers the engine got rises, up to `max_outgoing_pdus_per_cycle` times (`CF_CFDP_S_Tick_SendFileData`) | The buffer of the PDU that is not sent is returned and taken off `outgoing_counter`, so the engine tries once and the send fails at the next cycle | `FileErrors.ReadErrorFailsTheSend` |
| A send abandoned in its data sub-state is never recycled | Abandon sets `state_data.sub_state` to complete before `CF_CFDP_FinishTransaction` | `Control.AbandonedSendStopsWithoutPdu` |
| An abandoned reception still sends the NAK, FIN or ACK of EOF it owes, and `CF_CFDP_SendNak` asserts for a held transaction; an abandoned send still sends the EOF or ACK of FIN it owes, and retries the File Data of an unanswered NAK on its closed file every cycle, up to the PDU limit of the channel, as does a canceled send and one the peer ends with a FIN | Abandon clears `flags.rx.send_nak` and `send_fin` and sets `eof_ack_count` to `eof_count`; for a send it clears `flags.tx.send_eof` and sets `fin_ack_count` to `fin_count`. `fd_nak_pending` is cleared with `send_md` when the end-of-transaction report of a send is taken, and each cycle for a send in error that the engine has not closed yet (canceled, or ended by a FIN of the peer) | `Control.AbandonedReceptionThatOwes*`, `Control.AbandonedSendThatOwes*`, `Control.EndedSendThatOwesRetransmissions*`, `Control.AbandonedTransactionAnswersNoPduOfThePeer` |
| `CF_CFDP_FinishTransaction` leaves the temporary file of a reception | Abandon calls `OS_remove` for it first, subject to `rx_keep_incomplete` | `Control.AbandonedReceptionRemovesTemporaryFile` |
| The timer that recycles a held transaction does not run while it is suspended | Abandon clears `flags.com.suspended`, and so does every cycle for each held transaction | `Control.SuspendedThenAbandoned*`, `Control.SuspendedReceptionCanceledByThePeerIsFreedOnceResumed` |
| `CF_CFDP_CancelTransaction` sets a flag that the state machine acts on, and the state machine does not run for a suspended transaction | Cancel clears `flags.com.suspended` first, so a suspended transaction is canceled at once, as in `CfdpManager` | `Control.CancelOfASuspendedSendEndsIt` |
| A held transaction left on the pending queue stays there until it is the first, when the engine recycles it and the bridge, which recorded it as the head, would release its count of commanded sends a second time (assertion) | An abandoned pending send is moved to the active queue with `CF_MoveTransaction`, where the engine runs its hold timer; a transaction that is held, undefined or free is reported as not found to every transaction command | `Control.AbandonedPendingSendsAreReleasedOnce`, `Control.AbandonOfPendingHeldAndRepeatedTransactions`, `Control.RepeatedAbandonOfReceptionReportsOneFailure` |
| The inactivity timer of a reception keeps counting while the engine checksums the received file, `rx_crc_calc_bytes_per_wakeup` octets per cycle (rounded up to a multiple of `R2CrcChunkSize`), so a file of more than that times `inactivity_timer` octets would fail with every octet received; `CfdpManager` restarts the timer for each checksum step | Each cycle restarts the inactivity timer (`CF_CFDP_ArmInactTimer`) of a reception in the validate sub-state whose checksum is not complete | `Parameters.ChecksumOfAReceivedFileMayTakeLongerThanTheInactivityTimer` |
| The playback and poll functions take a 16-bit destination entity ID | `dest_id` of the slot is written after the call | `EntityId.PlaybackAndPollCarryADestinationAbove16Bits` |
| The setup-failure path does not release `stat.num_cmd_tx` or `num_ts` | Released by the bridge, section 3.5 | `SetupFailure*` |
| The engine takes an `OS_lseek` result equal to the offset it asked for as success, and asks with an unsigned 32-bit File Data offset: 0xFFFFFFFF arrives as -1, the usual error value, and a failed seek would read as success | `OS_lseek` returns a different negative value for a failed seek to a negative offset | `FuzzReceive.FileDataOffsetAtTheLargestValueFailsTheReception` |

**Assertions.** `CF_Assert` is enabled, so engine invariants are checked as `CfdpManager`'s are.
The receive limit keeps every file offset the engine handles at or below 2^31 - 1, which makes the offset-overflow assertion of `cf_chunk.c` unreachable from a PDU.
The unit test `FuzzReceive` drives random, truncated and field-mutated PDUs through `dataIn` with assertions enabled; an assertion reachable from a PDU is a defect of the shim's admission checks.

**Engine events.** The engine raises an event with a `printf` text and a variable argument list, and the engine files are not edited, so the typed events are made outside them:

1. `tools/gen_engine_events.py` reads every `CFE_EVS_SendEvent` call of `cf/fsw/src/*.c` and `cf_eventids.h`, and writes `EngineEvents.fppi` (the events), `EngineEventDispatch.cpp` (the text each identifier is raised with, and the call of its event), `test/ut/EngineEventCases.cpp` (one unit test an event), `test/ut/EngineEventAccessors.inc` and Table 5a. The five are committed; the build does not run the tool. The tool fails on a call it cannot type: a text that is not a literal, a conversion other than `%d`, `%u`, `%x`, their `l` forms, `%s` and `%.*s`, an argument expression it has no name for, more than 8 arguments, or an identifier raised at two places.
2. At run time `shimEvent` compares the text the engine passes with the text the tool read for that identifier. Only when they are equal does `EngineEventArgs::parse` read the argument list, by the conversions of that text, and `logEngineEvent` raise the typed event. The comparison is what makes reading the list safe: the types of the arguments are known only from the text.
3. Any other event is forwarded as text, so an engine event is never lost to the mapping.

`ctest -R cf-engine-events-check` runs the tool with `--check` and fails when a committed file is not what the engine sources give, as `cf-vendor-check` does for the sources themselves.

### 3.7 Updating the Vendored Tag

The tag `v7.0.2-rc2-oss` is a release candidate. When `nasa/CF` releases 7.0.2 the tree is moved to that tag by this procedure.

1. Replace the files of `cf/` from the new tag, regenerate `cf/SHA256SUMS`, and set its digest, the tag and the commit in `VendorCheck.cmake`; set the tag and the commit in `ATTRIBUTION.md`, in the header comment of `CMakeLists.txt` and in this document too.
2. Build. A new cFE or OSAL symbol fails the link; add it to the shim.
3. Compare `cf_cmd.c` and `cf_cfdp_sbintf.c` of the new tag with the previous one and carry changes into Table 2 and the three transport functions.
4. Run `tools/gen_engine_events.py`, read the difference of the five files it writes (an event of the new tag with a changed text or arguments changes the dictionary), and commit them. If the tool stops, the new tag has an event call it cannot type: extend the tool, or the event is forwarded as text.
5. Run the unit tests, `ctest -R cf-vendor-check` and `ctest -R cf-engine-events-check` in the unit-test build directory (the same check also runs in every build of the module, so a build of a tree with a changed, removed or added file fails) and the Table 8 system tests; they are the re-validation procedure.

Besides Table 2, the bridge calls `CF_ChunkListReset`, `CF_CFDP_ArmInactTimer`, `CF_CFDP_InitEngine`, `CF_CFDP_CycleEngine`, `CF_CFDP_DisableEngine`, `CF_CFDP_DecodeStart`, `CF_CFDP_EncodeStart`, `CF_CFDP_ReceivePdu`, `CF_FindTransactionBySequenceNumber`, `CF_CFDP_GetTempName`, `CF_GetChannelFromTxn`, `CF_MoveTransaction`, `CF_CFDP_SetTxnStatus` (to end a rejected reception, a reception past its size bound, and a send whose file cannot be read), `CF_CFDP_TxnIsOK`, `CF_CFDP_FinishTransaction` (for Abandon only), and the macro `CF_Assert`. In place of the engine's `container_of` it has `CfBridge_HistoryOf`, `CfBridge_ChunkWrapperOf` and `CfBridge_TransactionOf`, which depend on the offset of `cl_node` in `CF_History_t`, `CF_ChunkWrapper_t` and `CF_Transaction_t`.
The bridge reads or writes these engine internals: `CF_AppData.engine`, `config`, `config.polldir[]`, `transactions[]`, `channels[].qs[]`, `channels[].cs[]`, `channels[].config`, `channels[].stat`, `channels[].stat.num_cmd_tx`, `channels[].stat.outgoing_counter`, `seq_num`, `in.rx_pdudata`, `in.decode`, `out`; of a playback or poll slot `busy`, `diropen`, `dir_id`, `dest_id`, `pending_file`, `timer_set` and `num_ts`; of a transaction `state`, `state_data.sub_state`, `state_data.cached_pos`, the position of the transaction in `engine.transactions`, `fd`, `fsize`, `pb`, `history`, `flags.com.suspended`, `flags.com.q_index`, `flags.com.canceled`, `flags.com.crc_complete`, `flags.com.inactivity_fired`, `flags.tx.cmd_tx`, `flags.tx.send_md`, `flags.tx.fd_nak_pending`, `flags.rx.md_recv`, `flags.rx.tempfile_created`, `flags.rx.send_nak`, `flags.rx.send_fin`, `flags.rx.eof_count`, `flags.rx.eof_ack_count`, `flags.tx.send_eof`, `flags.tx.fin_count`, `flags.tx.fin_ack_count` and `inactivity_timer` (through `CF_CFDP_ArmInactTimer`); of a transaction also `chan_ptr` and `reliable_mode`; of a history `txn_stat`, `dir`, `seq_num`, `src_eid`, `peer_eid` and `fnames`; of a list node `next`; of a chunk-list wrapper `cl_node` and `chunks.count`; and `fnames` of a playback slot.
The unit tests also use `CF_GetEngine`, `CF_CList_Traverse`, `channels[].cs[]`, `chunks` and `channels[].stat.counters` (`test/ut/EngineAccess.c`). `Shim/CfBridge.c`, and `test/ut/EngineAccess.c` for the unit tests, are the complete list: step 3 above also covers every engine name those files use.

## 4. Data Product Format

The component produces no data products.

## 5. Ground Interface

Commands, parameters and telemetry are Tables 1 to 3.

**Table 5 - Events**

Events retained from `CfdpManager` keep their identifier; new events are 0x80 and above.

| Event | Severity | Raised when |
|---|---|---|
| `BuffersExhausted` | WARNING_LO | `bufferAllocate` returned no buffer |
| `InvalidChannel`, `InvalidChannelPoll`, `InvalidPollInterval` | WARNING_LO | A command argument is out of range |
| `TxFileQueued` | ACTIVITY_LO | `SendFile` or a `fileIn` request started a transaction |
| `SendFileInitiateFail` | WARNING_LO | The engine refused a send or playback; a name of `SendFile`, `PlaybackDirectory` or `PollDirectory` does not fit `MaxFilePathSize`; a `fileIn` name does not fit `MaxFilePathSize`; the `fileIn` request queue is full; a queued `fileIn` request could not start. The event has the arguments of `CfdpManager` (CFCFDP-036), so the cases are told apart by what accompanies it: a command responds `EXECUTION_ERROR` (engine refusal) or `VALIDATION_ERROR` (name too long); `fileIn` returns `STATUS_INVALID` (name too long) or `STATUS_BUSY` (queue full), or `fileDoneOut` reports `STATUS_ERROR` (could not start) |
| `UnsupportedSendFileArguments` | WARNING_LO | `fileIn` asked for a partial file |
| `PlaybackInitiated`, `PollDirInitiated`, `PollDirStopped` | ACTIVITY_LO | The command succeeded |
| `PollDirBusy`, `PollDirNotActive` | WARNING_LO | The poll slot is in the wrong state |
| `SetFlowState` | ACTIVITY_LO | `SetChannelFlow` succeeded |
| `TransactionSuspended`, `TransactionResumed` | ACTIVITY_LO | `SuspendResumeTransaction` succeeded |
| `TransactionCanceled`, `TransactionAbandoned`, `ResetCounters` | ACTIVITY_HI | The command succeeded |
| `TransactionNotFound` | WARNING_LO | No transaction matches the command |
| `TxFileTransferCompleted`, `RxFileTransferCompleted` | ACTIVITY_HI | A transaction ended with no error |
| `TxFileTransferFailed`, `RxFileTransferFailed` | WARNING_LO | A transaction ended with an error. `conditionCode` is the transaction status of the engine, as in `CfdpManager`: a CFDP condition code up to 15, and from 16 a status of the engine: 16 protocol error, 17 ACK limit without FIN, 18 ACK limit without EOF, 19 NAK response error, 20 EOF send failure, 21 Finished PDU before the EOF was sent, 22 source file read error, 23 no resource |
| `RxDestPathRejected` | WARNING_HI | A received destination resolves outside `rx_dir`: when the Metadata PDU is processed, or at the move of the temporary file if `rx_dir` changed meanwhile (the two are told apart by the transfer events around it: the move follows a complete reception) |
| `RxFileTooLarge` | WARNING_LO | A Metadata PDU declares a size above the receive limit |
| `TxFileTooLarge` | WARNING_HI | A source file is larger than 2^31 - 1 octets |
| `PlaybackSourcePathTooLong`, `PlaybackDestinationPathTooLong` | WARNING_LO | A directory entry was skipped; at most 10 of each are reported in 60 seconds, where `CfdpManager` reports every one. An entry name of `MaxFilePathSize` characters or more is read cut to `MaxFilePathSize` - 1: `length` is then a lower bound and `entry` the cut name |
| `EngineError`, `EngineInfo`, `EngineDebug` | WARNING_LO, ACTIVITY_LO, DIAGNOSTIC | The engine raised a CF event of that type that has no typed event of Table 5a, or raised one with another text; `cfEventId` is the CF identifier |
| `EngineEventsSuppressed` | WARNING_LO | More than `EngineEventsPerCycle` engine events between the starts of two cycles; raised at the start of the second |
| `EngineInitFailed` | WARNING_HI | `CF_CFDP_InitEngine` failed |
| `EngineNotReady` | WARNING_LO | A command or `fileIn` request arrived while the engine is not initialized; the argument tells a command, `ResetCounters` and `fileIn` apart. Not throttled: each refused command has its event |
| `ConfigUnsupported` | WARNING_HI | A Table 1 unsupported value is set |
| `RxIncompleteFileKept` | ACTIVITY_LO | A failed reception's file was kept |
| `RxBufferDropped` | WARNING_LO | A `dataIn` buffer failed Table 4; at most 10 are reported in 60 seconds |
| `ChannelEntityMismatch` | WARNING_LO | A send was asked for an entity other than the one its channel is bound to and refused; or a poll, a playback or a send that had sent no PDU to such an entity, accepted before the channel was bound, was stopped at the start of a cycle, with no command (Table 1 `ChannelPeers`). Not throttled: binding a channel raises one for each of them, at most 52 at the default sizes, in one cycle, each abandoned send with its `TxFileTransferFailed` |

**Table 5a - Events of the CF engine**

Each event the engine sources of `cf/` raise is an F Prime event of this component, `EngineEvents.fppi`. Its name is the CF identifier of `cf/fsw/inc/cf_eventids.h` in camel case, its F Prime identifier is `0x100` plus the CF identifier, its severity follows the engine's event type (ERROR and CRITICAL: WARNING_LO; INFORMATION: ACTIVITY_LO; DEBUG: DIAGNOSTIC), its format is the engine's text, and its arguments are the values the engine gives to that text, in order: entity IDs and sequence numbers with their F Prime types, file names as strings of 200 characters with non-printable octets replaced. Three events of the table are raised by engine code this component does not reach (`CfInitSemErr`, `CfCrChannelPipeErr`, `CfInitSubErr`: the shim has no semaphore, pipe or subscription that fails).

<!-- BEGIN engine events: generated by tools/gen_engine_events.py, do not edit -->

| Event | Severity | CF identifier | Raised when | Arguments |
|---|---|---|---|---|
| `CfInitSemErr` | WARNING_LO | 30 `CF_INIT_SEM_ERR_EID` | Failure from get semaphore by name call during engine channel initialization, semaphore needs to exist before engine is initialized | `semName`, `osStatus` |
| `CfCrChannelPipeErr` | WARNING_LO | 31 `CF_CR_CHANNEL_PIPE_ERR_EID` | Failure from create pipe call during engine channel initialization | `pipeName`, `osStatus` |
| `CfInitSubErr` | WARNING_LO | 32 `CF_INIT_SUB_ERR_EID` | Failure from message subscription call during engine channel initialization | `messageId`, `osStatus` |
| `CfPduMdRecvdInf` | ACTIVITY_LO | 40 `CF_PDU_MD_RECVD_INF_EID` | Successful processing of metadata PDU | `cfdpClass`, `srcEid`, `seqNum`, `srcFile`, `destFile` |
| `CfPduShortHeaderErr` | WARNING_LO | 41 `CF_PDU_SHORT_HEADER_ERR_EID` | Failure processing PDU header | `pduSize` |
| `CfPduMdShortErr` | WARNING_LO | 43 `CF_PDU_MD_SHORT_ERR_EID` | Failure processing metadata PDU | `pduSize` |
| `CfPduInvalidSrcLenErr` | WARNING_LO | 44 `CF_PDU_INVALID_SRC_LEN_ERR_EID` | Metadata PDU source filename length exceeds buffer size | `cfdpClass`, `srcEid`, `seqNum`, `nameLength` |
| `CfPduInvalidDstLenErr` | WARNING_LO | 45 `CF_PDU_INVALID_DST_LEN_ERR_EID` | Metadata PDU destination filename length exceeds buffer size | `cfdpClass`, `srcEid`, `seqNum`, `nameLength` |
| `CfPduFdShortErr` | WARNING_LO | 46 `CF_PDU_FD_SHORT_ERR_EID` | Failure processing file data PDU | `pduSize` |
| `CfPduEofShortErr` | WARNING_LO | 47 `CF_PDU_EOF_SHORT_ERR_EID` | Failure processing end-of-file PDU | `pduSize` |
| `CfPduAckShortErr` | WARNING_LO | 48 `CF_PDU_ACK_SHORT_ERR_EID` | Failure processing acknowledgment PDU | `pduSize` |
| `CfPduFinShortErr` | WARNING_LO | 49 `CF_PDU_FIN_SHORT_ERR_EID` | Failure processing finished PDU | `pduSize` |
| `CfPduNakShortErr` | WARNING_LO | 50 `CF_PDU_NAK_SHORT_ERR_EID` | Failure processing negative acknowledgment PDU | `pduSize` |
| `CfPduFdUnsupportedErr` | WARNING_LO | 54 `CF_PDU_FD_UNSUPPORTED_ERR_EID` | File Data PDU received with the segment metadata flag set | none |
| `CfPduLargeFileErr` | WARNING_LO | 55 `CF_PDU_LARGE_FILE_ERR_EID` | PDU Header received with the unsupported large file flag set | none |
| `CfPduTruncationErr` | WARNING_LO | 56 `CF_PDU_TRUNCATION_ERR_EID` | PDU Header received with fields that would be truncated with the cf configuration | none |
| `CfResetFreedXactDbg` | DIAGNOSTIC | 59 `CF_RESET_FREED_XACT_DBG_EID` | Can be induced via various off-nominal conditions - such as sending a META-data PDU with an invalid file destination | none |
| `CfCfdpRxDroppedErr` | WARNING_LO | 60 `CF_CFDP_RX_DROPPED_ERR_EID` | PDU without a matching/existing transaction received when channel receive queue is already handling the maximum number of concurrent receive transactions | `srcEid`, `seqNum` |
| `CfCfdpInvalidDstErr` | WARNING_LO | 61 `CF_CFDP_INVALID_DST_ERR_EID` | PDU without a matching/existing transaction received with an entity ID that doesn't match the receiving channel's entity ID | `destEid` |
| `CfCfdpMaxCmdTxErr` | WARNING_LO | 64 `CF_CFDP_MAX_CMD_TX_ERR_EID` | Command request to transmit a file received when channel is already handling the maximum number of concurrent command transmit transactions | none |
| `CfCfdpOpendirErr` | WARNING_LO | 65 `CF_CFDP_OPENDIR_ERR_EID` | Failure opening directory during playback or polling initialization | `srcFile`, `osStatus` |
| `CfCfdpDirSlotErr` | WARNING_LO | 66 `CF_CFDP_DIR_SLOT_ERR_EID` | Command request to playback a directory received when channel is already handling the maximum number of concurrent playback directories | none |
| `CfCfdpCloseErr` | WARNING_LO | 68 `CF_CFDP_CLOSE_ERR_EID` | Failure from file close call | `fileId`, `osStatus` |
| `CfCfdpNoChunklistAvail` | WARNING_LO | 69 `CF_CFDP_NO_CHUNKLIST_AVAIL_EID` | Engine has aborted a transaction due to lack of an available resource to track the chunks associated with the file | `seqNum` |
| `CfCfdpRRequestMdInf` | ACTIVITY_LO | 70 `CF_CFDP_R_REQUEST_MD_INF_EID` | RX transaction missing metadata which results in a NAK being sent to request a metadata PDU for the transaction | `cfdpClass`, `srcEid`, `seqNum` |
| `CfCfdpRTempFileInf` | ACTIVITY_LO | 71 `CF_CFDP_R_TEMP_FILE_INF_EID` | RX transaction creation of a temporary filename to store the data | `cfdpClass`, `srcEid`, `seqNum`, `tempFile` |
| `CfCfdpRAckLimitErr` | WARNING_LO | 73 `CF_CFDP_R_ACK_LIMIT_ERR_EID` | Condition that triggers an ACK occurred that would meet or exceed the ACK limit | `peerEid`, `seqNum` |
| `CfCfdpRCrcErr` | WARNING_LO | 74 `CF_CFDP_R_CRC_ERR_EID` | RX Transaction final CRC mismatch | `cfdpClass`, `srcEid`, `seqNum`, `computedCrc`, `eofCrc` |
| `CfCfdpRSeekFdErr` | WARNING_LO | 75 `CF_CFDP_R_SEEK_FD_ERR_EID` | Failure of lseek call when processing out of order file data PDUs | `cfdpClass`, `srcEid`, `seqNum`, `fileOffset`, `osStatus` |
| `CfCfdpRSeekCrcErr` | WARNING_LO | 76 `CF_CFDP_R_SEEK_CRC_ERR_EID` | Failure of lseek call when calculating CRC from the file at the end of a Class 2 RX transaction | `cfdpClass`, `srcEid`, `seqNum`, `osStatus` |
| `CfCfdpRWriteErr` | WARNING_LO | 77 `CF_CFDP_R_WRITE_ERR_EID` | Failure of write to file call when processing file data PDUs | `cfdpClass`, `srcEid`, `seqNum`, `dataLength`, `osStatus` |
| `CfCfdpRSizeMismatchErr` | WARNING_LO | 78 `CF_CFDP_R_SIZE_MISMATCH_ERR_EID` | End-of-file PDU file size does not match transaction expected file size | `cfdpClass`, `srcEid`, `seqNum`, `fileSize`, `eofSize` |
| `CfCfdpRPduEofErr` | WARNING_LO | 79 `CF_CFDP_R_PDU_EOF_ERR_EID` | End-of-file PDU failed decoding | `cfdpClass`, `srcEid`, `seqNum` |
| `CfCfdpRCreatErr` | WARNING_LO | 80 `CF_CFDP_R_CREAT_ERR_EID` | Failure in opencreate file call for an RX transaction | `cfdpClass`, `srcEid`, `seqNum`, `tempFile`, `osStatus` |
| `CfCfdpRPduFinackErr` | WARNING_LO | 81 `CF_CFDP_R_PDU_FINACK_ERR_EID` | ACK PDU failed decoding during Class 2 RX Transaction | `cfdpClass`, `srcEid`, `seqNum` |
| `CfCfdpRRenameErr` | WARNING_LO | 83 `CF_CFDP_R_RENAME_ERR_EID` | Failure from file rename call after end of transaction | `cfdpClass`, `srcEid`, `seqNum`, `moveDest`, `osStatus` |
| `CfCfdpRFileRetained` | ACTIVITY_LO | 84 `CF_CFDP_R_FILE_RETAINED_EID` | Engine has fully retained the file after a successful transaction | `cfdpClass`, `srcEid`, `seqNum`, `moveDest` |
| `CfCfdpRNotRetained` | ACTIVITY_LO | 85 `CF_CFDP_R_NOT_RETAINED_EID` | Temporary file associated with a receive transaction was discarded without being retained. This may be due to an error in the transaction, failure to validate, or cancellation | `cfdpClass`, `srcEid`, `seqNum`, `subjectFile`, `osStatus`, `txnStatus` |
| `CfCfdpRReadErr` | WARNING_LO | 86 `CF_CFDP_R_READ_ERR_EID` | Failure from file read call during RX Class 2 CRC calculation | `cfdpClass`, `srcEid`, `seqNum`, `readSize`, `osStatus` |
| `CfCfdpRDcInvErr` | WARNING_LO | 87 `CF_CFDP_R_DC_INV_ERR_EID` | Unrecognized file directive PDU directive code received for a current transaction | `cfdpClass`, `srcEid`, `seqNum`, `directiveCode`, `subState` |
| `CfCfdpRInactTimerErr` | WARNING_LO | 88 `CF_CFDP_R_INACT_TIMER_ERR_EID` | Expiration of the RX inactivity timer | `cfdpClass`, `srcEid`, `seqNum` |
| `CfCfdpSStartSendInf` | ACTIVITY_LO | 90 `CF_CFDP_S_START_SEND_INF_EID` | File TX transaction initiated | `cfdpClass`, `localEid`, `srcFile`, `destEid`, `destFile` |
| `CfCfdpSSeekFdErr` | WARNING_LO | 91 `CF_CFDP_S_SEEK_FD_ERR_EID` | Failure of lseek call when preparing to send file data PDU | `cfdpClass`, `srcEid`, `seqNum`, `fileOffset`, `osStatus` |
| `CfCfdpSReadErr` | WARNING_LO | 92 `CF_CFDP_S_READ_ERR_EID` | Failure of read file call when preparing to send file data PDU | `cfdpClass`, `srcEid`, `seqNum`, `actualBytes`, `osStatus` |
| `CfCfdpSAlreadyOpenErr` | WARNING_LO | 94 `CF_CFDP_S_ALREADY_OPEN_ERR_EID` | Failure to send metadata PDU due to file already being open | `cfdpClass`, `srcEid`, `seqNum`, `srcFile` |
| `CfCfdpSOpenErr` | WARNING_LO | 95 `CF_CFDP_S_OPEN_ERR_EID` | Failure in file open call when preparing to send metadata PDU | `cfdpClass`, `srcEid`, `seqNum`, `srcFile`, `osStatus` |
| `CfCfdpSSeekEndErr` | WARNING_LO | 96 `CF_CFDP_S_SEEK_END_ERR_EID` | Failure in file lseek to end of file call when preparing to send metadata PDU | `cfdpClass`, `srcEid`, `seqNum`, `srcFile`, `osStatus` |
| `CfCfdpSSeekBegErr` | WARNING_LO | 97 `CF_CFDP_S_SEEK_BEG_ERR_EID` | Failure in file lseek to beginning of file call when preparing to send metadata PDU | `cfdpClass`, `srcEid`, `seqNum`, `srcFile`, `osStatus` |
| `CfCfdpSInvalidSrErr` | WARNING_LO | 100 `CF_CFDP_S_INVALID_SR_ERR_EID` | Bad segment request values in received NAK PDU relating to a current transaction | `cfdpClass`, `srcEid`, `seqNum`, `badSegmentRequests` |
| `CfCfdpSPduNakErr` | WARNING_LO | 101 `CF_CFDP_S_PDU_NAK_ERR_EID` | Failure processing received NAK PDU relating to a current transaction | `cfdpClass`, `srcEid`, `seqNum` |
| `CfCfdpSPduEofErr` | WARNING_LO | 102 `CF_CFDP_S_PDU_EOF_ERR_EID` | Failure processing received ACK PDU relating to a current transaction | `cfdpClass`, `srcEid`, `seqNum` |
| `CfCfdpSEarlyFinErr` | WARNING_LO | 103 `CF_CFDP_S_EARLY_FIN_ERR_EID` | Early FIN PDU received prior to completion of a current transaction | `cfdpClass`, `srcEid`, `seqNum` |
| `CfCfdpSDcInvErr` | WARNING_LO | 104 `CF_CFDP_S_DC_INV_ERR_EID` | Unrecognized file directive PDU directive code received for a current transaction | `cfdpClass`, `srcEid`, `seqNum`, `directiveCode`, `subState` |
| `CfCfdpSNonFdPduErr` | WARNING_LO | 105 `CF_CFDP_S_NON_FD_PDU_ERR_EID` | Received a non-file directive PDU on a send transaction | `cfdpClass`, `srcEid`, `seqNum` |
| `CfCfdpSAckLimitErr` | WARNING_LO | 106 `CF_CFDP_S_ACK_LIMIT_ERR_EID` | Timed out the limit number of times waiting for an ACK PDU for the EOF PDU on a current transaction | `peerEid`, `seqNum` |
| `CfCfdpSInactTimerErr` | WARNING_LO | 107 `CF_CFDP_S_INACT_TIMER_ERR_EID` | Send transaction activity timeout expired | `srcEid`, `seqNum` |
| `CfCfdpSFileMoved` | ACTIVITY_LO | 108 `CF_CFDP_S_FILE_MOVED_EID` | Source File has been moved after a TX transaction This occurs when the move directory is configured | `cfdpClass`, `srcEid`, `seqNum`, `subjectFile`, `moveDest`, `osStatus` |
| `CfCfdpSFileRemoved` | ACTIVITY_LO | 109 `CF_CFDP_S_FILE_REMOVED_EID` | Source File has been removed after a successful TX transaction where the "keep" flag was false and there is no move directory configured | `cfdpClass`, `srcEid`, `seqNum`, `subjectFile`, `osStatus` |
| `CfCmdWhistWriteErr` | WARNING_LO | 153 `CF_CMD_WHIST_WRITE_ERR_EID` | Write entry to file did not match expected length | `dataLength`, `osStatus` |
| `CfInfCfdpBufExceed` | ACTIVITY_LO | 166 `CF_EID_INF_CFDP_BUF_EXCEED` | Combined move filename length exceeds buffer size | `destFile` |

<!-- END engine events -->

## 6. Example Uses

```mermaid
sequenceDiagram
    participant G as Ground
    participant M as CfCfdpManager
    participant E as CF engine
    participant C as Com stack
    G->>M: SendFile
    M->>E: CF_CFDP_TxFile
    loop each run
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

Framing, header layout and every other field are the same in the Table 7 reference transfers, and so is the order of PDUs within a transaction. The octet-comparison unit tests fail on a difference of value or order that is not listed here.
Those tests pass with this table. The engine's octets are not rewritten.

| PDU | Field | `CfdpManager` | `CfCfdpManager` | CCSDS 727.0-B-5 |
|---|---|---|---|---|
| ACK of EOF | Directive subtype code | 1 | 0 | 0 |
| Metadata, Class 2 | Closure requested | 1 | 0 | 0 in acknowledged mode |
| FIN after a checksum failure with all data received | Delivery code | 1 (incomplete) | 0 (complete) | not constrained for a failed transaction |
| EOF and FIN with an error condition | Fault-location entity ID TLV length | `sizeof(EntityId)` | smallest that holds the ID | either |
| FIN of a Class 2 reception whose file cannot be stored at its destination | Delivery code, file status | 1 (incomplete), 0: octet `0x44` | 0 (complete), 1 (filestore rejection): octet `0x41` | file status 1 is filestore rejection |
| FIN of a Class 2 reception whose file cannot be stored at its destination | Order | FIN when the file cannot be opened, which is before the EOF arrives when the Metadata or File Data PDU arrives first | ACK of EOF first, FIN some cycles later | FIN after the EOF |
| Class 2 reception with a destination outside `rx_dir` | PDUs sent | None; the sender repeats its EOF to its ACK limit | FIN with condition code 4, delivery incomplete, file status 1: octet `0x45`, when the Metadata PDU is processed; an EOF that still arrives is acknowledged | not specified |
| ACK of FIN | Transaction status | 2 (terminated) | 1 (active) while the engine has not closed the transaction, 2 after | 1 or 2 by the state of the transaction |
| ACK of FIN sent after the engine closed the transaction | Header transmission mode | 0 (acknowledged) | 1 (unacknowledged) | 0 |

**Other differences a deployment can observe**

| Area | `CfdpManager` | `CfCfdpManager` |
|---|---|---|
| `dataIn` | async; a full queue asserts | guarded; queues on the internal port `pduIn` and holds up to 32 buffers beyond the share of PDUs for return with `RxBufferDropped` reason `QUEUE_FULL` (section 3.2) |
| Events | 84 typed events | 28 of them retained with the same identifier; protocol detail arrives as the 60 typed events of the engine (Table 5a), whose names, texts and arguments are the engine's, not `CfdpManager`'s |
| Reception file | Destination opened directly when Metadata arrives first | Always a temporary file in `tmp_dir`, moved to the destination after the checksum passes; `tmp_dir` needs room for every reception in progress |
| `rx_keep_incomplete = KEEP` | Incomplete file kept at the destination or temporary path | Kept at `<tmp_dir>/<source EID>_<sequence>.tmp`; a later reception with the same source and sequence number overwrites it |
| Temporary names | Per channel | One `tmp_dir`; a reception whose source EID and sequence number are active on another channel is dropped |
| FIN for a transaction no longer held | Acknowledged with status unrecognized | Acknowledged while the engine holds the finished transaction (not for an abandoned send, see the abandon row); dropped after it is recycled, so a peer that lost every ACK of FIN ends at its ACK limit |
| Cancel of a Class 2 send before its EOF | EOF with condition code cancel request received | No EOF: the engine stops sending and closes the transaction. The receiving peer ends the reception at its own NAK or inactivity limit, and its FIN is acknowledged (reference transfer R4) |
| Abandon of a send before its EOF | Transaction freed | The unmodified engine would hold the transaction for ever: `CF_CFDP_S_Tick` does not run the recycling timer in the data sub-state. The shim sets the sub-state to complete before `CF_CFDP_FinishTransaction`, as `CF_CFDP_S_CheckState` does, and the transaction is recycled after twice `ack_timer`, as any closed transaction. A File Data NAK that the abandoned send has not answered is dropped: the engine would retry it on the closed file every cycle, with a fault count and an event for each try, and keep other sends of the channel waiting. A PDU that the peer sends for an abandoned transaction while the engine holds it (a FIN for a send, an EOF for a reception, which the engine would acknowledge up to its ACK limit, with the fault) is not given to the engine and is counted in `recvDropped`; it restarts the hold, as in the engine, so that the transaction is not started again as a new reception while the peer sends |
| File Data PDU of a reception whose file is complete and being checksummed | Ignored: the checksum has its own position | Not given to the engine and counted in `recvDropped`: the engine keeps the checksum position where it keeps the end of the last File Data PDU, and the PDU would fail the checksum or, past the file size, keep it from ending |
| Closed transaction | Held until a timer of twice `ack_timer` passes, and counted against `MaxSimultaneousRx` until then | Held in the channel's queue (`queueTxActive`, `queueRx`) until the engine's hold timer passes, twice `ack_timer` after any end (`CF_CFDP_FinishTransaction` sets the hold state before it arms the timer), counted again from each PDU of the peer for the transaction; a canceled Class 2 reception first waits for the ACK of its FIN, up to `inactivity_timer`; a held reception counts against `MaxSimultaneousRx` |
| End of a Class 1 reception | When its EOF arrives: checksum, store and hold in the handling of that PDU | Over the cycles after its EOF: one cycle for each of the engine's sub-states (gap check, checksum at `RxCrcCalcBytesPerCycle` a cycle (rounded up to a multiple of `R2CrcChunkSize`), store, completion), then the hold |
| Receptions beyond `MaxSimultaneousRx` on a channel | PDUs dropped without an event; a Class 1 file is lost, a Class 2 sender retransmits | The same, with `CfCfdpRxDroppedErr` (or `EngineEventsSuppressed`). A Class 1 reception of a file of no more than `RxCrcCalcBytesPerCycle` octets holds its place for `2 * ack_timer` seconds and 6 cycles, counted from the cycle after its EOF arrives (one cycle more for each further `RxCrcCalcBytesPerCycle` octets, the value rounded up to a multiple of `R2CrcChunkSize`), six more than in `CfdpManager`, so the rate of Class 1 files a channel stores without loss is lower: of 20 files of 300 octets with `ack_timer` 2, at one file a cycle `CfdpManager` stores 20 and `CfCfdpManager` 10, at two a cycle 14 and 5, at six a cycle 5 and 5; with `ack_timer` 5, at one file in three cycles 20 and 17, at one in four 20 and 20. These figures are at one cycle a second, where the time is `2 * ack_timer + 6` cycles. The six cycles are cycles, not seconds: at 10 cycles a second (section 3.4) the place is held `2 * ack_timer` seconds and about 0.6 s, and 20 of 20 files at one a second are stored (unit test at 1, 10 and 100). A deployment that receives more than `MaxSimultaneousRx` Class 1 files in that time on a channel runs the component at a higher rate, raises `MaxSimultaneousRx`, lowers `ack_timer`, or uses Class 2 |
| Class 2 send whose EOF is not acknowledged within `ack_limit` | `TxFileTransferFailed` with `conditionCode` 18, the transaction status ACK limit without EOF | `TxFileTransferFailed` with `conditionCode` 7: the engine records NAK limit reached (`CF_CFDP_S2_CheckState_DATA_EOF`); `faultAckLimit` counts it |
| Abandon of a transaction that has no error status | `TxFileTransferCompleted` or `RxFileTransferCompleted`, and `TransactionAbandoned` | `TxFileTransferFailed` or `RxFileTransferFailed` with `conditionCode` 15, and `TransactionAbandoned`: an abandoned transfer did not complete. A Class 2 reception that is abandoned or canceled while it waits for the ACK of its FIN is reported failed in the same way, although its file is stored at the destination; the file was announced on `fileAnnounce` when it was stored. `RxIncompleteFileKept` is raised only for a temporary file that exists |
| `PlaybackSourcePathTooLong`, `PlaybackDestinationPathTooLong` | One per skipped entry | At most 10 of each in 60 seconds |
| PDU for a send of this component that has sent nothing yet | Given to the transaction | Dropped, Table 4 |
| Too-large source file, telemetry | `faultFileSizeMismatch` | `faultFileSeek`: the refusal is a failed seek of the engine |
| Too-large polled file | Refused each interval | Refused each interval, with `TxFileTooLarge` and `TxFileTransferFailed` each time |
| Received PDU with the CRC flag or a version other than 1 | Dropped | Dropped by the wrapper, Table 4 |
| `tmp_dir`, `fail_dir` | Per channel | Channel 0 value for all channels |
| `nack_limit` | Bounds NAK rounds | No effect. The engine times and bounds NAK rounds with `ack_timer` and `ack_limit`: a reception with a gap sends a NAK every `ack_timer` seconds and one cycle, fails after `ack_limit` + 1 of them go unanswered, and counts `faultAckLimit`; `faultNakLimit` stays 0 |
| `dequeue_enabled` | Gates pending transfers | No effect |
| `PostInactivitySendRetries` | Extra send attempts after inactivity | No effect |
| Playback file whose transfer fails after it was opened | Left in place | Moved to `fail_dir` when set |
| Polled file whose transfer fails after it was opened, `fail_dir` empty | Deleted | Left in place and sent again every interval |
| Playback or polled file that cannot be opened, is already open or is too large | Left in place | Left in place; a polled one is tried again every interval |
| Source file that a send in progress of this instance has open | Sent again, any number at once | The engine refuses a second send of a file it has open, whether commanded, by `fileIn`, playback or poll: the command or `fileIn` is accepted and `TxFileQueued` raised, then `TxFileTransferFailed` with condition code 4 and `STATUS_ERROR` on `fileDoneOut` follow. A send started after the first has ended succeeds. One file is sent to two entities or on two channels one after the other |
| Empty `tmp_dir` | Receives | Replaced by the default `tmp_dir`, with `ConfigUnsupported` `TMP_DIR` |
| `ack_limit` of 0 | Class 1 receptions and Class 2 sends complete | The engine ends a Class 1 reception and a Class 2 send as failed; use 1 or more |
| Size asked of `bufferAllocate` | The size of the PDU + the packet descriptor (2 octets by default) | `MaxPduSize` + the packet descriptor for every PDU, since the engine asks for the buffer before it encodes the PDU; the size of the buffer sent on `dataOut` is that of the PDU + the descriptor in both. A buffer pool sized for small PDUs must have as many buffers of `MaxPduSize` + the descriptor as PDUs can be outstanding (`Output.EveryPduAsksForABufferOfTheLargestPduAndTheDescriptor`) |
| Longest path (source, destination, `fileIn` name, received destination) | `MaxFilePathSize` characters | `MaxFilePathSize` - 1 characters: the engine holds a path with its terminator in `MaxFilePathSize` octets. A playback or poll entry of `MaxFilePathSize` characters is skipped with `PlaybackSourcePathTooLong` or `PlaybackDestinationPathTooLong` (`maxLength` is `MaxFilePathSize` - 1; `Directories.OverLongEntriesAreSkippedAndReported`), and a file a `CfdpManager` peer sends with a destination name of `MaxFilePathSize` characters is not stored: a resolved destination of `MaxFilePathSize` characters is rejected with `RxDestPathRejected` (`RxPath.DestinationLongerThanAFilePathIsRejected`), and the engine rejects a Metadata PDU that carries a name of that length, so that the reception ends at the inactivity timer (measured once with a `CfdpManager` sender; no unit test, since the sender of the unit tests names 40 octets at most) |
| Time of completion | A Class 1 send is reported complete in the cycle of its EOF, a received file is at its destination in the cycle of its EOF | The engine reports a send, stores a received file and reports a reception some cycles later: with `ack_timer` 2, a 3000-octet file is reported sent after 5 (Class 1) and 9 (Class 2) cycles instead of 1 and 4, and is stored after 7 and 8 cycles instead of 1. The FIN of a Class 2 reception follows its EOF by the cycles of the checksum (file size over `RxCrcCalcBytesPerCycle`, the value rounded up to a multiple of `R2CrcChunkSize`) plus these: a sender that waits a fixed time for the FIN can need a larger `RxCrcCalcBytesPerCycle` than with `CfdpManager` (measured with the YAMCS `CfdpService` and a 1 000 000-octet Class 2 uplink at the default 65 536: FIN 7 s after the YAMCS inactivity report with `CfdpManager`, transfer completed; 12 s with `CfCfdpManager`, file stored and intact but transfer reported failed by YAMCS; with 1 048 576 no report and completed) |
| Temporary files after a reset | Left in `tmp_dir` | Left in `tmp_dir`; the deployment clears `tmp_dir` at start |
| Largest file | 2^32 - 1 octets | 2^31 - 1 octets sent or received, the engine's signed file offset |
| Zero-length source file | Refused | Sent |
| Instances per process | Any, running in parallel | Any, one at a time inside the engine |
| Engine storage | From the allocator | From the allocator, `CfBridge_StorageSize()`, 356 208 octets at the default configuration on a 64-bit host (pinned by `EngineStorage.FitsTheDesignBound`) |
| Linking | Any | Not together with cFE or OSAL |

The 56 `CfdpManager` events with no `CfCfdpManager` counterpart: `FailKeepFileMove`, `FailPollFileMove`, `FailPduHeaderDeserialization`, `FailPduSerialization`, `FailMetadataPduDeserialization`, `FailFileDataPduDeserialization`, `FailEofPduDeserialization`, `FailAckPduDeserialization`, `FailFinPduDeserialization`, `FailNakPduDeserialization`, `RxAckLimitReached`, `RxTempFileCreated`, `RxFileCreateFailed`, `RxCrcMismatch`, `RxNakLimitReached`, `RxSeekFailed`, `RxWriteFailed`, `RxFileDataOutOfBounds`, `RxFileSizeMismatch`, `RxEofCancelReceived`, `RxEofWithError`, `RxSeekCrcFailed`, `RxReadCrcFailed`, `RxEofMdSizeMismatch`, `RxDataPastMdSize`, `RxFileRenameFailed`, `RxFileReopenFailed`, `RxInactivityTimeout`, `RxInvalidDirectiveCode`, `TxAckLimitReached`, `TxInactivityTimeout`, `TxZeroLengthFile`, `TxFileOpenFailed`, `TxFileShortRead`, `TxFileSeekFailed`, `TxSendMetadataFailed`, `TxEarlyFinReceived`, `TxInvalidNakPdu`, `TxInvalidSegmentRequests`, `TxNonFileDirectivePduReceived`, `TxInvalidDirectiveCode`, `TxFileTransferStarted`, `MetadataReceived`, `FileDataSegmentMetadata`, `ChunklistUnavailable`, `UnhandledPduInIdleState`, `RxTransactionLimitReached`, `InvalidDestinationEid`, `MaxTxTransactionsReached`, `PlaybackDirOpenFailed`, `PlaybackDirSlotUnavailable`, `DanglingFileHandleClosed`, `PlaybackDirReadFailed`, `ResetFreedTransaction`, `FileRemoveFailed`, `TxLateFinAcked`.

**Security**

| Item | Statement |
|---|---|
| Untrusted input | `dataIn` buffers. Table 4 and the engine's decoder bound every read by the PDU length. |
| Authentication | None in CFDP; the link and network layers own it. |
| `rx_dir` empty | Receptions may be stored anywhere the process can write, as in `CfdpManager`. Set `rx_dir`. |
| Symbolic links | Not resolved by the containment check, as in `CfdpManager`. |
| Source of a send inside `tmp_dir` | The wrapper tells a reception's file from a sent file by its path: the source of a move or removal that equals the temporary name of an active reception (`<tmp_dir>/<entity>_<sequence>.tmp`) is taken for that reception's file. A send, commanded or polled, of a file with such a name that ends while that reception is active would have its move to `move_dir` or `fail_dir` checked against `rx_dir` and, if it passes, announced. Do not send from `tmp_dir`, and keep it out of polled and playback directories. |
| Destination that names a temporary file | A sender chooses the destination name, and a reception that completes overwrites the file of that name: any file in `rx_dir`, or anywhere when `rx_dir` is empty. That includes `<tmp_dir>/<entity>_<sequence>.tmp`, the temporary file of another reception, which then fails. A deployment that sets `rx_dir` keeps `tmp_dir` outside it. |
| File Data beyond the declared size | Once the Metadata PDU of a reception has arrived, a write or seek of its temporary file past the declared file size fails and the reception ends as failed, as in `CfdpManager`; before, the receive limit applies. When the Metadata PDU arrives after File Data, a temporary file that is already larger than the declared size ends the reception with file size error (condition code 6, `faultFileSizeMismatch`). A File Data PDU that arrives before the Metadata PDU can still grow the temporary file up to the receive limit until then; the file is not stored. |
| `tmp_dir` on another file system | A completed reception is moved from `tmp_dir` to its destination with `Os::FileSystem::moveFile`, which copies the whole file when the two are on different file systems. The copy runs in one handler call, with the engine lock held, for a time that grows with the file (seconds for tens of megabytes), and the component serves no other message meanwhile. `run` queues a message each cycle during it, and a full queue asserts (section 3.2): with the smallest reserve of 4 messages a copy longer than 4 s asserts at one cycle a second, longer than 0.4 s at 10 and 40 ms at 100. The size of the file is the sender's choice. Such a move is also not atomic: when the copy fails part way (destination file system full) a partial file is left under the destination name, in place of any earlier file of that name; when the copy succeeds and the removal of the temporary file fails, the whole file is at the destination, but the move counts as failed: the reception is reported with `RxFileTransferFailed` (condition code 4), the file is not announced, and the temporary file stays. Put `tmp_dir` on the file system of `rx_dir` and of the destinations, where the move is a rename. |
| `rx_keep_incomplete = KEEP` (the default, as in `CfdpManager`) | Every failed reception leaves its temporary file in `tmp_dir`, one per source entity and sequence number, each up to the receive limit. CFDP is not authenticated, so a sender of PDUs can fill the file system of `tmp_dir`. Set `DELETE`, or bound `tmp_dir` with a quota or a housekeeping task, when the link is not authenticated. |
| Event text | File names from PDUs appear in engine events and in the file-name arguments of `RxFileTransferCompleted`, `RxFileTransferFailed`, `TxFileTransferCompleted`, `TxFileTransferFailed`, `RxDestPathRejected`, `TxFileTooLarge`, and `TxFileQueued` and `SendFileInitiateFail` of a `fileIn` request, and names of directory entries in `PlaybackSourcePathTooLong` and `PlaybackDestinationPathTooLong`; octets outside 0x20 to 0x7E are replaced by `?` in all of them, and the rate of engine events is capped. |
| Queue overflow | Received PDUs hold at most the queue depth less a reserve (section 3.2); up to 32 `dataIn` buffers beyond that are held and returned on `dataInReturn` by the component thread, with `RxBufferDropped` reason `QUEUE_FULL`, so a burst of PDUs does not make `run`, `dataReturnIn` or a command assert. Buffers beyond those take the reserve, and the component asserts when the queue is full, as `CfdpManager` does on the PDU that finds its queue full; the queue depth plus 32 is sized to the buffer pool of the senders. The other asynchronous ports assert when the queue is full of their own messages, as in `CfdpManager`. |

## 8. Tests

Unit tests are in `test/ut`. `test/int` holds a pytest suite for the GDS integration test API that runs against any deployment with two cross-wired instances of the component.

The `test/int` suite reads six environment variables: `CFCFDP_NUM_CHANNELS` (default 2), `CFCFDP_ZERO_LENGTH` (default 1; 0 leaves out the empty file), `CFCFDP_SENDER` and `CFCFDP_RECEIVER` (instance names, default `cfdpA` and `cfdpB`), `CFCFDP_DEST_EID` (entity ID of the receiver, default 43) and `CFCFDP_DIR` (a directory that the flight software and the test can both read and write; default a temporary directory made for the run, which requires both on one host).
Its tests send a file in each class on each channel and files of 0, 1 and 65536 octets and compare the stored file, check that a frozen channel holds a send until it is thawed, and check the events of a missing source file, an invalid channel and an unknown transaction, the `ChannelTelemetry` counters of a transfer, and `ResetCounters`. Files go from sender to receiver; run it again with the two names and the entity ID swapped for the other direction.
The Table 8 system tests are run with the `CrossFile` deployment of the `fprime-crossfile` repository, which holds two instances cross-wired through a link that can drop PDUs, and with `fprime-yamcs`. SYS-1, SYS-2 and SYS-4 are that deployment built with `CfdpManager`, `CfCfdpManager` or one of each as its two instances, run with its own test plan and with `test/int`, where `CFCFDP_ZERO_LENGTH=0` leaves out the 0-octet file when the sender is `CfdpManager`, which refuses an empty source (section 7); SYS-3 is the same deployment commanded through `fprime-yamcs`.
The unit-test executable links the autocoded tester files of `CfdpManager` from that module's build directory and depends on its unit-test target, since `CfdpManager` is the peer and the reference of the differential tests; and the `Dictionary` tests read the `.fpp` and `.fppi` files of both components from the source tree. The executable therefore runs from a build of the source tree, not from an installed copy.

**Table 7 - Reference transfers**

Each is run on `CfdpManager` and on `CfCfdpManager` with the same parameters, local entity 42, peer 43 and first sequence number. The peer is a `CfdpManager` instance behind a link that withholds or alters the PDUs named in the last column.
`OutgoingFileChunkSize` is 981, `max_outgoing_pdus_per_cycle` is 1, `ack_timer` is 3, `ack_limit` is 2 and `inactivity_timer` is 10, so each implementation emits at most one PDU per cycle.
The emitted PDUs of each transaction are compared octet by octet in order after the Table 6 fields are set aside; the cycle on which each is emitted and the number of times a PDU is repeated in a row are not compared. Separate unit tests pin each Table 6 value on both implementations.

| # | Role | Class | File | Scripted peer behavior |
|---|---|---|---|---|
| R1 | Sender | 1 | 3000 octets | none |
| R2 | Sender | 2 | 3000 octets | ACK of EOF, FIN, complete |
| R3 | Sender | 2 | 5000 octets | NAK of two segments, then ACK of EOF and FIN |
| R4 | Sender | 2 | 3000 octets | cancel command after the second File Data PDU; compared up to the cancel, see the cancel row of the other differences |
| R5 | Receiver | 1 | 3000 octets | Metadata, File Data, EOF |
| R6 | Receiver | 2 | 3000 octets | Metadata, File Data, EOF, ACK of FIN |
| R7 | Receiver | 2 | 3000 octets | second File Data PDU withheld until NAK |
| R8 | Receiver | 2 | 3000 octets | EOF with a wrong checksum |
| R9 | Sender, Receiver | 2 | 100 octets | entity IDs and sequence numbers 255, 256, 65535, 65536, 2^24 - 1 and 2^24 |
| R10 | Sender | 2 | 3000 octets | no response, until the ACK limit ends the transaction |
| R11 | Receiver | 2 | 3000 octets | Metadata and one File Data PDU, then silence until inactivity ends the transaction |
| R12 | Receiver | 2 | 3000 octets | File Data and EOF first, Metadata after the NAK |
| R13 | Sender | 2 | 3000 octets | as R2, with the first ACK of FIN withheld so that the FIN is repeated |

**Table 8 - System tests**

| Test | Title | Requirements | Pass rule |
|---|---|---|---|
| SYS-1 | `CfdpManager` and `CfCfdpManager` cross-wired in one deployment | 001, 002, 005, 033 | Received file SHA-256 equals sent file, both classes, both directions, two channels at once |
| SYS-2 | Two `CfCfdpManager` deployments cross-wired with injected loss | 002, 003, 008 | Class 2 files identical at 0, 5, 10 and 20 percent PDU loss |
| SYS-3 | Ground transfer with fprime-yamcs | 001, 002, 011 | Uplink and downlink files identical, both classes |
| SYS-4 | `FileHandlingCfdp` subtopology with the instance type swapped | 034 | Deployment builds; `SendFile` downlink completes; `test/int` passes |
| SYS-5 | Two `CfCfdpManager` instances cross-wired, their rate group at 1, 10 and 100 cycles a second with `configure` given the same rate | 047 | The SYS-1 matrix passes at each rate; `test/int` passes at each rate, its freeze test and its event timeouts being in seconds |

**Unit tests**

The unit tests run in the default configuration: `FwPacketDescriptorType` of two octets (the `CfdpManager` peer of the tests writes two), `FileNameStringSize` 240 and `MaxFilePathSize` 200. In it the shim's refusal of an engine file or directory call for a path longer than `FileNameStringSize` (section 3.6) cannot occur, and the `tmp_dir` bound is `MaxFilePathSize` - 32, so no unit test decides those two branches for a smaller Os path limit; the lengths of the `tmp_dir` tests follow the bound of the configuration they are built in. The `rx_dir` and destination buffers of `FileNameStringSize` octets do refuse in the default configuration: `RxPath.ReceiveDirectoryThatCannotBeResolvedRejectsTheReception` decides the first and `RxPath.DestinationThatDoesNotFitAnOsPathIsRejected` the second.

| Test | Requirements |
|---|---|
| `cf-vendor-check`: `cf/` equals `cf/SHA256SUMS`, whose digest is held in `VendorCheck.cmake` | 039 |
| Dictionary comparison of commands, parameters, telemetry and retained events with `CfdpManager` | 035, 036 |
| Table 7 R1 to R4, R9, R10, R13: emitted octets | 001, 002, 008, 018, 031 |
| Table 7 R5 to R9, R11, R12: emitted octets and stored file | 001, 002, 003, 004, 009, 031, 032 |
| Two channels sending and receiving at once | 005 |
| An empty `tmp_dir` is replaced by the default and reported | 037, 038 |
| Table 6 rows of a file that cannot be stored and of a destination outside `rx_dir`, on both implementations | 025, 031 |
| Control octets of a PDU file name are replaced in the wrapper events; the file is stored under its own name | 021 |
| Directory playback and polling, `move_dir`, `DELETE` | 006, 007, 010 |
| Playback and poll entry failing at the ACK limit, with and without `fail_dir`; entry that cannot be opened; entry already open | 045 |
| ACK limit, inactivity, zero timers | 008, 009, 015 |
| `fileIn` success, engine refusal, queue full, partial file | 011, 022 |
| Freeze, suspend, resume, cancel, abandon, reset counters, telemetry | 012, 017, 018, 019, 020 |
| `FuzzReceive`: 100 000 random, truncated and mutated PDUs, among them zero-length File Data and offset plus length overflow when the mutation produces them; File Data at the largest offset | 013 |
| Table 4, one test per row | 028 |
| Over-long playback source and destination entries | 014 |
| Source file of 2^31 octets (sparse) by `SendFile`, `fileIn`, playback and polling, with `fail_dir` set | 016 |
| Command argument validation, wrong-state commands | 023 |
| `rx_dir` at Metadata and at move, `rx_keep_incomplete`, receive limit declared and received | 024, 025, 026, 027 |
| `rx_dir` changed during a reception: refused at the move with `RxDestPathRejected`; destination that cannot be resolved | 024, 025 |
| Destination that fills the Os path buffer (refused for the engine path length) and one octet more (refused as not resolvable) | 025 |
| Every argument of the transfer, path and size events against the transaction, on channel 1 | 021, 036 |
| `recvErrors`, `recvDropped`, `recvSpurious`, `faultRxEofError`, `faultTxEofError`, `sentEofCanceled` each driven to a known value | 020 |
| Parameters loaded after `configure`, as a topology does | 041 |
| `run` at 1, 10 and 100 cycles a second: transfers in both classes and directions; the repeat of an EOF, the inactivity failure, the hold of a finished reception and the poll interval each after the same seconds; 20 Class 1 files at one a second; a timer and a poll interval that do not fit the engine's count; a rate of zero asserts | 047 |
| Each engine event, raised as the engine raises it, arrives as its typed event with its arguments and not as text (`EngineEventCases.cpp`, generated, 60 tests); the argument reader on each conversion, on strings with a precision, cut and made printable, and on what it refuses; an identifier raised with another text and an unknown identifier are forwarded as text; typed events count against the budget of a cycle; a reception and a checksum failure raise the engine's typed events and no text event; `cf-engine-events-check` | 051 |
| Each stored file announced once with its destination, after it is stored; a reception that stores no file and a sent file are not; a Class 2 file stored and then abandoned while it waits for the ACK of its FIN is announced once | 048 |
| Bound channel: `SendFile`, `PlaybackDirectory`, `PollDirectory` and `fileIn` for another entity refused, the bound entity and an unbound channel accepted; PDUs of a sender and of a receiver of another entity dropped; a channel bound after a poll, a playback and a waiting send to another entity were accepted stops each with one event, sends nothing, and frees their slots, also while it is frozen; a send made active without a buffer, or suspended, is stopped; the waiting send is abandoned and not a reception with its numbers; a playback in progress reads no further entry; the drop reason of a PDU that fails two checks; the default binds no channel | 049 |
| Parameters equal `CfdpManager`'s in name, type, default and order, then `ChannelPeers`; `ChannelConfig` default equal to `CfdpManager`'s | 037, 050 |
| The same recorded Class 1 files given to `CfdpManager` and to `CfCfdpManager` as receiver, at rates below and above what `MaxSimultaneousRx` carries: the number each stores (section 7, other differences) | 001 |
| A File Data PDU of a reception in or past its checksum, inside the file and past its size, in both classes, is counted in `recvDropped` and the file is stored | 001, 002, 009 |
| File Data past the declared size, before and after the Metadata PDU, by seek and by write; Metadata last with a correct size; the receive limit with no size declared; a zero-length file received | 001, 002, 027 |
| Abandon of a Class 2 reception whose file is stored; a PDU for a send queued before a change of `LocalEid`; the entity ID in the event of a reception that ends before a new `LocalEid` reaches the engine | 019, 028, 041 |
| Reference transfers with loss assert that the loss and the recovery took place in both runs | 031 |
| ACK of the FIN of a reception that failed at its inactivity timer opens no second reception and leaves the kept file whole; only Metadata, File Data and EOF of a sender start a reception | 013, 026 |
| `fileIn` defaults of channel, destination and keep; `TxFileQueued` of a `fileIn` transfer; engine not ready after `cleanup` | 011, 037, 042 |
| Poll interval between reads; priority and class of playback and poll files; flow freeze of one channel only | 006, 007, 012 |
| Engine event type to event, text of the engine with octets of a PDU file name replaced, event throttles | 021, 036 |
| Entity ID of the admission checks is the one the engine holds; file names of a reception without Metadata | 013, 021 |
| Source read error and truncated source with more than one PDU per cycle: read once | 043 |
| PDU limit per cycle including 0, buffer exhaustion | 029, 030 |
| Completion events, engine event forwarding and cap | 021, 040 |
| Table 1, one test per row including unsupported values | 037, 038, 041 |
| Engine not initialized; file open, read, write, seek, rename errors | 042, 043 |
| `SendFile` and `fileIn` of a missing file and of a 2^31-octet file: exactly one failure report each | 016, 021, 022, 043 |
| Same source entity and sequence number on two channels | 028 |
| Metadata, File Data and EOF of a sender with `LocalEid` as source entity | 028 |
| Twice `MaxCommandedPlaybackFilesPerChan` `SendFile` commands for a missing file, then a valid file completes | 011, 043 |
| Polled directory with one too-large and one valid file, two intervals | 007, 016 |
| Ping | 044 |
| Abandoned send that owes an EOF or an ACK of FIN; abandoned, canceled send with a File Data NAK pending: no PDU, no fault count, the next send of the channel is not kept waiting, also when the chunk lists of the channel have gone round; PDU of the peer for an abandoned transaction the engine holds; a later transaction in its place acknowledges a repeated FIN | 013, 019 |
| More Class 2 receptions with a lost File Data PDU than a channel has chunk lists | 002, 003 |
| Pending sends abandoned out of order are released once; a reception with the sequence number of an abandoned send is received | 019 |
| Metadata, File Data and EOF with the direction of a receiver start no reception; a commanded send on the channel of a `fileIn` transfer is not reported on `fileDoneOut`; control octets of a `fileIn` source name are replaced in `TxFileQueued` | 011, 013 |
| Abandon of a Class 2 reception that owes a NAK, a FIN or an ACK of EOF: no PDU, no assertion; suspend then abandon of `MaxSimultaneousRx` receptions frees them all | 013, 019 |
| `FuzzReceive` issues Cancel, Abandon, Suspend and Resume commands between the buffers | 013 |
| Reception in both classes of a file whose checksum takes four times `inactivity_timer`: completes | 001, 002, 009 |
| Allocator that returns a buffer smaller than asked for: returned on its channel, `BuffersExhausted`, send continues later | 030 |
| `SendFile` beyond `MaxCommandedPlaybackFilesPerChan` on a channel: `EXECUTION_ERROR`, `SendFileInitiateFail` with the file name; other channel unaffected; accepted again after one ends | 011 |
| `dataIn` burst beyond its share of the queue: returned, `QUEUE_FULL`, reception continues; a cycle, a returned buffer, a command and a ping queued behind a burst are all served | 013 |
| Metadata with `LocalEid` as source and destination entity, with either direction bit: dropped, and the send with that sequence number completes | 028 |
| `move_dir` whose target does not fit `MaxFilePathSize`: no move, source kept | 010 |
| `cleanup` with a queued `fileIn` request and a running `fileIn` transfer: `STATUS_ERROR` on `fileDoneOut` for each, once | 022 |
| End of a send leaves the Metadata request of another send, and of a send with its sequence number; the setup failure of a send with the number of one that ends is reported once | 013, 021 |
| `RxCrcCalcBytesPerCycle` at 2^32 - 1 | 037 |
| `EngineStorage`: `CfBridge_StorageSize()` at most 512 KiB | 046 |

Component Development Checklist: [checklist.md](checklist.md)
