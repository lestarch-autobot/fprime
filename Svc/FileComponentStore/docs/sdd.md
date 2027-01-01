# Svc::FileComponentStore (Active Component)

## 1. Introduction

`Svc::FileComponentStore` lets other components keep state across restarts.
A client component sends a store request or a load request on a port and
receives one completion call with a status when the request is finished.
Each value is a record: a block of bytes, identified by the client and a
record number, and labelled with a type tag chosen by the client.
The request and completion ports form the `Svc.ComponentStore` interface;
`Svc::FileComponentStore` is the implementation of that interface that keeps
records in files through `Os::File`. A store for another storage medium is a
separate component that implements the same interface.

## 2. Requirements

| ID | Requirement | Verification |
|---|---|---|
| SVC-FCS-001 | The store shall accept a store request carrying record number, type tag and data buffer. | Unit Test; System Test L2-1, L2-2 |
| SVC-FCS-002 | The store shall accept a load request carrying record number, type tag and destination buffer. | Unit Test; System Test L2-1, L2-2 |
| SVC-FCS-003 | The store shall answer each request with one completion carrying status and the request's buffer. | Unit Test; System Test L2-1, L2-3 |
| SVC-FCS-004 | A request shall return to its caller before any storage operation for it starts. | Unit Test |
| SVC-FCS-005 | Absent later failure, interruption or erase, a load shall return the latest store unwritten or completed `OK`. | Unit Test; System Test L2-4, L2-5, L3-1 |
| SVC-FCS-006 | A load of a record with no unwritten store shall read the record from storage. | Unit Test |
| SVC-FCS-007 | A request shall read or change only records of the client connection it arrived on. | Unit Test |
| SVC-FCS-008 | A record stored with status `OK` shall load with identical bytes after a software restart. | Unit Test; System Test L3-1, L3-2, L3-3 |
| SVC-FCS-009 | The store shall keep two copies of each record, each protected by a CRC-32. | Unit Test; System Test L5-1, L5-2, L7-1 |
| SVC-FCS-010 | The first store of a record shall write both copies. | Unit Test |
| SVC-FCS-011 | A later store shall replace a copy absent, unreadable or failing CRC-32, else the older copy. | Unit Test |
| SVC-FCS-012 | Each copy shall be written by atomic file replacement. | Unit Test |
| SVC-FCS-013 | After process kill during a store, a load shall return the previous or new value. | Unit Test |
| SVC-FCS-014 | A load shall return the most recently stored copy whose CRC-32 verifies. | Unit Test |
| SVC-FCS-015 | A load with one copy absent, unreadable or failing CRC-32 shall complete `OK`. | Unit Test |
| SVC-FCS-016 | A load completing `OK` from a single copy shall emit a `WARNING_LO` event. | Unit Test |
| SVC-FCS-017 | A load finding no verifying copy shall complete with `CORRUPT` and emit a `WARNING_HI` event. | Unit Test |
| SVC-FCS-018 | A load of a record with no copy shall complete `NOT_FOUND` and emit `WARNING_LO`. | Unit Test; System Test L5-3, L6-2 |
| SVC-FCS-019 | A load whose type tag differs from the stored tag shall complete with `TAG_MISMATCH`. | Unit Test |
| SVC-FCS-020 | A load whose buffer is smaller than the record shall complete with `BUFFER_TOO_SMALL`. | Unit Test |
| SVC-FCS-021 | A load meeting several failures shall report the first of: `CORRUPT`, `TAG_MISMATCH`, `BUFFER_TOO_SMALL`. | Unit Test |
| SVC-FCS-022 | A load completing without `OK` shall return its buffer with size zero. | Unit Test; System Test L5-2, L5-3, L5-4 |
| SVC-FCS-023 | A store whose storage operation fails shall complete with `STORAGE_ERROR` and emit a `WARNING_HI` event (limit: SVC-FCS-045). | Unit Test |
| SVC-FCS-024 | In `ON_REQUEST` write mode each store shall be written to storage before its completion. | Unit Test |
| SVC-FCS-025 | In `ON_SCHEDULE` mode each unwritten store shall be written, then completed, at the schedule call. | Unit Test |
| SVC-FCS-026 | A store of a record with an unwritten store shall complete the unwritten store `SUPERSEDED`. | Unit Test; System Test L2-4, L2-5 |
| SVC-FCS-027 | Write mode shall follow the configured value whether or not the schedule input is connected. | Unit Test |
| SVC-FCS-028 | A request with record number at or above the configured count shall complete with `INVALID_RECORD`. | Unit Test |
| SVC-FCS-029 | A request whose buffer has a null address or zero size shall complete with `INVALID_BUFFER`. | Unit Test |
| SVC-FCS-030 | A store whose data size exceeds the configured record size shall complete with `TOO_LARGE`. | Unit Test |
| SVC-FCS-031 | A request arriving while the request queue is full shall complete with status `BUSY`. | Unit Test |
| SVC-FCS-032 | After the erase-record command, a load of that record shall complete with `NOT_FOUND`. | Unit Test; System Test L6-2, L7-1 |
| SVC-FCS-033 | After the erase-all command, a load of any record shall complete with `NOT_FOUND`. | Unit Test |
| SVC-FCS-034 | An erase-record command naming a client or record out of range shall respond `VALIDATION_ERROR`. | Unit Test |
| SVC-FCS-035 | An erase command whose storage operation fails shall respond `EXECUTION_ERROR` and emit a `WARNING_HI` event (limit: SVC-FCS-045). | Unit Test |
| SVC-FCS-036 | An erase shall complete each unwritten store of an erased record with `SUPERSEDED`. | Unit Test |
| SVC-FCS-037 | The store shall report telemetry counts of stores and loads completed `OK`. | Unit Test; System Test L2-1, L2-3 |
| SVC-FCS-038 | The store shall report telemetry counts of unwritten stores and completions neither `OK` nor `SUPERSEDED`. | Unit Test; System Test L5-2, L5-3 |
| SVC-FCS-039 | The request and completion ports shall be an FPP interface separate from the component. | Inspection |
| SVC-FCS-040 | After a store completes `STORAGE_ERROR`, a load shall return the previous or the new value. | Unit Test |
| SVC-FCS-041 | A request completed `INVALID_RECORD`, `INVALID_BUFFER`, `TOO_LARGE`, `BUSY`, `TAG_MISMATCH` or `BUFFER_TOO_SMALL` shall emit a `WARNING_LO` event (limit: SVC-FCS-045). | Unit Test; System Test L2-2, L5-4, L6-1 |
| SVC-FCS-042 | An erase-all command whose key argument differs from the defined key shall respond `VALIDATION_ERROR`. | Unit Test |
| SVC-FCS-043 | An erase command arriving while the request queue is full shall respond `BUSY`. | Unit Test |
| SVC-FCS-044 | A load of a record with an unwritten store shall return the unwritten store's bytes. | Unit Test; System Test L2-4, L2-5 |
| SVC-FCS-045 | After 10 storage-failure, 10 rejected-store or 10 rejected-load events, that event shall stop until 60 seconds after the first; the limit applies per event. | Unit Test |

Rows 014 to 018 apply to a load of a record with no unwritten store; SVC-FCS-044 covers the other case. Rows 019 and 020 apply to every load. SVC-FCS-011 applies when at least one copy is not unreadable (its file could be opened and read); otherwise SVC-FCS-023 applies.

Aspects with no requirement: hardware I/O does not apply, because the component reaches storage only through `Os::File` and `Os::FileSystem`. Runtime performance does not apply beyond SVC-FCS-004, because the request states no timing goal. Memory use is bounded by SVC-FCS-028 and SVC-FCS-030 and the configured sizes of section 3.3.

### 2.1. External References

| Document | Identifier / Revision | Type | Governs |
|---|---|---|---|
| F Prime CRC-32 (`Utils/Hash/Crc32`), IEEE 802.3 polynomial | nasa/fprime `devel` ea3fc93 | Other | the CRC-32 of SVC-FCS-009 |

## 3. Design

### 3.1. Component Diagram

![Component Svc.FileComponentStore](img/FileComponentStore.svg)

### 3.2. Ports

The first four ports are the `Svc.ComponentStore` interface (`Svc/Interfaces/ComponentStore.fpp`), which every store implementation imports.
A client connects all four at one explicit port index; that index is its client number and is part of the identity of its stored records.
The model matches `storeDoneOut` with `storeIn`, `loadDoneOut` with `loadIn`, and `loadIn` with `storeIn`.
A client component may import `Svc.ComponentStoreClient` for its side of the four ports.

| Name | Kind | Type | Purpose |
|---|---|---|---|
| `storeIn` | async input, hook, `[ComponentStoreClientPorts]` | `Svc.ComponentStoreRequest` | Store request, buffer holds the data |
| `loadIn` | async input, hook, `[ComponentStoreClientPorts]` | `Svc.ComponentStoreRequest` | Load request, buffer is the destination |
| `storeDoneOut` | output, `[ComponentStoreClientPorts]` | `Svc.ComponentStoreDone` | Store completion, returns the buffer |
| `loadDoneOut` | output, `[ComponentStoreClientPorts]` | `Svc.ComponentStoreDone` | Load completion, returns the filled buffer |
| `schedIn` | async input, drop | `Svc.Sched` | Writes held stores in `ON_SCHEDULE` mode |
| `pingIn` | async input, drop | `Svc.Ping` | Health ping |
| `pingOut` | output | `Svc.Ping` | Health ping reply |

On queue overflow the port hooks complete the request with `BUSY` on the caller's thread, before the request call returns, and emit `StoreRejected` (`storeIn`) or `LoadRejected` (`loadIn`).
The command hooks respond `BUSY` to the command dispatcher.
Every other completion is called on the component's thread.

### 3.3. State

| Name | Values | Meaning |
|---|---|---|
| `m_writeMode` | `ON_REQUEST`, `ON_SCHEDULE` | When accepted stores are written; `ON_REQUEST` before `configure` |
| `m_directory` | file path | Directory holding the record files; empty before `configure` |
| `m_pending[client][record]` | empty, or buffer and type tag | Store received and not yet written (`ON_SCHEDULE` only) |
| `m_storesCompleted`, `m_loadsCompleted`, `m_storesPending` | `U32` | Telemetry counts, component thread only |
| `m_requestsFailed` | `std::atomic<U32>` | Telemetry count, also incremented by the port hooks on caller threads |
| `m_chunk` | `U8[FW_FILE_CHUNK_SIZE]` | Buffer for header, checksum and CRC computation |

Telemetry channels are written on the component's thread, at the end of each dispatched message. Counts wrap to zero at 2^32.
The component holds no record-sized buffer: record data is read into and written from the client's buffer, and the CRC is computed in `FW_FILE_CHUNK_SIZE` pieces.

| Resource | Amount |
|---|---|
| `m_pending` | `ComponentStoreClientPorts * FileComponentStoreRecordsPerClient` entries (64) of one `Fw::Buffer` and one `U32` |
| Load | reads two files, three data passes at worst, or none when the record has a held store |
| Store | reads and verifies two files (header, size, CRC in pieces), then one write, flush and rename (two of each for a first store) |
| One `schedIn` call, worst case | one store for each of the 64 records |
| `ERASE_ALL` | up to three removals for each of the 64 records |

### 3.4. Configuration and Setup

```fpp
constant ComponentStoreClientPorts = 8
constant FileComponentStoreRecordsPerClient = 8
constant FileComponentStoreMaxRecordSize = 4096
```

Number of clients of any store, and the number of records per client and largest record data size in bytes of this store (`config/AcConstants.fpp`).

```cpp
fileComponentStore.configure(Fw::String("/store"), Svc::FileComponentStore_WriteMode::ON_SCHEDULE);
```

Sets the record directory and the write mode, once, before the component task starts; it creates the directory with `Os::FileSystem::createDirectory` if absent.
Without `configure`, or with a directory that cannot be created, stores complete `STORAGE_ERROR` and loads `NOT_FOUND`.
A directory creation failure in `configure` is kept and emitted as `StorageError` with `op` `MKDIR`, client 0 and record 0, at the first dispatched message.

```fpp
instance fileComponentStore: Svc.FileComponentStore base id 0x6000 \
  queue size 20 stack size Default.STACK_SIZE priority 21
```

The priority is a background value, below the rate groups, since the thread waits on file flushes.

### 3.5. Client Buffers

The store never copies record data into memory of its own: it keeps the client's `Fw::Buffer` from the request call until the completion call.
A client must not read, write or free a buffer during that time.

| Request | Buffer is held until | Buffers a client needs |
|---|---|---|
| Store, `ON_REQUEST` mode | the write finishes | one for each store in flight |
| Store, `ON_SCHEDULE` mode | the next `schedIn` call, or an earlier store or erase of the same record (`SUPERSEDED`) | for each record, one more than the number of stores it sends between two `schedIn` calls, at most two if it waits for `SUPERSEDED` before reusing |
| Load | the read finishes | one for each load in flight |

A store buffer is sized to the data: its `size` is the number of bytes stored, at most `FileComponentStoreMaxRecordSize`.
A load buffer is sized to the largest record the client expects; a smaller one ends in `BUFFER_TOO_SMALL`.
The store holds at most `ComponentStoreClientPorts * FileComponentStoreRecordsPerClient` store buffers in `ON_SCHEDULE` mode, plus the requests in its queue.
These counts assume each `schedIn` call is dispatched and finishes before the next; a dropped call or a long batch (section 7) holds buffers for a further period, so a client keeps a spare or waits for completions.

### 3.6. Port Handlers

#### 3.6.1. storeIn

Checks, in this order: record number below `FileComponentStoreRecordsPerClient` (`INVALID_RECORD`), buffer with non-null address and non-zero size (`INVALID_BUFFER`), size at most `FileComponentStoreMaxRecordSize` (`TOO_LARGE`); a failed check completes the request with that status and emits `StoreRejected`.
In `ON_REQUEST` mode it writes the record and completes; in `ON_SCHEDULE` mode it completes any held store of that record with `SUPERSEDED` and holds the new one, keeping the client's buffer until the write.

#### 3.6.2. loadIn

Checks the record number and buffer as `storeIn` does, without the `TOO_LARGE` check; a failed check, `TAG_MISMATCH` or `BUFFER_TOO_SMALL` emits `LoadRejected`.
If the record has a held store (`ON_SCHEDULE` mode), the load is answered from the held buffer and type tag, with the same `TAG_MISMATCH` and `BUFFER_TOO_SMALL` checks, and storage is not read.
Otherwise it reads both copies from storage, verifies each, and completes with the newest valid copy, or with a failure status and buffer size zero.
The copy whose header is newer is read first. The data of a copy that fits is read straight into the client's buffer and its CRC is computed over the bytes placed there, so the bytes delivered are the bytes checked; if it does not verify, the copy is rejected and the other copy is read the same way.
A copy that does not fit is verified in pieces through `m_chunk`, so that `CORRUPT` is decided before `BUFFER_TOO_SMALL`.
A load does not repair a rejected copy; the next store of that record does.

#### 3.6.3. schedIn

Admitted in `ON_SCHEDULE` mode; ignored in `ON_REQUEST` mode.
It writes every held store and completes each with `OK` or `STORAGE_ERROR`.
One call writes at most `ComponentStoreClientPorts * FileComponentStoreRecordsPerClient` records; loads, commands and pings queued behind it wait for all of them.

#### 3.6.4. pingIn

Always admitted.
It echoes the key on `pingOut`.

#### 3.6.5. ERASE_RECORD, ERASE_ALL

`ERASE_RECORD` admits a client and record number in range; `ERASE_ALL` admits `key` equal to `ERASE_ALL_KEY` (`0x45524153`). Otherwise they respond `VALIDATION_ERROR` and emit `EraseInvalid` or `EraseAllKeyInvalid`.
They complete held stores of the erased records with `SUPERSEDED` and remove both copies and the temporary file from storage, responding `EXECUTION_ERROR` if a removal fails.
An erase that is interrupted or fails may leave one copy, which a later load returns `OK`; the operator repeats the command.

## 4. Data Product and File Formats

Each record copy is one file, `<directory>/c<client>_r<record>.a` or `.b`.
A write goes to `<directory>/c<client>_r<record>.tmp` with `Os::File`, is flushed with `Os::File::flush`, and is renamed over the copy it replaces with `Os::FileSystem::rename` (not `moveFile`, whose copy fallback is not atomic).
A store that finds no valid copy is a first store and writes both copies with `generation` 1; a later store replaces an invalid copy if there is one, otherwise the older copy.
A store that finds both copies rejected because the file could not be opened or read (defect `OPEN` or `READ`) is not a first store: it completes `STORAGE_ERROR`, emits `StorageError` with `op` `READ` and the `Os::File` status of copy A's failure, and changes nothing on storage, because either copy may hold the current value.
A `.tmp` file found at a store is overwritten; a load never reads it.

| File part | FPP type |
|---|---|
| Header | `Svc.FileComponentStore.RecordHeader`, F Prime serialization (big-endian) |
| Data | `dataSize` bytes |
| Checksum | `U32`, big-endian: `Utils::crc32_ieee802_3_update` (`Utils/Hash/Crc32/Crc32.hpp`) over header then data, starting from `0xFFFFFFFF`, stored complemented |

The checksum does not use the project-configurable `Utils::Hash`, so the file format is the same in every project.

| Header field | Type | Value |
|---|---|---|
| `magic` | `U32` | `0x46435331` |
| `version` | `U8` | `1` |
| `client` | `U16` | Client number |
| `recordNumber` | `U16` | Record number |
| `typeTag` | `U32` | Type tag of the store request |
| `generation` | `U32` | One more than the newest valid copy, modulo 2^32 |
| `dataSize` | `U32` | Number of data bytes, 1 to `FileComponentStoreMaxRecordSize` |

Copy X is newer than copy Y when `(X.generation - Y.generation) mod 2^32` is from 1 to 2^31 - 1. Copies of equal generation hold the same data; copy A is used.

## 5. Ground Interface

### 5.1. Commands

| Command | Arguments | Description |
|---|---|---|
| `ERASE_RECORD` | `client: U16`, `recordNumber: U16` | Erase both copies of one record |
| `ERASE_ALL` | `key: U32` | Erase every record of every client; `key` must equal `ERASE_ALL_KEY` |

`client` is the port index at which a component is connected to `storeIn`; the deployment's topology is the map from client number to component.

### 5.2. Parameters

The component has no parameters.

### 5.3. Telemetry

| Telemetry channel | Type | Description |
|---|---|---|
| `StoresCompleted` | `U32` | Store requests completed with `OK` |
| `LoadsCompleted` | `U32` | Load requests completed with `OK` |
| `RequestsFailed` | `U32` | Requests completed with a status other than `OK` or `SUPERSEDED` |
| `StoresPending` | `U32` | Stores received and not yet written |

### 5.4. Events

| Event | Severity | Throttle | Description |
|---|---|---|---|
| `RecordNotFound` | warning low | none | A load found no copy of the record |
| `RecordCopyInvalid` | warning low | none | A load rejected one copy and used the other |
| `RecordCorrupt` | warning high | none | A load rejected both copies |
| `StorageError` | warning high | 10 per 60 s | A storage operation of a store or erase failed |
| `StoreRejected` | warning low | 10 per 60 s | A store completed `INVALID_RECORD`, `INVALID_BUFFER`, `TOO_LARGE` or `BUSY` |
| `LoadRejected` | warning low | 10 per 60 s | A load completed `INVALID_RECORD`, `INVALID_BUFFER`, `BUSY`, `TAG_MISMATCH` or `BUFFER_TOO_SMALL` |
| `RecordErased` | activity high | none | `ERASE_RECORD` removed a record |
| `EraseInvalid` | warning low | none | `ERASE_RECORD` named a client or record out of range |
| `EraseAllKeyInvalid` | warning low | none | `ERASE_ALL` carried a wrong key |
| `AllErased` | activity high | none | `ERASE_ALL` finished; carries the count of records not removed |

A throttle is one count per event, not per record. Load events are not throttled; their rate is the clients' load rate. `RequestsFailed` counts every failure, throttled or not.

## 6. Example Uses

```mermaid
sequenceDiagram
    participant C as Client
    participant S as FileComponentStore
    participant F as Os File
    participant R as Rate group
    C->>S: storeIn(record, typeTag, buffer)
    Note over S: ON_SCHEDULE mode, store is held
    R->>S: schedIn
    S->>F: write temporary file, flush, rename over older copy
    S->>C: storeDoneOut(record, OK, buffer)
    C->>S: loadIn(record, typeTag, buffer)
    Note over S: no held store for the record
    S->>F: read copies A and B
    S->>C: loadDoneOut(record, OK, buffer)
```

## 7. Idiosyncrasies

| Out of scope | Owner |
|---|---|
| Dumping records to the ground | A separate component |
| Serializing a typed value into the buffer | The client |
| Allocating the request buffer | The client |
| Storage media other than `Os::File` | Another implementation of `Svc.ComponentStore` |
| Loss of stores held in `ON_SCHEDULE` mode at power loss, at a failed write (`STORAGE_ERROR`) or at an erase; a load may have returned such a value before the loss | The deployment's choice of write mode |
| Records follow the port index, not the component: after re-wiring, erase or migrate the affected records | The deployment's topology, which keeps client indices unchanged across software versions |
| A store held in `ON_SCHEDULE` mode completes only at a `schedIn` call; with `schedIn` unconnected it never completes and `StoresPending` stays above zero | The deployment's topology; a client that needs a deadline times the request itself |
| A ping reply waits for a full write batch or erase-all | The deployment's health ping limits and schedule rate |
| A full request queue (one client, or schedule calls during a long batch) makes other clients `BUSY`, drops `schedIn` and `pingIn` calls, and makes erase commands respond `BUSY`; `Svc.Health` reports a dropped ping as FATAL | The deployment's queue size and schedule rate; the client's own request rate |
| A client that repeats a failing load emits one event per load | The client's load rate |
| A record whose two copies stay unreadable (defect `OPEN` or `READ`) cannot be stored until `ERASE_RECORD` or `ERASE_ALL` removes them; its loads complete `CORRUPT` | The operator |
| Checking a record's copies without loading it | A separate component (with dump) |

## Tests

<!-- fth:tests:begin -->
_Generated by `fth render-sdd-tests` from the plan — do not edit by hand; the package renderer fails when this table and the plan disagree._

| Test | Purpose | Requirements |
|---|---|---|
| L0-1 | Shows the running image reports the versions named in the manifest. | — |
| L0-2 | Shows markers round-trip and the store telemetry packet is sampled. | — |
| L2-1 | Shows a stored record completes OK once and loads back with identical bytes. | SVC-FCS-001, SVC-FCS-002, SVC-FCS-003, SVC-FCS-037 |
| L2-2 | Shows the largest record stores and loads, and one byte more completes TOO_LARGE. | SVC-FCS-001, SVC-FCS-002, SVC-FCS-041 |
| L2-3 | Shows two clients using one record number each load their own data. | SVC-FCS-003, SVC-FCS-037 |
| L2-4 | Shows a second store supersedes the first and a load returns the held bytes. | SVC-FCS-005, SVC-FCS-026, SVC-FCS-044 |
| L2-5 | Shows the same as L2-4 for a second client and the largest record. | SVC-FCS-005, SVC-FCS-026, SVC-FCS-044 |
| L3-1 | Shows the latest value stored OK loads with identical bytes after a restart. | SVC-FCS-005, SVC-FCS-008 |
| L3-2 | Shows a stored record and a record being re-stored load complete after a process kill. | SVC-FCS-008 |
| L3-3 | Shows the same as L3-2 for a 4096-byte record. | SVC-FCS-008 |
| L5-1 | Shows a load with copy A damaged completes OK from copy B. | SVC-FCS-009 |
| L5-2 | Shows a load with both copies damaged completes CORRUPT with size zero. | SVC-FCS-009, SVC-FCS-022, SVC-FCS-038 |
| L5-3 | Shows a load of a record never stored completes NOT_FOUND with size zero. | SVC-FCS-018, SVC-FCS-022, SVC-FCS-038 |
| L5-4 | Shows a wrong type tag completes TAG_MISMATCH and a short buffer BUFFER_TOO_SMALL. | SVC-FCS-022, SVC-FCS-041 |
| L6-1 | Shows out-of-range requests and erase commands are rejected and change no record. | SVC-FCS-041 |
| L6-2 | Shows the erase-record command removes that record only. | SVC-FCS-018, SVC-FCS-032 |
| L7-1 | Shows both erase commands remove records and new files hold two CRC-protected copies. | SVC-FCS-009, SVC-FCS-032 |
<!-- fth:tests:end -->

## Unit-test list

| Test | Description | Requirements |
|---|---|---|
| StoreLoad | A store completes once with its buffer; a load returns the same bytes. | SVC-FCS-001, SVC-FCS-002, SVC-FCS-003, SVC-FCS-005, SVC-FCS-037 |
| AsyncReturn | A request returns before any Os call is made for it. | SVC-FCS-004 |
| LoadReadsStorage | Each load with no held store opens and reads the record files. | SVC-FCS-006 |
| Restart | A second component instance on the same directory loads the stored bytes. | SVC-FCS-008 |
| ClientIsolation | Clients using one record number never see each other's data. | SVC-FCS-007 |
| TwoCopies | The first store writes copies A and B, each with a valid CRC-32. | SVC-FCS-009, SVC-FCS-010 |
| ReplaceOrder | Later stores replace an invalid copy first, otherwise the older copy. | SVC-FCS-011 |
| GenerationWrap | The newer copy is chosen correctly across generation wraparound. | SVC-FCS-011, SVC-FCS-014 |
| AtomicReplace | A copy is written to a temporary file, flushed, then renamed. | SVC-FCS-012 |
| InterruptedStore | Stopping or failing a store at any Os call leaves the previous or new value. | SVC-FCS-013, SVC-FCS-040 |
| NewestValidCopy | A load returns the valid copy with the newest generation. | SVC-FCS-014 |
| OneCopyBad | Each defect of one copy still loads OK with one low warning. | SVC-FCS-015, SVC-FCS-016 |
| BothCopiesBad | Each defect pair completes CORRUPT with size zero and a high warning. | SVC-FCS-017, SVC-FCS-022 |
| NotFound | A load of an unstored record completes NOT_FOUND with a low warning. | SVC-FCS-018, SVC-FCS-022 |
| TagMismatch | A load with another type tag completes TAG_MISMATCH with size zero. | SVC-FCS-019, SVC-FCS-022 |
| BufferTooSmall | A load buffer one byte short completes BUFFER_TOO_SMALL with size zero. | SVC-FCS-020, SVC-FCS-022 |
| FailurePrecedence | CORRUPT is reported before TAG_MISMATCH, and TAG_MISMATCH before BUFFER_TOO_SMALL. | SVC-FCS-021 |
| StorageError | Each failing Os call of a store completes STORAGE_ERROR with a high warning. | SVC-FCS-023 |
| WriteOnRequest | In ON_REQUEST mode the file is written before the completion call. | SVC-FCS-024 |
| WriteOnSchedule | In ON_SCHEDULE mode stores are written and completed only at schedIn. | SVC-FCS-025 |
| Superseded | A second store before schedIn completes the first SUPERSEDED. | SVC-FCS-026 |
| ModeIgnoresConnection | Each mode behaves the same with schedIn connected and unconnected. | SVC-FCS-027 |
| LoadHeldStore | A load of a record with a held store returns the held bytes. | SVC-FCS-044, SVC-FCS-005 |
| LoadHeldStoreChecks | A load from a held store applies the tag and buffer-size checks. | SVC-FCS-044, SVC-FCS-019, SVC-FCS-020 |
| InvalidRecord | Record numbers at and above the configured count complete INVALID_RECORD. | SVC-FCS-028, SVC-FCS-022 |
| InvalidBuffer | Null-address and zero-size buffers complete INVALID_BUFFER. | SVC-FCS-029 |
| TooLarge | Data at the size limit stores; one byte more completes TOO_LARGE. | SVC-FCS-030 |
| QueueFull | Requests arriving at a full queue complete BUSY on the caller's thread. | SVC-FCS-031, SVC-FCS-022 |
| EraseRecord | ERASE_RECORD removes both copies of that record only. | SVC-FCS-032 |
| EraseAll | ERASE_ALL with the key removes every record of every client. | SVC-FCS-033 |
| EraseValidation | Out-of-range ERASE_RECORD and wrong-key ERASE_ALL respond VALIDATION_ERROR. | SVC-FCS-034, SVC-FCS-042 |
| EraseStorageError | A failing remove responds EXECUTION_ERROR with a high warning. | SVC-FCS-035 |
| EraseHeldStore | An erase completes the held store of each erased record SUPERSEDED. | SVC-FCS-036 |
| EraseQueueFull | Erase commands arriving at a full queue respond BUSY. | SVC-FCS-043 |
| Telemetry | The four channels count OK stores, OK loads, failures and held stores. | SVC-FCS-037, SVC-FCS-038 |
| RequestRejected | Each of the six rejection statuses emits one StoreRejected or LoadRejected event, by request. | SVC-FCS-041 |
| EventLimit | StorageError, StoreRejected and LoadRejected each stop after 10 and resume after 60 seconds. | SVC-FCS-045 |
| Unconfigured | Without configure, stores complete STORAGE_ERROR and loads NOT_FOUND. | SVC-FCS-023, SVC-FCS-018 |
| DirectoryFailure | A directory creation failure is reported once as StorageError MKDIR. | SVC-FCS-023 |
| Ping | pingIn is answered on pingOut with the same key. | — |
| RandomRules | Random requests, faults and restarts agree with a model store; each request completes once. | SVC-FCS-003, SVC-FCS-005, SVC-FCS-007, SVC-FCS-013, SVC-FCS-014, SVC-FCS-026, SVC-FCS-044 |
| — | `Svc.ComponentStore` is an FPP interface in `Svc/Interfaces`: verified by inspection. | SVC-FCS-039 |

Component Development Checklist: [checklist.md](checklist.md)
