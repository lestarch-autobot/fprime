# Svc::Ccsds::TcDeframer

The `Svc::Ccsds::TcDeframer` is an implementation of the [DeframerInterface](../../../Interfaces/docs/sdd.md) for the CCSDS [TC Space Data Link Protocol](https://ccsds.org/Pubs/232x0b4e1c1.pdf). 

It receives payload data (such as a Space Packet or a VCA_SDU) on input and produces a TC frame on its output port as a result. Please refer to the CCSDS [TC specification (CCSDS 232.0-B-4)](https://ccsds.org/Pubs/232x0b4e1c1.pdf) for details on the frame format and protocol.

The `Svc::Ccsds::TcDeframer` is designed to work in the common F Prime telemetry stack, receiving data from a [Communications Adapter](../../../Interfaces/docs/sdd.md) or the `Svc::FrameAccumulator`, for deframing and transmission to the rest of the system. It is commonly coupled with the [`Svc::Ccsds::SpacePacketDeframer`](../../SpacePacketFramer/docs/sdd.md) to unwrap CCSDS Space Packets from TC frames.

The TcDeframer currently functions only in the "Expedited Service" mode, for Type-B Frames. This means that should Type-A frames be received, no FARM checks would be performed on board.

## Requirements

| Name | Description | Validation |
|---|---|---|
| SVC-CCSDS-TC-DEFRAMER-001 | The TcDeframer shall deframe Telecommand (TC) Transfer Frames according to the CCSDS Space Data Link Protocol standard for Type-BD frames. | Unit Test, Inspection |
| SVC-CCSDS-TC-DEFRAMER-002 | The TcDeframer shall perform Frame Validation Check Procedures, including Spacecraft ID, Virtual Channel ID, Frame Length, and CRC. | Unit Test |
| SVC-CCSDS-TC-DEFRAMER-003 | The TcDeframer shall be configurable for a specific Spacecraft ID. | Unit Test, Inspection |
| SVC-CCSDS-TC-DEFRAMER-004 | The TcDeframer shall be configurable with a specific Virtual Channel ID (VCID) OR to accept all VCIDs. | Unit Test, Inspection |
| SVC-CCSDS-TC-DEFRAMER-005 | The TcDeframer shall log an `InvalidSpacecraftId` event if a frame with an unexpected Spacecraft ID is received. | Unit Test |
| SVC-CCSDS-TC-DEFRAMER-006 | The TcDeframer shall log an `InvalidFrameLength` event if a frame with an invalid length is received. | Unit Test |
| SVC-CCSDS-TC-DEFRAMER-007 | The TcDeframer shall log an `InvalidVcId` event if a frame with an unexpected VCID is received (when not configured to accept all VCIDs). | Unit Test |
| SVC-CCSDS-TC-DEFRAMER-008 | The TcDeframer shall log an `InvalidCrc` event if a frame fails the CRC check. | Unit Test |
| SVC-CCSDS-TC-DEFRAMER-009 | The TcDeframer shall provide an input port (`dataIn`) to receive framed data, and emit deframed data packets on its `dataOut` output port. | Unit Test |
| SVC-CCSDS-TC-DEFRAMER-010 | The TcDeframer shall emit notifications on its `errorNotify` port when deframing errors occur. | Unit Test |
| SVC-CCSDS-TC-DEFRAMER-011 | The TcDeframer shall record the received frame's Virtual Channel ID in the `vcId` field of the `ComCfg.FrameContext` emitted on `dataOut`. | Unit Test |
| SVC-CCSDS-TC-DEFRAMER-012 | The TcDeframer shall deframe TC Transfer Frames per CCSDS 232.0-B-4 (TC Space Data Link Protocol), subject to the deviations listed under Idiosyncrasies. | Inspection |

## External References

| Document | Identifier / Revision | Type | Governs |
|---|---|---|---|
| [TC Space Data Link Protocol](https://ccsds.org/Pubs/232x0b4e1c1.pdf) | CCSDS 232.0-B-4 (October 2021, with Technical Corrigendum 1) | CCSDS Recommended Standard | TC Transfer Frame format and receiving-end procedures (Section 4) |

## Component Diagram

![Component Svc.Ccsds.TcDeframer](img/TcDeframer.svg)

Special ports: `timeCaller` (time get), `logTextOut` (text event), `logOut` (event), `tlmOut` (telemetry), `prmGetOut` (param get), `prmSetOut` (param set).

## Port Descriptions

| Kind | Name | Port Type | Description |
|---|---|---|---|
| Input (guarded) | dataIn | Svc.ComDataWithContext | Port to receive framed data |
| Output | dataOut | Svc.ComDataWithContext | Port to output deframed data. The emitted `ComCfg.FrameContext` carries the frame's Virtual Channel ID in its `vcId` field. |
| Output | dataReturnOut | Svc.ComDataWithContext | Port for returning ownership of received buffers to deframe |
| Input (sync) | dataReturnIn | Svc.ComDataWithContext | Port receiving back ownership of sent buffers |
| Output | errorNotify | Ccsds.ErrorNotify | Port to send notification of deframing errors |
| Time get | timeCaller | Fw.Time | Port to get time for events |
| Text event | logTextOut | Fw.LogText | Port to emit text events |
| Event | logOut | Fw.Log | Port to emit events |
| Telemetry | tlmOut | Fw.Tlm | Port to emit telemetry |
| Param get | prmGetOut | Fw.PrmGet | Port to get parameter values |
| Param set | prmSetOut | Fw.PrmSet | Port to set parameter values |

## Configuration

The `TcDeframer` component can be configured with a specific Virtual Channel ID (VCID) and Spacecraft ID. By default, it uses the spacecraft ID from `config/ComCfg.fpp` and accepts all VCIDs.

```cpp
void configure(U16 vcId, U16 spacecraftId, bool acceptAllVcid);
```

- `vcId`: The virtual channel ID to accept. This is only used if `acceptAllVcid` is `false`.
- `spacecraftId`: The spacecraft ID to accept.
- `acceptAllVcid`: If `true`, the deframer accepts all VCIDs. If `false`, it only accepts the `vcId` specified.

When the spacecraft ID is set at runtime, the `Svc::FrameDetectors::CcsdsTcFrameDetector` used by the upstream `Svc::FrameAccumulator` must be given the same value with its `configure(U16 spacecraftId)` method. Otherwise, the frame accumulator drops frames that do not carry the `config/ComCfg.fpp` spacecraft ID before they reach the deframer.

## Events

| Name | Severity | Description |
|---|---|---|
| InvalidSpacecraftId | `warning low` | Deframing received an invalid SCID |
| InvalidFrameLength | `warning high` | Deframing received an invalid frame length |
| InvalidVcId | `activity low` | Deframing received an invalid VCID |
| InvalidCrc | `warning high` | Deframing received an invalid checksum |

## Example Uses

The diagram shows a valid frame being deframed and its buffer returned, then a frame that fails the CRC check:

```mermaid
sequenceDiagram
    participant Up as Upstream
    participant Tc as TcDeframer
    participant Down as Downstream
    participant Err as Error listener
    Up ->> Tc: dataIn (frame, context)
    Note over Tc: check spacecraft ID, frame length, VCID, CRC
    Tc ->> Down: dataOut (data field, context with vcId)
    Down ->> Tc: dataReturnIn (buffer, context)
    Tc ->> Up: dataReturnOut (buffer, context)
    Up ->> Tc: dataIn (frame with bad CRC, context)
    Note over Tc: event InvalidCrc
    Tc ->> Err: errorNotify (TC_INVALID_CRC)
    Tc ->> Up: dataReturnOut (frame, context)
```

## Idiosyncrasies

The table lists the violations, simplifications and assumptions of this component that may not be fully compliant with CCSDS 232.0-B-4.

| Standard clause | Kind | Description | Code |
|---|---|---|---|
| 4.4.5, 4.4.6.1 | Violation | The FARM is not performed: Type-AD frames are delivered without Frame Acceptance Checks and no CLCW parameters are generated. | `TcDeframer.cpp:90-91`, `TcDeframer.cpp:113-122` |
| 4.1.2.3, 4.4.5.3 | Violation | The Bypass and Control Command Flags are not read: a Type-BC frame is not executed as a Control Command and its data field is emitted on `dataOut`. | `TcDeframer.cpp:64-66`, `TcDeframer.cpp:113-122` |
| 4.4.9.3.3 a), 4.1.2.2.2 | Violation | The Transfer Frame Version Number is not checked. | `TcDeframer.cpp:64-73` |
| 4.4.9.3.3 c), 4.1.2.4.2 | Violation | The Reserved Spare bits are not checked. | `TcDeframer.cpp:64-73` |
| 4.1.4.1.1 | Assumption | The optional Frame Error Control Field is always expected; frames without it fail the CRC check. | `TcDeframer.cpp:53`, `TcDeframer.cpp:97-111` |
| 4.1.3.2.2, 4.4.1–4.4.3 | Simplification | The Segment Header and MAP functions are not supported; a Segment Header, when present, is emitted as part of the data field. | `TcDeframer.cpp:113-116` |
| 4.4.9.2.4 | Assumption | Each buffer on `dataIn` holds one frame starting at its first byte; bytes after the Frame Length are dropped. | `TcDeframer.cpp:61-64`, `TcDeframer.cpp:113-116` |

Component Development Checklist: [checklist.md](checklist.md)
