# Svc::AssertFatalAdapter Component

## 1. Introduction

`Svc::AssertFatalAdapter` is a passive component that intercepts calls to FW_ASSERT and issues FATAL events for each.

## 2. Requirements

The requirements for `Svc::AssertFatalAdapter` are as follows:

Requirement | Description | Verification Method
----------- | ----------- | -------------------
AF-001 | The `Svc::AssertFatalAdapter` component shall convert all calls to FW_ASSERT to FATAL events | Unit test

### 2.1. External References

| Document | Identifier / Revision | Type | Governs |
|---|---|---|---|
| None | - | - | - |

## 3. Design

### 3.1. Component Diagram

The `Svc::AssertFatalAdapter` component has the following component diagram:

![AssertFatalAdapter Diagram](img/AssertFatalAdapterBDD.jpg "AssertFatalAdapter")

![Component Svc.AssertFatalAdapter](img/AssertFatalAdapter.svg)

### 3.2. Ports

The `Svc::AssertFatalAdapter` component uses only the log infrastructure ports.

| Name | Kind | Type | Description | Requirements |
|---|---|---|---|---|
| `Log` | `event` | `Fw.Log` | Port for emitting events | AF-001 |
| `LogText` | `text event` | `Fw.LogText` | Port for emitting text events | - |
| `Time` | `time get` | `Fw.Time` | Port for getting the time | - |

### 3.3. State

`Svc::AssertFatalAdapter` has no state machines.

### 3.4. Configuration and Setup

The length of the file name reported in the events is set by the configuration constant `AssertFatalAdapterEventFileSize` in `default/config/AcConstants.fpp`:

```
constant AssertFatalAdapterEventFileSize = FileNameStringSize
```

### 3.5. Port Handlers

The `Svc::AssertFatalAdapter` component contains a private implementation of the `Fw::AssertHook` base class (`AssertFatalAdapter`). Upon instantiation, the derived class registers itself to receive calls the FW_ASSERT. When it receives any one of them, it issues a FATAL event corresponding to the number of arguments to FW_ASSERT. Whatever mechanism in the system that deals with FATAL events will handle the asserts via that mechanism.    

### 3.6. Algorithms

`Svc::AssertFatalAdapter` has no significant algorithms.

## 4. Ground Interface

### 4.1. Commands

This component has no commands.

### 4.2. Parameters

This component has no parameters.

### 4.3. Telemetry

This component has no telemetry.

### 4.4. Events

| Event | Severity | Description | Requirements |
|---|---|---|---|
| `AF_ASSERT_0` | fatal | An assert happened | AF-001 |
| `AF_ASSERT_1` | fatal | An assert happened | AF-001 |
| `AF_ASSERT_2` | fatal | An assert happened | AF-001 |
| `AF_ASSERT_3` | fatal | An assert happened | AF-001 |
| `AF_ASSERT_4` | fatal | An assert happened | AF-001 |
| `AF_ASSERT_5` | fatal | An assert happened | AF-001 |
| `AF_ASSERT_6` | fatal | An assert happened | AF-001 |
| `AF_UNEXPECTED_ASSERT` | fatal | An unexpected assert happened | AF-001 |

## 5. Example Uses

### FW_ASSERT calls

When FW_ASSERT fires, the registered hook formats the assert text with `Fw::formatAssertMessage` (supplied by
the platform's chosen `Fw_AssertHook` implementation; an empty string under `Fw_AssertHook_Stub`), logs it via
`Fw::Logger`, and then issues the
FATAL event (`AF_ASSERT_0` through `AF_ASSERT_6`) matching the number of assert arguments. If the `Log`
output port is not connected, or more than `FW_ASSERT_COUNT_MAX` asserts are already being processed
(a cascading-assert guard), the component falls back to the C `assert()` instead of issuing an event.

```mermaid
sequenceDiagram
    participant Caller as FW_ASSERT caller
    participant Hook as AssertFatalAdapter (Fw::AssertHook)
    participant Comp as AssertFatalAdapterComponentImpl
    participant Logger as Fw::Logger
    participant Events as Event log (Time, Log, LogText)
    Caller->>Hook: reportAssert(file, lineNo, numArgs, arg1..arg6)
    Hook->>Comp: reportAssert(file, lineNo, numArgs, arg1..arg6)
    Comp->>Logger: log(assert text)
    alt Log connected and assert count within FW_ASSERT_COUNT_MAX
        Comp->>Events: AF_ASSERT_0 .. AF_ASSERT_6 selected by numArgs, else AF_UNEXPECTED_ASSERT
    else Log not connected or too many cascading asserts
        Comp->>Comp: assert(false)
    end
    Caller->>Hook: doAssert()
```

## 6. Tests

Unit tests are in [`test/ut`](../test/ut).

## Change Log

Date | Description
---- | -----------
10/16/2016 | Implementation and unit tests

Component Development Checklist: [checklist.md](checklist.md)
