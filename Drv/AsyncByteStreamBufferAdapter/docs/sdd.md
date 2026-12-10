# Drv::AsyncByteStreamBufferAdapter

## 1 Introduction

`AsyncByteStreamBufferAdapter` is a passive F´ component that mediates between the `AsyncByteStreamDriver` interface and the `PassiveBufferDriver` interface. It enables asynchronous byte stream drivers to be used as passive buffer drivers by adapting the interfaces and managing buffer ownership transitions.

The component allows an asynchronous byte stream driver implementation to be transparently used by components that expect a passive buffer driver interface, providing flexibility in topology design.

## 2 Requirements


| Name | Description | Validation |
|------|-------------|------------|
| DRV-ASYNC-BSB-ADAPTER-001 | The component shall adapt the AsyncByteStreamDriver interface to the PassiveBufferDriver interface | Unit Test |
| DRV-ASYNC-BSB-ADAPTER-002 | The component shall handle buffer ownership transfers between the two interfaces | Unit Test |
| DRV-ASYNC-BSB-ADAPTER-003 | The component shall monitor the AsyncByteStreamDriver readiness state | Unit Test |
| DRV-ASYNC-BSB-ADAPTER-004 | The component shall emit events on error conditions | Unit Test |

## 3 Design

### 3.1 Assumptions

The design of `AsyncByteStreamBufferAdapter` assumes the following:

1. The async byte stream driver will properly signal ready status before accepting data.
2. Buffer ownership follows the standard Return-To-Sender pattern: buffers are owned by the receiver until returned.
3. The async byte stream driver operates correctly and returns buffers sent to it when it is done processing.

### 3.2 State

`AsyncByteStreamBufferAdapter` maintains a single state variable:

* **m_driverIsReady**: An atomic boolean flag indicating whether the async byte stream driver is ready to accept data. Initialized to `false` and set to `true` when a ready signal is received from the driver.

### 3.3 Component Diagram

![Component Drv.AsyncByteStreamBufferAdapter](img/AsyncByteStreamBufferAdapter.svg)

### 3.4 Ports

| Name | Kind | Type | Purpose |
|------|------|------|---------|
| `bufferIn` | sync input | `Fw.BufferSend` | Receives buffer to send to driver |
| `bufferInReturn` | output | `Fw.BufferSend` | Returns ownership of `bufferIn` buffer |
| `bufferOut` | output | `Fw.BufferSend` | Forwards buffer received from driver |
| `bufferOutReturn` | sync input | `Fw.BufferSend` | Receives back ownership of `bufferOut` buffer |
| `toByteStreamDriver` | output | `Fw.BufferSend` | Sends buffer to byte stream driver |
| `toByteStreamDriverReturn` | sync input | `Drv.ByteStreamData` | Receives send status and buffer ownership |
| `fromByteStreamDriver` | sync input | `Drv.ByteStreamData` | Receives data and status from driver |
| `fromByteStreamDriverReturn` | output | `Fw.BufferSend` | Returns received buffer to the driver |
| `byteStreamDriverReady` | sync input | `Drv.ByteStreamReady` | Receives driver ready signal |
| `Log` | event | `Fw.Log` | Emits events |
| `LogText` | text event | `Fw.LogText` | Emits text events |
| `Time` | time get | `Fw.Time` | Gets time for event time tags |

## 4 Example Uses

The following sequence diagram shows a buffer sent to the driver and a buffer received from the driver, where the client implements `Drv.PassiveBufferDriverClient` and the driver implements `Drv.AsyncByteStreamDriver`:

```mermaid
sequenceDiagram
    participant C as Drv.PassiveBufferDriverClient
    participant A as Drv.AsyncByteStreamBufferAdapter
    participant D as Drv.AsyncByteStreamDriver
    D->>A: byteStreamDriverReady
    Note over A: m_driverIsReady = true
    C->>A: bufferIn
    A->>D: toByteStreamDriver
    D->>A: toByteStreamDriverReturn (OP_OK)
    A->>C: bufferInReturn
    D->>A: fromByteStreamDriver (OP_OK)
    A->>C: bufferOut
    C->>A: bufferOutReturn
    A->>D: fromByteStreamDriverReturn
```

Component Development Checklist: [checklist.md](checklist.md)
