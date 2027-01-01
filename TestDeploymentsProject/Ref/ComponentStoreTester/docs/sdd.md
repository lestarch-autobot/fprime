# Ref::ComponentStoreTester

## 1. Introduction

`Ref::ComponentStoreTester` is a test component of the `Ref` deployment. It acts as two clients of a `Svc.ComponentStore`, sends store and load requests on command, and reports every completion in an event.
The system tests of `Svc::FileComponentStore` drive it ([test/int](../test/int/README.md)). It is not flight software.

## 2. Requirements

| ID | Requirement | Verification |
|---|---|---|
| REF-CST-001 | `Ref::ComponentStoreTester` shall send, on command, a store request holding the data pattern of a commanded seed. | Unit Test |
| REF-CST-002 | `Ref::ComponentStoreTester` shall send, on command, a load request whose buffer holds no byte of the expected pattern. | Unit Test |
| REF-CST-003 | `Ref::ComponentStoreTester` shall emit one event per completion of a commanded store or load, carrying the received status unchanged; `STORE_ALTERNATE` is excepted. | Unit Test |
| REF-CST-004 | `Ref::ComponentStoreTester` shall report the returned size of a load and the number of returned bytes that differ from the pattern. | Unit Test |
| REF-CST-005 | `Ref::ComponentStoreTester` shall send, on command, two stores and a load of one record in one command handler. | Unit Test |
| REF-CST-006 | `Ref::ComponentStoreTester` shall send, on command, a number of stores of alternating data, each when its buffer is returned, and report the end and the first failure status. | Unit Test |
| REF-CST-007 | `Ref::ComponentStoreTester` shall emit `UnexpectedCompletion` for a completion that matches no outstanding request. | Unit Test |
| REF-CST-008 | `Ref::ComponentStoreTester` shall emit `Started` once when its task starts. | Unit Test |

## 3. Design

### 3.1. Ports

| Name | Kind | Type | Description |
|---|---|---|---|
| `storeOut` | `output` [2] | `Svc.ComponentStoreRequest` | Store request of client 0 or 1 |
| `loadOut` | `output` [2] | `Svc.ComponentStoreRequest` | Load request of client 0 or 1 |
| `storeDoneIn` | `async input` [2] | `Svc.ComponentStoreDone` | Completion of a store |
| `loadDoneIn` | `async input` [2] | `Svc.ComponentStoreDone` | Completion of a load |

These are the ports of `Svc.ComponentStoreClient`, one set per client; the port index is the client number.
The component has no ping port: a tester that hangs fails the test that waits for its event.

### 3.2. Data pattern

Byte `i` of a record with seed `s` is the low 8 bits of one xorshift32 step (13, 17, 5) from `s XOR ((i + 1) * 0x9E3779B9)`, with a zero start value replaced by `0xFFFFFFFF`.

### 3.3. Requests and completions

There are four store buffers and four load buffers of 4097 bytes, in separate memory; 4097 is one byte more than `FileComponentStoreMaxRecordSize`.
A load buffer is filled before it is sent: each byte is the complement of the expected byte, changed in one bit where `LOAD_EITHER` would otherwise match its second pattern.
A completion belongs to an outstanding request when the client, record number, buffer address and buffer capacity all match and a stored buffer has the size it was sent with. Any other completion emits `UnexpectedCompletion` and changes nothing.
Limit: `STORE_ALTERNATE` sends each returned buffer again at once, so a second completion of one of its stores matches the new request and is counted as that request's completion, not reported.

### 3.4. Commands

`OK` means the request was sent; its outcome is reported by event only.
A client above 1, a size above 4097 or fewer than 2 alternating stores gives `VALIDATION_ERROR`. Too few free buffers, or a second `STORE_ALTERNATE`, gives `BUSY`. Nothing is sent in either case.

| Command | Arguments | Event at completion |
|---|---|---|
| `STORE` | client, recordNumber, typeTag, size, seed | `StoreDone` |
| `LOAD` | client, recordNumber, typeTag, capacity, seed | `LoadDone` |
| `STORE_STORE_LOAD` | client, recordNumber, typeTag, size, seedA, seedB | two `StoreDone`, one `LoadDone` |
| `STORE_ALTERNATE` | client, recordNumber, typeTag, size, seedA, seedB, stores | one `StoreAlternateDone` after the last store |
| `LOAD_EITHER` | client, recordNumber, typeTag, capacity, seedA, seedB | `LoadEitherDone`, for the seed with fewer mismatches |

### 3.5. Setup

The instance needs a queue of at least one message per buffer (8) plus the commands in flight.

## 4. Unit tests

| Test | Requirements |
|---|---|
| Started | REF-CST-008 |
| Pattern, Store | REF-CST-001, REF-CST-003 |
| Load | REF-CST-002, REF-CST-003, REF-CST-004 |
| StoreStoreLoad | REF-CST-005 |
| StoreAlternate, StoreAlternateFailure | REF-CST-006 |
| LoadEither | REF-CST-002, REF-CST-004 |
| Unexpected | REF-CST-007 |
| Refused | Commands that cannot be sent (section 3.4) |
