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
| SVC-SYSTEM-RESOURCES-001 | `Svc::SystemResources` shall sample CPU, memory and non-volatile storage usage and write the resulting telemetry on each `run` port invocation while enabled, and shall write no telemetry while disabled. | Unit Test |
| SVC-SYSTEM-RESOURCES-002 | `Svc::SystemResources` shall report the utilization percentage of each of the first 16 CPU cores reported by the operating system on channels `CPU_00` through `CPU_15`. | Unit Test, Inspection |
| SVC-SYSTEM-RESOURCES-003 | `Svc::SystemResources` shall compute CPU utilization as the change in used ticks divided by the change in total ticks since the previous sample, reporting 100 percent when the total has not changed. | Inspection |
| SVC-SYSTEM-RESOURCES-004 | `Svc::SystemResources` shall not write the channel of a CPU core whose tick query fails or whose used or total tick counter is lower than in the previous sample. | Inspection |
| SVC-SYSTEM-RESOURCES-005 | `Svc::SystemResources` shall write channel `CPU` on every enabled `run` invocation with the average utilization of the cores written in that invocation, or 0 when no core was written. | Unit Test, Inspection |
| SVC-SYSTEM-RESOURCES-006 | `Svc::SystemResources` shall report total and used system memory in KB on channels `MEMORY_TOTAL` and `MEMORY_USED`, and shall write neither channel when the memory query fails. | Unit Test, Inspection |
| SVC-SYSTEM-RESOURCES-007 | `Svc::SystemResources` shall report total and free space of the `/` file system in KB on channels `NON_VOLATILE_TOTAL` and `NON_VOLATILE_FREE`, and shall write neither channel when the file system query fails. | Unit Test, Inspection |
| SVC-SYSTEM-RESOURCES-008 | `Svc::SystemResources` shall enable or disable telemetry as selected by the `ENABLE` command, respond `OK` to it, and be enabled at construction. | Unit Test, Inspection |

## Design

### Component Diagram

![Component Svc.SystemResources](img/SystemResources.svg)

Special ports: `Time` (time get), `CmdReg` (command reg), `CmdDisp` (command recv), `CmdStatus` (command resp), `LogText` (text event), `Log` (event), `Tlm` (telemetry).

### Ports

| Name | Kind | Type | Use case |
|---|---|---|---|
| `run` | guarded input, `[1]` | `Svc.Sched` | Rate group tick that triggers telemetry |
| `Time` | time get | `Fw.Time` | Gets the time for telemetry time stamps |
| `CmdReg` | command reg | `Fw.CmdReg` | Registers the `ENABLE` command |
| `CmdDisp` | command recv | `Fw.Cmd` | Receives the `ENABLE` command |
| `CmdStatus` | command resp | `Fw.CmdResponse` | Reports command completion status |
| `LogText` | text event | `Fw.LogText` | Emits events as text (no events defined) |
| `Log` | event | `Fw.Log` | Emits events (no events defined) |
| `Tlm` | telemetry | `Fw.Tlm` | Emits the resource telemetry channels |

## Example Uses

```mermaid
sequenceDiagram
    participant RG as Rate group
    participant SR as SystemResources
    participant Os as Os layer
    participant Tlm as Telemetry (Tlm)
    RG->>SR: run
    opt telemetry enabled
        loop each CPU core, at most 16
            SR->>Os: Os::Cpu::getTicks
            opt query succeeded and tick counters did not decrease
                SR->>Tlm: CPU_00 .. CPU_15 (channel of this core)
            end
        end
        SR->>Tlm: CPU
        SR->>Os: Os::Memory::getUsage
        opt query succeeded
            SR->>Tlm: MEMORY_TOTAL, MEMORY_USED
        end
        SR->>Os: Os::FileSystem::getFreeSpace
        opt query succeeded
            SR->>Tlm: NON_VOLATILE_FREE, NON_VOLATILE_TOTAL
        end
    end
```

Component Development Checklist: [checklist.md](checklist.md)
