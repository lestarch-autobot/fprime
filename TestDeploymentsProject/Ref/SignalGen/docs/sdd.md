# Ref::SignalGen Component

## 1. Introduction

The `Ref::SignalGen` is a demonstration component that generates different waveforms. It is a source for testing plots in the ground software. It also provides a demonstration of data products.

## 2. Requirements

The requirements for `Ref::SignalGen` are as follows:

Requirement | Description | Verification Method
----------- | ----------- | -------------------
REF-SGN-001 | The `Ref::SignalGen` component shall generate telemetry with tunable waveforms | Unit Test, System test
REF-SGN-002 | The `Ref::SignalGen` component shall store waveform data using data products | Unit Test, System test

## 3. Design

### 3.1 Context

#### 3.1.1 Component Diagram

The `Ref::SignalGen` component has the following component diagram:

![`Ref::SignalGen` Diagram](img/SignalGenBDD.jpg "Ref::SignalGen")

![Component Ref.SignalGen](img/SignalGen.svg)

#### 3.1.2 Data Products

The `Ref::SignalGen` component will generate data products using the `Dp` command.
It will demonstrate the two different ways to request data product buffers and will generate
a data product based on storing a commanded number of 

#### 3.1.3 Ports

The `Ref::SignalGen` component has the following ports:

Name | Kind | Type | Purpose
---- | ---- | ---- | -------
`schedIn` | sync input | `Svc.Sched` | Generates one sample per call
`cmdIn` | command recv | `Fw.Cmd` | Receives commands
`cmdRegOut` | command reg | `Fw.CmdReg` | Registers commands
`cmdResponseOut` | command resp | `Fw.CmdResponse` | Sends command responses
`logOut` | event | `Fw.Log` | Emits events
`logTextOut` | text event | `Fw.LogText` | Emits text events
`tlmOut` | telemetry | `Fw.Tlm` | Writes telemetry channels
`timeCaller` | time get | `Fw.Time` | Gets time for time tags
`productGetOut` | product get | `Fw.DpGet` | Gets a container buffer synchronously
`productRequestOut` | product request | `Fw.DpRequest` | Requests a container buffer asynchronously
`productRecvIn` | async product recv | `Fw.DpResponse` | Receives the requested container buffer
`productSendOut` | product send | `Fw.DpSend` | Sends the filled container

### 3.2 Scenarios

#### 3.2.1 Generate Waveform and Data Product

The following sequence diagram shows the component, after the `Toggle` command has started it, generating telemetry and storing samples in a data product requested with the `Dp` command and `reqType` `IMMEDIATE`, where the rate group is typically a `Svc.ActiveRateGroup`:

```mermaid
sequenceDiagram
    participant C as Svc.CmdDispatcher
    participant R as Svc.ActiveRateGroup
    participant S as Ref.SignalGen
    participant P as Svc.DpManager
    participant W as Svc.DpWriter
    participant T as Svc.TlmChan
    participant E as Svc.EventManager
    C->>S: cmdIn (Dp)
    loop each schedIn call
        R->>S: schedIn
        opt Dp command is on the queue
            S->>E: logOut (DpMemRequested)
            S->>P: productGetOut
            P-->>S: DataContainer buffer
            S->>E: logOut (DpStarted)
            S->>E: logOut (DpMemReceived)
            S->>C: cmdResponseOut (OK)
        end
        S->>T: tlmOut (Type, Output, PairOutput, History, PairHistory, Info)
        opt data product in progress
            Note over S: Serialize one DataRecord into the container
            opt commanded number of records stored
                S->>E: logOut (DpComplete)
                S->>W: productSendOut
            end
            S->>T: tlmOut (DpBytes, DpRecords)
        end
    end
```

## 4. Dictionaries

## 5. Module Checklists

## 6. Unit Testing

## 7. Change Log

Date | Description
---- | -----------
4/20/2017 | Initial Version
4/26/2024 | Added data product demonstration
12/11/2026 | Documented the 25 Hz sample frequency assumption behind the `Frequency` argument




Component Development Checklist: [checklist.md](checklist.md)
