# Svc::BufferManager

## 1. Introduction

`Svc::BufferManager` is a passive component.
It allocates a set of fixed-sized buffers as specified by the user. The overall memory for the buffers is allocated by a memory allocator provided to the component at runtime.

**For a detailed guide on how to use the BufferManager component, please refer to the [Buffer Pool Guide](../../../docs/user-manual/framework/memory-management/buffer-pool.md).**

## 2. Requirements

Requirement | Description | Rationale | Verification Method
---- | ---- | ---- | ----
FPRIME-BM-001 | `BufferManager` shall allow the specification of multiple bins of buffers based on the size of the buffer|Allows for some optimization of memory usage if buffers of varying sizes are needed|Test|
FPRIME-BM-002 | `BufferManager` shall allocate the first buffer with capacity at least the requested size from the set of unallocated buffers, starting with the smallest set of buffers.|If a buffer from a smaller pool is not available, allow using larger buffers to avoid starving the user| Test|
FPRIME-BM-003 | `BufferManager` shall return an empty buffer (size = 0) if no buffers are available|Allow the user to decide how to react to no memory|Test|
FPRIME-BM-004 | `BufferManager` shall accept empty returned buffers without an assert|Just send a warning to cover the case where an empty buffer is returned by a component|Test
FPRIME-BM-005 | `BufferManager` shall use a provided Fw::MemAllocator instance to request overall buffer memory|Let the user decide where the memory comes from|Test
FPRIME-BM-006 | `BufferManager` shall allow buffers to be returned in any order|Do not restrict the lifetime or usage of buffers|Test
FPRIME-BM-007 | `BufferManager` shall return a buffer whose size is set exactly to the requested size|Allow callers to use the requested size without checking the underlying allocation size|Test|
FPRIME-BM-008 | `BufferManager` shall assert during setup if the bins with a non-zero `numBuffers` are not ordered by non-decreasing buffer size|The allocation search is a linear first fit over the bins in configuration order, so FPRIME-BM-002 holds only when smaller bins precede larger ones|Test|
FPRIME-BM-009 | `BufferManager` shall return an empty buffer and issue a warning event for a request of size zero, without allocating a buffer|A zero-sized buffer is indistinguishable from the "no buffers available" result to the caller, so serving it would silently consume a buffer|Test|
FPRIME-BM-010 | `BufferManager` shall assert during setup if the bins contain no buffers, or if a non-empty bin has a buffer size of zero|A pool with no buffers is a configuration error (and allocating zero bytes has allocator-dependent results); a bin of zero-sized buffers can never serve a request|Test|
FPRIME-BM-011 | `BufferManager` shall assert if `setup()` is called while already set up|Setting up over a live pool would leak it|Test|
FPRIME-BM-012 | `BufferManager` shall support `setup()` after `cleanup()`: the new pool shall be released by the next `cleanup()` and the current and high-water buffer counts shall restart at zero|Re-initialization must not leak the new pool or attribute the old pool's usage to it|Test|
FPRIME-BM-013 | `BufferManager` shall obtain the pool in the allocation mode given to `setup()`: as a single aggregated allocation, or as one allocation for the tracking structures and one allocation per buffer payload at the requested alignment, every allocation under the configured memory identifier and released by `cleanup()`|Allocators that place, align or guard each buffer separately need each buffer requested on its own|Test|


### 2.1. External References

| Document | Identifier / Revision | Type | Governs |
|---|---|---|---|
| None | - | - | - |

## 3. Design

### 3.1. Component Diagram

![`BufferManager` BDD](img/BufferManagerBDD.jpg "BufferManager")

![Component Svc.BufferManager](img/BufferManager.svg)

### 3.2. Ports

| Name | Kind | Type | Description | Requirements |
|---|---|---|---|---|
| `timeCaller` | `time get` | `Fw.Time` | Port for getting the time | - |
| `tlmOut` | `telemetry` | [`Fw.Tlm`](../../../Fw/Tlm/docs/sdd.md) | Port for emitting Telemetry | - |
| `eventOut` | `event` | [`Fw.Log`](../../../Fw/Log/docs/sdd.md) | Port for emitting events | FPRIME-BM-004 |
| `textEventOut` | `text event` | `Fw.LogText` | Port for emitting text events | - |
| `bufferSendIn` | `guarded input` | [`Fw.BufferSend`](../../../Fw/Buffer/docs/sdd.md) | Receives buffers for deallocation | FPRIME-BM-004, FPRIME-BM-006 |
| `bufferGetCallee` | `guarded input` | [`Fw.BufferGet`](../../../Fw/Buffer/docs/sdd.md) | Receives requests for allocated buffers and returns the buffers | FPRIME-BM-002, FPRIME-BM-003, FPRIME-BM-007 |
| `schedIn` | `guarded input` | [`Svc.Sched`](../../../Svc/Sched/docs/sdd.md) | writes telemetry values (optional, if the user doesn't need BufferManager telemetry) | - |

### 3.3. State

`BufferManager` maintains the following state:

* *m_allocationMode*: The `AllocationMode` given to `setup()` (`SINGLE_AGGREGATED_ALLOCATION` or `INDIVIDUAL_ALLOCATION`), which decides how the pool was obtained and so how `cleanup()` releases it.
* *m_memory*: In `SINGLE_AGGREGATED_ALLOCATION`, the single allocation obtained in `setup()`: the buffer payloads followed by the tracking structures. In `INDIVIDUAL_ALLOCATION`, the allocation holding the tracking structures; each payload is its own allocation, recorded in its tracking structure. All released by `cleanup()`.
* *m_buffers*: The tracking structures, one per buffer in the pool, inside *m_memory* (after the payloads when aggregated).
* *m_currBuffs*, *m_highWater*: The number of buffers currently allocated and the most ever allocated from the current pool (`CurrBuffs`, `HiBuffs`).
* *m_noBuffs*, *m_emptyBuffs*: The number of requests that could not return a buffer (including zero-size requests) and the number of empty buffers returned (`NoBuffs`, `EmptyBuffs`).

`cleanup()` releases the pool whether or not every buffer has been returned; buffers still out become invalid with it. On `setup()` after `cleanup()`, *m_currBuffs* and *m_highWater* restart at zero with the new pool; *m_noBuffs* and *m_emptyBuffs* persist over the lifetime of the instance.

* *AllocatedBuffer::allocated*: Indicates whether a particular buffer in the pool has been allocated to the user.

### 3.4. Configuration and Setup

`BufferManager` maintains the following constants:

* *BUFFERMGR_MAX_NUM_BINS*: The maximum number of bins (i.e. buffers pool of different sizes)

#### Constants

The maximum number of buffer bins is configured in the config file [`config/BufferManagerComponentImplCfg.hpp`](../../../default/config/BufferManagerComponentImplCfg.hpp):

```cpp
namespace Svc {
    static const U16 BUFFERMGR_MAX_NUM_BINS = 10;
}
```

#### Runtime Setup

To configure an instance of `BufferManager`, the following needs to be supplied to its `setup()` method:

- `mgrID`: A unique manager ID for buffer checking
- `memID`: ID passed to the memory allocator
- `allocator`: An `Fw::MemAllocator` instance
- `bins`: A `BufferBins` structure defining the buffer pools (size and number). This is defined by the user, as demonstrated below.
- `alignment` (optional): The alignment requested from the allocator for the buffer payloads, a non-zero power of two. Defaults to `alignof(std::max_align_t)`, the same default as `Fw::MemAllocator::allocate()`.
- `allocationMode` (optional): How the pool is obtained from the allocator, a `BufferManagerComponentImpl::AllocationMode`: `SINGLE_AGGREGATED_ALLOCATION` (the default) or `INDIVIDUAL_ALLOCATION`.

The `setup` method configures the buffer bins, allocates memory for all buffers, and initializes the buffer tracking structures. Every allocation is requested under `memID`, `setup()` asserts if the allocator returns no memory, less than requested, or memory not aligned as requested, and `cleanup()` releases every allocation; see the allocator's documentation for the alignments it honors (`Fw::MallocAllocator`, for example, provides `malloc`'s alignment whatever is requested). The allocation mode decides how the memory is requested:

- `SINGLE_AGGREGATED_ALLOCATION`: one allocation holds the buffer payloads first, packed in bin order, followed by the tracking structures. It is requested at `alignment`, or at the alignment of the tracking structures if that is larger. The first payload starts at the allocation's address, so it has the requested alignment. Each later payload is offset by the preceding buffer sizes only, so its alignment depends on the configured buffer sizes and never on the tracking structure size.
- `INDIVIDUAL_ALLOCATION`: one allocation holds the tracking structures, requested at their own alignment, and then each buffer payload is requested in its own allocation at `alignment`, in bin order, so every payload has the requested alignment. The tracking structures are obtained first because each payload allocation is recorded in its tracking structure as it is obtained. This mode suits allocators that place, align or guard each buffer separately; the `Fw::MemAllocator` contract allows one entity to call `allocate()` several times under the same identifier.

#### Buffer Bins Configuration

Buffer bins are defined using the `BufferBins` structure, which contains an array of `BufferBin` entries. Each bin entry specifies:

- `bufferSize`: The size of each buffer in the bin (in bytes)
- `numBuffers`: number of buffers of `bufferSize` to allocate for this bin

Bins with a non-zero `numBuffers` must be listed in non-decreasing `bufferSize` order (empty bins may appear anywhere); `setup()` asserts otherwise. Buffer requests are served by the first bin in this order that has a free buffer of sufficient size, so this ordering is what makes the smallest suitable buffer the one returned.

Choosing appropriate buffer sizes and counts depends on the expected usage patterns of the system. Users should analyze their application's memory requirements to determine optimal configurations.

**Example configuration:**

```cpp
Svc::BufferManager::BufferBins bins;
memset(&bins, 0, sizeof(bins));
bins.bins[0].bufferSize = 256;   // Small buffers
bins.bins[0].numBuffers = 10;    // 10 small buffers

bins.bins[1].bufferSize = 1024;  // Medium buffers
bins.bins[1].numBuffers = 5;     // 5 medium buffers

bins.bins[2].bufferSize = 4096;  // Large buffers
bins.bins[2].numBuffers = 2;     // 2 large buffers

bufferManager.setup(1, 0, allocator, bins);
```

A real-world usage and configuration example can be found in the [`Svc.ComCcsds` subtopology](../../Subtopologies/ComCcsds/).

The setup behavior traces to the requirements as follows:

| Setup item | Behavior | Requirements |
|---|---|---|
| `setup()` `bins` | Defines the buffer bins by size and count | FPRIME-BM-001 |
| `setup()` `allocator` | `Fw::MemAllocator` that supplies the buffer memory | FPRIME-BM-005 |

### 3.5. Port Handlers

#### bufferGetCallee

When `BufferManager` receives a request for a buffer of size *s* on
[*bufferGetCallee*](#buffergetcallee), it carries out the following steps:

1. If the requested size is zero, issue the `ZeroSizeRequest` WARNING_HI event (throttled), count it in `NoBuffs`, and return an empty buffer without allocating.
2. Search for an unallocated buffer that is big enough to hold the requested buffer size.
3. Mark the buffer as allocated.
4. Set the returned buffer's size to the requested size. The underlying allocation may be larger.
5. Return the `Fw::Buffer` instance to the user.
6. If a free buffer cannot be found, issue the `NoBuffsAvailable` WARNING_HI event (throttled), count it in `NoBuffs`, and return an empty buffer to the user.

#### bufferSendIn

When `BufferManager` receives notification of a free buffer on
[*bufferSendIn*](#buffersendin), it carries out the following steps:

1. Check to see if it is an empty buffer. If so, issue the `NullEmptyBuffer` WARNING_HI event (throttled), count it in `EmptyBuffs`, and return.
2. Extract the manager ID and buffer ID from the context member of the `Fw::Buffer` instance.
3. If they are valid, use the buffer ID to find the allocated buffer.
4. Clear the "allocated" flag to make the buffer available again.

#### schedIn

The `schedIn` port is optional. It doesn't need to be connected for `BufferManager` to function correctly. When `BufferManager` receives a call on this port, it will write all the defined telemetry values.

### 3.6. Assertions

`BufferManager` will assert under the following conditions:

* A returned buffer has the incorrect manager ID.
* A returned buffer has an incorrect buffer ID.
* A returned buffer is returned with a correct buffer ID, but it isn't already allocated.
* A returned buffer has an indicated size larger than originally allocated.
* A returned buffer has a pointer outside the memory originally allocated (a pointer advanced within the buffer is accepted).
* The non-empty bins passed to `setup()` are not ordered by non-decreasing buffer size.
* The bins passed to `setup()` contain no buffers.
* `setup()` is called while the instance is already set up.
* A bin with a non-zero `numBuffers` has a `bufferSize` of zero.
* The alignment passed to `setup()` is zero or not a power of two.
* The allocator returns memory not aligned as requested: the aggregated pool at the requested alignment (or that of the buffer tracking structures if larger); in `INDIVIDUAL_ALLOCATION` each payload at the requested alignment and the tracking structures at their own alignment.
* The allocator returns no memory, or less than requested, for any allocation.

## 4. Ground Interface

### 4.1. Commands

This component has no commands.

### 4.2. Parameters

This component has no parameters.

### 4.3. Telemetry

| Channel | Type | Description | Requirements |
|---|---|---|---|
| `TotalBuffs` | U32 | The total buffers allocated | - |
| `CurrBuffs` | U32 | The current number of allocated buffers | - |
| `HiBuffs` | U32 | The high water mark of allocated buffers | - |
| `NoBuffs` | U32 | The number of requests that couldn't return a buffer | - |
| `EmptyBuffs` | U32 | The number of empty buffers returned | - |

### 4.4. Events

| Event | Severity | Description | Requirements |
|---|---|---|---|
| `NoBuffsAvailable` | warning high | The BufferManager was unable to allocate a requested buffer | - |
| `NullEmptyBuffer` | warning high | The buffer manager received a null pointer and zero-sized buffer as a return. Probably undetected failed buffer allocation | FPRIME-BM-004 |
| `ZeroSizeRequest` | warning high | The buffer manager received a request for a zero-sized buffer and returned an empty buffer | FPRIME-BM-009 |

## 5. Example Uses

### Sequence Diagram

The following sequence diagram shows the procedure for sending a buffer
from one component to another:

1. The sending component requests a buffer *B* on the
[`bufferGetCallee`](#buffergetcallee) port of `BufferManager`.

2. The sending component fills *B* with data and sends it to the receiving
component.

3. The receiving component uses the data in *B*. When done, it sends *B* back
to the [`bufferSendIn`](#buffersendin) port of `BufferManager` for deallocation.

```mermaid
sequenceDiagram
    Sending Component->>BufferManager: Request buffer
    activate Sending Component
    activate BufferManager
    Sending Component->>Receiving Component: Send buffer
    activate Receiving Component
    deactivate Sending Component
    Receiving Component->>BufferManager: Send buffer
    deactivate BufferManager
    deactivate Receiving Component
```

## 6. Idiosyncrasies

| Documented | Observed |
|---|---|
| None | None |

### Assumptions

The design of `BufferManager` assumes the following:

1. `BufferManager` has some maximum number of outstanding allocations, 
set at component initialization, that is never exceeded.

2. The store maintained by `BufferManager` has a fixed size, 
set at component initialization.
This fixed size is never exceeded by the outstanding allocations.

## 7. Tests

Unit tests are in [`test/ut`](../test/ut).

Component Development Checklist: [published checklist](https://nasa.github.io/fprime/Svc/BufferManager/checks/index.html)
