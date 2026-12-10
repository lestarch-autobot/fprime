# Svc::ActiveRateGroup Component

## 1. Introduction

`Svc::ActiveRateGroup` is an active component that drives a set of components connected to `Svc::Sched` output ports. 
It contains an asynchronous input `Svc::Cycle` port. This port sends a message which wakes the component task. 
The task invokes each output port in order, passing an argument indicating the order. It tracks execution time and detects overruns.

## 2. Requirements

The requirements for `Svc::ActiveRateGroup` are as follows:

Requirement | Description | Verification Method
----------- | ----------- | -------------------
ARG-001 | The `Svc::ActiveRateGroup` component shall be active and will be woken up by an input asynchronous port call | Inspection, Unit test
ARG-002 | The `Svc::ActiveRateGroup` component shall invoke its output ports in order, passing the value contained in a table based on port number | Unit Test
ARG-003 | The `Svc::ActiveRateGroup` component shall track the time required to execute the rate group and report it as telemetry | Unit Test
ARG-004 | The `Svc::ActiveRateGroup` component shall report a warning event when a rate group cycle is started before previous is completed  | Unit Test

### 2.1. External References

| Document | Identifier / Revision | Type | Governs |
|---|---|---|---|
| None | - | - | - |

## 3. Design

### 3.1. Component Diagram

The `Svc::ActiveRateGroup` component has the following component diagram:

![ActiveRateGroup Diagram](img/ActiveRateGroupBDD.jpg "ActiveRateGroup")

![Component Svc.ActiveRateGroup](img/ActiveRateGroup.svg)

### 3.2. Ports

The `Svc::ActiveRateGroup` component uses the following port types:

| Name | Kind | Type | Description | Requirements |
|---|---|---|---|---|
| `CycleIn` | `async input` | [`Svc.Cycle`](../../Sched/docs/sdd.md) | Receive a call to run one cycle of the rate group | ARG-001 |
| `RateGroupMemberOut` | `output [ActiveRateGroupOutputPorts]` | [`Sched`](../../Sched/docs/sdd.md) | Rate group ports | ARG-002 |
| `PingIn` | `async input` | [`Ping`](../../Ping/docs/sdd.md) | Receive health ping | - |
| `PingOut` | `output` | [`Ping`](../../Ping/docs/sdd.md) | Return health ping | - |
| `Log` | `event` | [`Fw.Log`](../../../Fw/Log/docs/sdd.md) | Emit events | ARG-004 |
| `LogText` | `text event` | [`Fw.LogText`](../../../Fw/Log/docs/sdd.md) | Emit text events | - |
| `Time` | `time get` | [`Fw.Time`](../../../Fw/Time/docs/sdd.md) | Get time for event and telemetry timestamps | - |
| `Tlm` | `telemetry` | [`Fw.Tlm`](../../../Fw/Tlm/docs/sdd.md) | Emit telemetry channels | ARG-003 |

### 3.3. State

`Svc::ActiveRateGroup` has no state machines.

### 3.4. Configuration and Setup

A set of context values are passed in as an array to the configure function:

```
void configure(U32 contexts[], FwIndexType numContexts);
```

A context value can be used by a component to discriminate between more than one call in the rate group.

### 3.5. Port Handlers

The `Svc::ActiveRateGroup` component has one input port that is called to wake up the task to execute one cycle.  

The task of the component calls the output ports in order, passing the context from the context list as the port argument. 

The component sets a flag when the cycle port is invoked. The flag is atomic because it is set on the thread of the cycle 
port caller and cleared and checked on the component thread. At the beginning of the rate group execution, the component clears 
the flag. 
If it detects that it has been set again at the end of the rate group cycle, it will declare a cycle slip, send an 
event, and increase the cycle slip counters. 

### 3.6. Algorithms

`Svc::ActiveRateGroup` has no significant algorithms.

## 4. Ground Interface

### 4.1. Commands

This component has no commands.

### 4.2. Parameters

This component has no parameters.

### 4.3. Telemetry

| Channel | Description | Requirements |
|---|---|---|
| `RgMaxTime` | Max execution time rate group | ARG-003 |
| `RgCycleSlips` | Cycle slips for rate group | - |

### 4.4. Events

| Event | Severity | Description | Requirements |
|---|---|---|---|
| `RateGroupStarted` | diagnostic | Informational event that rate group has started | - |
| `RateGroupCycleSlip` | warning high | Warning event that rate group has had a cycle slip | ARG-004 |
| `RateGroupTimeGetError` | warning high | Warning event that reading the cycle end time failed | - |

## 5. Example Uses

### Rate Group Port Call

As described in the Functional Description section, the `Svc::ActiveRateGroup` component accepts calls to the CycleIn and invokes the RateGroupMemberOut ports:

```mermaid
sequenceDiagram
    Caller->>ActiveRateGroup: 1. CycleIn
    activate Caller
    activate ActiveRateGroup
    deactivate  ActiveRateGroup 
    loop for each output port
        ActiveRateGroup->>Callee: 2. RateGroupMemberOut[N]
        activate Callee
        activate  ActiveRateGroup
        deactivate  Callee 
        deactivate  ActiveRateGroup 
    end
    deactivate  Caller 
```

## 6. Tests

To see unit test coverage run fprime-util check --coverage

### Module Checklists

Checklist |
-------- |
[Design](Checklist_Design.xlsx) |
[Code](Checklist_Code.xlsx) |
[Unit Test](Checklist_Unit_Test.xls) |

## Change Log

Date | Description
---- | -----------
6/22/2015 | Design review edits
7/22/2015 | Design review actions
8/10/2015 | Updated to cycle input port 
8/31/2015 | Unit test review updates
10/29/2026 | Cycle-started flag made atomic (nasa/fprime#6040 items 1 and 3)

Component Development Checklist: [checklist.md](checklist.md)
