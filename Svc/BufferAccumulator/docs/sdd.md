# BufferAccumulator Component Dictionary


## Requirements

| Name | Description | Validation |
|---|---|---|
| SVC-BUFFERACCUMULATOR-001 | The BufferAccumulator component shall enqueue each buffer received on `bufferSendInFill` in a first-in first-out queue whose capacity is set by `allocateQueue` | Unit Test |
| SVC-BUFFERACCUMULATOR-002 | The BufferAccumulator component shall return a buffer received on `bufferSendInFill` while the queue is full on `bufferSendOutReturn`, and shall emit `BA_QueueFull` only for the first of consecutive rejections | Unit Test |
| SVC-BUFFERACCUMULATOR-003 | The BufferAccumulator component shall emit `BA_BufferAccepted` when it enqueues a buffer after one or more rejections | Unit Test |
| SVC-BUFFERACCUMULATOR-004 | The BufferAccumulator component shall start in the mode passed to `allocateQueue` and shall set the mode to `ACCUMULATE` or `DRAIN` on the `BA_SetMode` command | Unit Test |
| SVC-BUFFERACCUMULATOR-005 | The BufferAccumulator component shall, in `DRAIN` mode, send queued buffers in order on `bufferSendOutDrain`, sending the next buffer only after the previous one is received on `bufferSendInReturn` | Unit Test |
| SVC-BUFFERACCUMULATOR-006 | The BufferAccumulator component shall forward each buffer received on `bufferSendInReturn` to `bufferSendOutReturn` | Unit Test |
| SVC-BUFFERACCUMULATOR-007 | The BufferAccumulator component shall, on the `BA_DrainBuffers` command in `ACCUMULATE` mode, send the commanded number of buffers on `bufferSendOutDrain`, then emit `BA_PartialDrainDone` and complete the command with `OK` once the last buffer is sent | Unit Test |
| SVC-BUFFERACCUMULATOR-008 | The BufferAccumulator component shall, on `BA_DrainBuffers` with `NOBLOCK` and fewer buffers queued than commanded, emit `BA_NonBlockDrain` and drain only the queued buffers | Unit Test |
| SVC-BUFFERACCUMULATOR-009 | The BufferAccumulator component shall, when the queue is empty before a `BA_DrainBuffers` count is reached, emit `BA_DrainStalled` and leave the command pending | Unit Test |
| SVC-BUFFERACCUMULATOR-010 | The BufferAccumulator component shall reject `BA_DrainBuffers` with `BA_StillDraining` and response `BUSY` while a commanded drain is pending, and with `BA_AlreadyDraining` and response `VALIDATION_ERROR` in `DRAIN` mode | Unit Test (events), Inspection (responses) |
| SVC-BUFFERACCUMULATOR-011 | The BufferAccumulator component shall, on `BA_SetMode` while a commanded drain is pending, cancel the drain and complete the pending `BA_DrainBuffers` command with `OK` | Inspection |
| SVC-BUFFERACCUMULATOR-012 | The BufferAccumulator component shall report the number of queued buffers in `BA_NumQueuedBuffers` after each buffer received on `bufferSendInFill` and after each drain attempt | Unit Test |
| SVC-BUFFERACCUMULATOR-013 | The BufferAccumulator component shall return the key received on `pingIn` on `pingOut` | Unit Test |
| SVC-BUFFERACCUMULATOR-014 | The BufferAccumulator component shall, on `BA_DrainBuffers` in `ACCUMULATE` mode with no commanded drain pending and either a count of 0 or `NOBLOCK` with an empty queue, send no buffer, emit `BA_PartialDrainDone` with a count of 0 and complete the command with `OK` | Inspection (count of 0), Unit Test (`NOBLOCK` with an empty queue) |

## Design

`BufferAccumulator` is an active component.

### Component Diagram

![Component Svc.BufferAccumulator](img/BufferAccumulator.svg)

### Ports

| Name | Kind | Type | Use case |
|---|---|---|---|
| `bufferSendInFill` | `async input` `[1]` | `Fw.BufferSend` | Receive a buffer to enqueue |
| `bufferSendInReturn` | `async input` `[1]` | `Fw.BufferSend` | Receive back a drained buffer |
| `bufferSendOutDrain` | `output` `[1]` | `Fw.BufferSend` | Send a queued buffer downstream |
| `bufferSendOutReturn` | `output` `[1]` | `Fw.BufferSend` | Return a buffer to its sender |
| `pingIn` | `async input` `[1]` (`drop`) | `Svc.Ping` | Receive a health ping |
| `pingOut` | `output` `[1]` | `Svc.Ping` | Return the health ping key |
| `cmdIn` | `command recv` | `Fw.Cmd` | Receive commands |
| `cmdRegOut` | `command reg` | `Fw.CmdReg` | Register commands |
| `cmdResponseOut` | `command resp` | `Fw.CmdResponse` | Send command responses |
| `eventOut` | `event` | `Fw.Log` | Send events |
| `eventOutText` | `text event` | `Fw.LogText` | Send text events |
| `timeCaller` | `time get` | `Fw.Time` | Get time for events and telemetry |
| `tlmOut` | `telemetry` | `Fw.Tlm` | Send telemetry |

A ping received while the component queue is full is dropped.

## Command List

|Mnemonic|ID|Description|Arg Name|Arg Type|Comment
|---|---|---|---|---|---|
|BA_SetMode|0 (0x0)|Set the mode| | |   
| | | |mode|OpState||                    
|BA_DrainBuffers|1 (0x1)|Drain the commanded number of buffers| | |   
| | | |numToDrain|U32||                    
| | | |blockMode|BlockMode||                    

## Telemetry Channel List

|Channel Name|ID|Type|Description|
|---|---|---|---|
|BA_NumQueuedBuffers|0 (0x0)|U32|The number of buffers queued|

## Event List

|Event Name|ID|Description|Arg Name|Arg Type|Arg Size|Description
|---|---|---|---|---|---|---|
|BA_BufferAccepted|0 (0x0)|The Buffer Accumulator instance accepted and enqueued a buffer. To avoid uncontrolled sending of events, this event occurs only when the previous buffer received caused a QueueFull error.| | | | |
|BA_QueueFull|1 (0x1)|The Buffer Accumulator instance received a buffer when its queue was full. To avoid uncontrolled sending of events, this event occurs only when the previous buffer received did not cause a QueueFull error.| | | | |
|BA_StillDraining|2 (0x2)|Got DrainBuffers command while executing DrainBuffers command| | | | |
| | | |numDrained|U32|||    
| | | |numToDrain|U32|||    
|BA_AlreadyDraining|3 (0x3)|Got DrainBuffers command while in DRAIN mode| | | | |
|BA_DrainStalled|4 (0x4)|Ran out of buffers while executing DrainBuffers command| | | | |
| | | |numDrained|U32|||    
| | | |numToDrain|U32|||    
|BA_PartialDrainDone|5 (0x5)|Finished DrainBuffers command| | | | |
| | | |numDrained|U32|||    
|BA_NonBlockDrain|6 (0x6)|Not enough buffers to complete requested drain, and NOBLOCK was set; will only drain what we have| | | | |
| | | |numWillDrain|U32|||    
| | | |numReqDrain|U32|||    

## Example Uses

The following diagram shows a buffer accumulated in `ACCUMULATE` mode and then drained after a `BA_SetMode` command to `DRAIN`. The participants other than `bufferAccumulator` stand for whatever a deployment connects to the named ports.

```mermaid
sequenceDiagram
    participant producer as Buffer producer
    participant ground as Command dispatcher
    participant ba as bufferAccumulator
    participant consumer as Buffer consumer
    producer-)ba: Send buffer B [bufferSendInFill]
    ba->>ba: Enqueue B
    ba->>ba: telemetry BA_NumQueuedBuffers [tlmOut]
    ground-)ba: BA_SetMode(DRAIN) [cmdIn]
    ba->>ba: Dequeue B
    ba->>consumer: Send B [bufferSendOutDrain]
    ba->>ba: telemetry BA_NumQueuedBuffers [tlmOut]
    ba->>ground: OK [cmdResponseOut]
    consumer-)ba: Return B [bufferSendInReturn]
    ba->>producer: Return B [bufferSendOutReturn]
    opt another buffer is queued
        ba->>consumer: Send next buffer [bufferSendOutDrain]
    end
    ba->>ba: telemetry BA_NumQueuedBuffers [tlmOut]
```

Component Development Checklist: [checklist.md](checklist.md)
