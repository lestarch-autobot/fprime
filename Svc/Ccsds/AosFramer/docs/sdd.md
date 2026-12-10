# Svc::Ccsds::AosFramer

The `Svc::Ccsds::AosFramer` is an implementation of the [FramerInterface](../../../Interfaces/docs/sdd.md) for the CCSDS [AOS Space Data Link Protocol](https://ccsds.org/wp-content/uploads/gravity_forms/5-448e85c647331d9cbaf66c096458bdd5/2025/10/732x0b5ec1.pdf).

It receives payload data (such as a Space Packet or Encapsulation Packet) on input and produces a AOS frame on its output port as a result. Please refer to the CCSDS [AOS specification (CCSDS 732.0-B-5)](https://ccsds.org/wp-content/uploads/gravity_forms/5-448e85c647331d9cbaf66c096458bdd5/2025/10/732x0b5ec1.pdf) for details on the frame format and protocol.

The `Svc::Ccsds::AosFramer` is designed to work in the common F Prime telemetry stack, receiving data from an upstream [`Svc::ComQueue`](../../../ComQueue/docs/sdd.md) and passing frames to a [Communications Adapter](../../../Interfaces/docs/sdd.md), such as a Radio manager component or [`Svc::ComStub`](../../../ComStub/docs/sdd.md), for transmission on the wire. It is commonly coupled with the [`Svc::Ccsds::SpacePacketFramer`](../../SpacePacketFramer/docs/sdd.md) to wrap CCSDS Space Packets into AOS frames.

## Requirements

| Name | Description | Validation |
|---|---|---|
| SVC-CCSDS-AOS-FRAMER-001 | The AosFramer shall implement the `Svc.Framer` interface. | Inspection |
| SVC-CCSDS-AOS-FRAMER-002 | The AosFramer shall emit on `dataOut` AOS Transfer Frames of the fixed frame size set by `configure`, which defaults to `ComCfg::AosMaxFrameFixedSize`. | Unit Test |
| SVC-CCSDS-AOS-FRAMER-003 | The AosFramer shall populate the AOS Transfer Frame Primary Header with the AOS Transfer Frame Version Number, the configured Spacecraft Identifier, and the Virtual Channel Identifier passed in the `context` on `dataIn`. | Unit Test |
| SVC-CCSDS-AOS-FRAMER-004 | The AosFramer shall increment the Virtual Channel Frame Count by one for each frame and wrap the 24-bit count extended by the 4-bit Virtual Channel Frame Count Cycle to zero after 2^28 frames. | Unit Test |
| SVC-CCSDS-AOS-FRAMER-005 | The AosFramer shall set the M_PDU First Header Pointer to the offset of the first packet that starts in the frame, or to `0xFFFF` when no packet starts in the frame. | Unit Test |
| SVC-CCSDS-AOS-FRAMER-006 | The AosFramer shall pack successive packets received on `dataIn` into the same frame while space remains in the M_PDU Packet Zone. | Unit Test |
| SVC-CCSDS-AOS-FRAMER-007 | The AosFramer shall split a packet that does not fit in the remaining M_PDU Packet Zone and continue it in the following frames once each emitted frame is returned on `dataReturnIn`. | Unit Test |
| SVC-CCSDS-AOS-FRAMER-008 | When the `sendNow` flag of the `dataIn` context is set and the frame is not full, the AosFramer shall fill the remaining M_PDU Packet Zone with a Space Packet Protocol idle packet. | Unit Test |
| SVC-CCSDS-AOS-FRAMER-009 | When the Frame Error Control Field is enabled by `configure`, the AosFramer shall write a CRC-16 computed over the rest of the frame into the last two bytes of the frame. | Inspection |
| SVC-CCSDS-AOS-FRAMER-010 | The AosFramer shall return ownership of each buffer received on `dataIn` through `dataReturnOut` once all of its bytes have been packed into a frame. | Inspection |
| SVC-CCSDS-AOS-FRAMER-011 | The AosFramer shall assert when data arrives on `dataIn` while its frame buffer is outstanding, and shall assert when a buffer returned on `dataReturnIn` is not its frame buffer. | Unit Test |
| SVC-CCSDS-AOS-FRAMER-012 | The AosFramer shall pass each status received on `comStatusIn` to `comStatusOut` unchanged. | Unit Test |
| SVC-CCSDS-AOS-FRAMER-013 | The AosFramer shall emit `Fw::Success::SUCCESS` on `comStatusOut` after packing a packet that leaves the frame not full. | Inspection |
| SVC-CCSDS-AOS-FRAMER-014 | The AosFramer shall assert in `configure` when the frame size exceeds `ComCfg::AosMaxFrameFixedSize` or cannot hold the headers and trailer, when the Spacecraft Identifier exceeds 10 bits, when the Virtual Channel Identifier exceeds 6 bits, or when Space Packet Protocol idle packets are not selected. | Inspection |
## AOS Framing Support

The AOS Framer and Deframer support the following subset of CCSDS AOS SDL:

* Single, port context driven virtual channel
* Space Data Link Security (SDLS) disabled
* Frame Header Error Control Field is disabled
* Transfer Frame Insert Zone is disabled
* Transfer Frame Data Field is driven by the per-instance frame size passed to `configure` at runtime (bounded by the compile-time `ComCfg::AosMaxFrameFixedSize`)
* This component only supports the Virtual Channel Packet (VCP) service, using Multiplexing Protocol Data Units (M_PDU)
* Operational Control Field is disabled
* Frame Error Control Field is configurable per instance via `configure`
* This component supports packing multiple CCSDS Recognized packets (i.e. Space Packet Protocol or Encapsulation Packet Protocol) into one AOS SDL Frame. It also supports striping a single packet across multiple frames. Extra space is padded with idle packets.

## Internals

The AOS protocol specifies a fixed frame size. The maximum for all AOS framers can be configured in the `config/ComCfg.fpp` file. Individual AOS Framer instances can have their frame size overridden via the `configure` function.

The `Svc::Ccsds::AosFramer` uses an internal (member) buffer to hold the fixed size frame. The buffer **must** be returned to the AosFramer via the `dataReturnIn` port once it has been used or consumed. When the buffer returns to the AosFramer it will reuse the buffer for the next frame. Should a component want to use the frame data past the time it is returned to the AosFramer, data should be copied before the original buffer is returned to the AosFramer via the `dataReturnIn` port. 

## Component Diagram

![Component Svc.Ccsds.AosFramer](img/AosFramer.svg)
## Port Descriptions

| Kind | Name | Port Type | Description |
|---|---|---|---|
| sync input | dataIn | Svc.ComDataWithContext | Receives data to frame, in a Fw::Buffer with optional context |
| output | dataOut | Svc.ComDataWithContext | Outputs framed data with optional context |
| output | dataReturnOut | Svc.ComDataWithContext | Returns ownership of the incoming Fw::Buffer to its sender once framing is handled |
| sync input | dataReturnIn | Svc.ComDataWithContext | Receives buffer from a deallocate call in a ComDriver component |
| sync input | comStatusIn | Fw.SuccessCondition | Receives status from downstream communication adapter per the [Communication Adapter Protocol](../../../../docs/reference/communication-adapter-interface.md#communication-adapter-protocol) |
| output | comStatusOut | Fw.SuccessCondition | Passes status through to upstream `Svc::ComQueue` per the [Framer Status Protocol](../../../../docs/reference/communication-adapter-interface.md#framer-status-protocol) |

## Example Uses

The diagram below shows the main operation: a packet received on `dataIn` is packed into the current frame, and the frame is emitted once it is full.

```mermaid
sequenceDiagram
    participant up as Upstream component
    participant aos as AosFramer
    participant down as Downstream component
    up->>aos: dataIn(data, context)
    aos->>aos: write AOS and M_PDU headers for the first packet of a frame
    aos->>aos: pack packet bytes into the frame
    opt all bytes of the packet packed
        aos->>up: dataReturnOut(data, context)
    end
    opt context sendNow set and frame not full
        aos->>aos: fill remaining space with an idle packet
    end
    alt frame full
        aos->>aos: compute Frame Error Control Field when enabled
        aos->>down: dataOut(frame, context)
        down->>aos: dataReturnIn(frame, context)
        aos->>aos: take frame ownership and pack any outstanding packet bytes
        down->>aos: comStatusIn(condition)
        aos->>up: comStatusOut(condition)
    else frame not full
        aos->>up: comStatusOut(SUCCESS)
    end
```
Component Development Checklist: [checklist.md](checklist.md)
