# Svc::ActivePhaser

`Svc::ActivePhaser` is an active component that drives a set of components connected to `Svc::Sched` output ports.
It periodically schedules port calls by dividing each periodic cycle into ticks and mapping each port call to a window of ticks.
Port calls are invoked in the order of their registrations during phaser configuration.

In the example below, a phaser cycle consists of 10 ticks.
Port call A (with a length of 2) is set to start at tick 0,
port call B (with a length of 3) to start at tick 2,
and port call C (with a length of 1) to start at tick 6 & 8.
The schedule repeats every 10 ticks.

![Phaser Cycle](./img/phaser_cycle.svg)

If a port call is specified a length, this component checks
if the call overruns its specified length at runtime.

## Requirements

The requirements for `Svc::ActivePhaser` are as follows:

Requirement | Description | Verification Method
----------- | ----------- | -------------------
AP-001 | The `Svc::ActivePhaser` component shall be active and will be woken up by an input asynchronous port call | Inspection, Unit test
AP-002 | The `Svc::ActivePhaser` component shall invoke its output ports in the order of port call registrations | Unit Test
AP-003 | The `Svc::ActivePhaser` component shall report a `MissedDeadline` warning event when a port call overruns its specified length  | Unit Test

## Design

### Component Diagram

The `Svc::ActivePhaser` component has the following component diagram:

![ActivePhaser Diagram](img/phaser.svg "ActivePhaser")

![Component Svc.ActivePhaser](img/ActivePhaser.svg)

### Ports

The `Svc::ActivePhaser` component uses the following port types:

Port Data Type | Name | Direction | Kind | Usage
-------------- | ---- | --------- | ---- | -----
[`Svc::Cycle`](../../Sched/docs/sdd.md) | CycleIn | Input | Asynchronous | Receive a call to run one cycle of the phaser
[`Svc::Sched`](../../Sched/docs/sdd.md) | PhaserMemberOut | Output | n/a | Phaser ports
n/a | Tick | Internal | Asynchronous (`drop` on overflow) | Run the phaser on the component thread
`Fw::Time` | timeCaller | Output | time get | Get time for event time tags
`Fw::LogText` | logTextOut | Output | text event | Emit text events
`Fw::Log` | logOut | Output | event | Emit events
`Fw::Tlm` | tlmOut | Output | telemetry | Write telemetry channels (none defined)

`PhaserMemberOut` is an array of `ActiveRateGroupOutputPorts` ports.

### Port Descriptions

| Name | Description |
|---|---|
| CycleIn | Scheduling input port for executing a phaser cycle |
| PhaserMemberOut | Output ports for invoking downstream components |
| timeCaller | Port for requesting current time for telemetry timestamps |
| logTextOut | Text event port for logging messages |
| logOut | Event port for binary logs |
| tlmOut | Port for sending telemetry channels to downlink |

### Events

| Name | Description |
|---|---|
| MissedDeadline | Emitted when a port call overruns its specified length |

### Dropped Cycles

`CycleIn` and the internal `Tick` port are declared `drop`, so a cycle arriving while the queue is
full is discarded. This is intended behavior and is reported by no event or telemetry channel:
unlike [`Svc::ActiveRateGroup`](../../ActiveRateGroup/docs/sdd.md), which emits
`RateGroupCycleSlip` and counts slips in `RgCycleSlips`, `ActivePhaser` is silent. A dropped cycle
leaves the phase base permanently lagged by that cycle, and `MissedDeadline` does not observe it,
since it measures overrun within a cycle that did execute. Operators should not read the absence of
events from this component as evidence that no cycle was dropped.

## Example Uses

The following sequence diagram shows one tick of the phaser, where the tick source is any component with a `Svc.Cycle` output port and each member is a component with a `Svc.Sched` input port:

```mermaid
sequenceDiagram
    participant T as Tick source
    participant P as Svc.ActivePhaser
    participant M as PhaserMemberOut member
    participant E as Svc.EventManager
    T->>P: CycleIn
    Note over P: m_ticks += 1
    P->>P: Tick (internal port, queued)
    Note over P: Tick handler runs on the component thread
    Note over P: finishChild closes the started port call, if any
    opt port call overran its registered length
        P->>E: logOut (MissedDeadline)
    end
    opt no overrun and next port call start tick reached
        Note over P: startChild marks the port call started
        P->>M: PhaserMemberOut[port]
    end
```

## Unit Tests

To see unit test coverage run fprime-util check --coverage

Component Development Checklist: [checklist.md](checklist.md)
