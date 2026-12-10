# Svc::StaticMemory Component

The StaticMemory component is a drop in replacement for Svc::BufferManager that allocates memory out of a static pool of
memory. This allows for allocations of known sizes and usage patterns to avoid extra dynamic memory complexity at the
expense of extra allocations.

**Note:** the static memory component operates under the following caveats.

1. Each port index has dedicate memory and should be assigned to one allocator
2. Memory sizes are fixed size
3. Memory must be deallocated before being allocated again.

**See:** Svc::BufferManager for usage examples.

## Requirements

| Name | Description | Validation |
|---|---|---|
| STAMEM-001 | The static memory shall allocate a fixed block per port index | unit test |
| STAMEM-002 | The static memory shall define allocate and deallocate ports shadowing Svc::BufferManager | unit test |


## Design

### Component Diagram

![Component Svc.StaticMemory](img/StaticMemory.svg)

### Ports

| Name | Kind | Port Type | Use Case |
|---|---|---|---|
| `bufferAllocate` | guarded input, `[StaticMemoryAllocations]` | `Fw.BufferGet` | Allocates the fixed block of its index |
| `bufferDeallocate` | guarded input, `[StaticMemoryAllocations]` | `Fw.BufferSend` | Releases the fixed block of its index |

## Configuration

StaticMemory number of allocations and ports are configured using `AcConstants.fpp` as shown below. This sets the number
of allocate and deallocate port indices as well as the memory segments.

```
@ Number of static memory allocations
constant StaticMemoryAllocations = 4
```

The size of each memory segment is set in `StaticMemoryConfig.hpp` as shown below.

```c++
STATIC_MEMORY_ALLOCATION_SIZE = 2048
```

This means the total memory used is `StaticMemoryAllocations` * `STATIC_MEMORY_ALLOCATION_SIZE` bytes. 


## Example Uses

The diagram below shows the main operation: a client allocates the block of its port index and later returns it.

```mermaid
sequenceDiagram
    participant client as Client component
    participant mem as StaticMemory
    client->>mem: bufferAllocate[i](size)
    mem->>mem: assert size fits and block i is free
    mem->>mem: mark block i allocated
    mem-->>client: Fw::Buffer over block i
    client->>mem: bufferDeallocate[i](fwBuffer)
    mem->>mem: assert block i is allocated and fwBuffer lies within it
    mem->>mem: mark block i free
```

## Change Log

| Date | Description |
|---|---|
| 2020-12-21 | Initial Draft |

Component Development Checklist: [checklist.md](checklist.md)
