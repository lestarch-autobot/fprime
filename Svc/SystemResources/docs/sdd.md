# SystemResources Component

The system resources component downlinks information about the running F´ system. This information includes:

1. Free Memory
2. CPU load
3. Disk space

These items are downlinked as telemetry channels in response to a rate group port invocation.

**Note:** system resources requires `U64` types to be available on the target architecture.

## Requirements

| Name | Description | Validation |
|---|---|---|
| SVC-SYSTEM-RESOURCES-001 | `Svc::SystemResources` shall write CPU, memory and non-volatile storage telemetry on each `run` port invocation while enabled. | Unit Test |
| SVC-SYSTEM-RESOURCES-002 | `Svc::SystemResources` shall report the utilization percentage of each of up to 16 CPU cores on channels `CPU_00` through `CPU_15` and their average on channel `CPU`. | Unit Test, Inspection |
| SVC-SYSTEM-RESOURCES-003 | `Svc::SystemResources` shall compute CPU utilization as the change in used ticks divided by the change in total ticks since the previous sample, reporting 100 percent when the total has not changed. | Inspection |
| SVC-SYSTEM-RESOURCES-004 | `Svc::SystemResources` shall report total and used system memory in KB on channels `MEMORY_TOTAL` and `MEMORY_USED`. | Unit Test, Inspection |
| SVC-SYSTEM-RESOURCES-005 | `Svc::SystemResources` shall report total and free space of the `/` file system in KB on channels `NON_VOLATILE_TOTAL` and `NON_VOLATILE_FREE`. | Unit Test, Inspection |
| SVC-SYSTEM-RESOURCES-006 | `Svc::SystemResources` shall not write the channels of a resource whose operating system query fails. | Inspection |
| SVC-SYSTEM-RESOURCES-007 | `Svc::SystemResources` shall provide the `ENABLE` command to enable and disable telemetry, and shall be enabled at construction. | Unit Test |

## Design

### Component Diagram

![Component Svc.SystemResources](img/SystemResources.svg)

Special ports: `Time` (time get), `CmdReg` (command reg), `CmdDisp` (command recv), `CmdStatus` (command resp), `LogText` (text event), `Log` (event), `Tlm` (telemetry).

### Ports

| Name | Kind | Type | Use case |
|---|---|---|---|
| `run` | guarded input, `[1]` | `Svc.Sched` | Rate group tick that triggers telemetry |

## Example Uses

```mermaid
sequenceDiagram
    participant RG as Rate group
    participant SR as SystemResources
    participant Os as Os layer
    participant Tlm as Telemetry (Tlm)
    RG->>SR: run
    opt telemetry enabled
        SR->>Os: Os::Cpu::getTicks for each core
        SR->>Tlm: CPU_00 .. CPU_15 (one per core), then CPU
        SR->>Os: Os::Memory::getUsage
        SR->>Tlm: MEMORY_TOTAL, MEMORY_USED
        SR->>Os: Os::FileSystem::getFreeSpace
        SR->>Tlm: NON_VOLATILE_FREE, NON_VOLATILE_TOTAL
    end
```

Component Development Checklist: [checklist.md](checklist.md)
