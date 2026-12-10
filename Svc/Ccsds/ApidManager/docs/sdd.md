# Svc::Ccsds::ApidManager

The `Svc::Ccsds::ApidManager` component manages CCSDS Application Process Identifier (APID) sequence counts for the F Prime communications stack. It provides per-APID sequence count tracking and validation, supporting the construction and checking of CCSDS Space Packet headers by other components (such as `SpacePacketFramer` and `SpacePacketDeframer`).

The `ApidManager` is typically used in conjunction with the [`SpacePacketFramer`](../../SpacePacketFramer/docs/sdd.md) (to provide incrementing sequence counts for each APID) and the [`SpacePacketDeframer`](../../SpacePacketDeframer/docs/sdd.md) (to validate received sequence counts and detect dropped or out-of-order packets).

## Requirements

| Name                              | Description                                                                 | Validation           |
|-----------------------------------|-----------------------------------------------------------------------------|----------------------|
| SVC-Ccsds-APID-MANAGER-001         | The ApidManager shall track a 14-bit sequence count for each APID.          | Unit Test            |
| SVC-Ccsds-APID-MANAGER-002         | The ApidManager shall provide the current sequence count for a given APID.  | Unit Test            |
| SVC-Ccsds-APID-MANAGER-003         | The ApidManager shall increment the sequence count for each APID on request.| Unit Test            |
| SVC-Ccsds-APID-MANAGER-004         | The ApidManager shall provide validation of a received sequence counts for each APID.  | Unit Test |
| SVC-Ccsds-APID-MANAGER-005         | The ApidManager shall emit an event if an unexpected sequence count is received.| Unit Test        |
| SVC-Ccsds-APID-MANAGER-007         | The ApidManager shall synchronize the onboard sequence count if a mismatch is detected.| Unit Test   |
| SVC-Ccsds-APID-MANAGER-008         | The ApidManager shall maintain Packet Sequence Counts per CCSDS 133.0-B-2 (Space Packet Protocol). | Unit Test, Inspection |

## External References

| Document | Identifier / Revision | Type | Governs |
|---|---|---|---|
| [Space Packet Protocol](https://ccsds.org/Pubs/133x0b2e2.pdf) | CCSDS 133.0-B-2 (June 2020) | CCSDS Recommended Standard | Packet Sequence Count (Section 4.1.3.4.3) |

## Component Diagram

![Component Svc.Ccsds.ApidManager](img/ApidManager.svg)

Special ports: `timeCaller` (time get), `logTextOut` (text event), `logOut` (event).

## Port Descriptions

| Kind            | Name                  | Port Type                | Description                                                                 |
|-----------------|-----------------------|--------------------------|-----------------------------------------------------------------------------|
| guarded input   | validateApidSeqCountIn| Ccsds.ApidSequenceCount  | Validates a received sequence count for a given APID.                       |
| guarded input   | getApidSeqCountIn     | Ccsds.ApidSequenceCount  | Returns and increments the sequence count for a given APID.                 |
| time get        | timeCaller            | Fw.Time                  | Gets the time for event time stamps.                                        |
| text event      | logTextOut            | Fw.LogText               | Emits events as text.                                                       |
| event           | logOut                | Fw.Log                   | Emits events.                                                               |

## Functionality

- Maintains a `Fw::ArrayMap` of APIDs and their associated 14-bit sequence counts. The map is sized to the number of APIDs configured in the ComCfg.Apid enum.
- Provides a way to retrieve the current sequence count for a given APID through a port call.
- Provides a way to validate a received sequence count for a given APID through a port call.

## Events

| Name                   | Severity      | Description                                                                 |
|------------------------|---------------|-----------------------------------------------------------------------------|
| UnexpectedSequenceCount| warning low   | Received an unexpected sequence count for an APID.                          |

## Usage

- The `getApidSeqCountIn` port is called by a component (e.g., `SpacePacketFramer`) to obtain and increment the sequence count for a given APID when constructing a new Space Packet.
- The `validateApidSeqCountIn` port is called by a component (e.g., `SpacePacketDeframer`) to check the sequence count of a received Space Packet. If the count does not match the expected value, an event is logged and the onboard count is synchronized.

### Sequence Diagram

```mermaid
sequenceDiagram
    participant Framer as Framing component (e.g. SpacePacketFramer)
    participant Apid as ApidManager
    participant Deframer as Deframing component (e.g. SpacePacketDeframer)
    participant Events as Event log (logOut)
    Framer->>Apid: getApidSeqCountIn(apid)
    Apid->>Apid: store next count for apid (modulo 2^14)
    Apid-->>Framer: current sequence count
    Deframer->>Apid: validateApidSeqCountIn(apid, received count)
    Apid->>Apid: read expected count and store next count for apid
    opt received count differs from expected count
        Apid->>Events: UnexpectedSequenceCount(transmitted, expected)
        Apid->>Apid: store received count + 1 (modulo 2^14) for apid
    end
    Apid-->>Deframer: received count
```

## Idiosyncrasies

The table lists the violations, simplifications and assumptions of this component that may not be fully compliant with CCSDS 133.0-B-2.

| Standard clause | Kind | Description | Code |
|---|---|---|---|
| 4.1.3.4.3.4 | Simplification | Sequence counts are not persisted: every APID restarts at 0 when the component is constructed. | `ApidManager.cpp:46-48` |
| 4.1.3.4.3.3 | Assumption | One count is kept per APID for both ports; an APID that is both generated (`getApidSeqCountIn`) and validated (`validateApidSeqCountIn`) through one instance shares its count. | `ApidManager.cpp:24-39`, `ApidManager.hpp:87` |
| 4.1.3.4.3.3 | Assumption | Counts are keyed by `ComCfg.Apid` values; APIDs that callers map to `INVALID_UNINITIALIZED` share one count. | `ApidManager.cpp:45-55` |
| 4.1.3.4.3.4 | Simplification | A count mismatch is reported and the count resynchronized to the received value; the packet is not rejected. | `ApidManager.cpp:26-34` |
| 4.1.3.4.3.2 | Simplification | The Packet Name option is not supported; the 14-bit field is always a count. | `ApidManager.cpp:58-60` |

## See Also

- [`Svc::Ccsds::SpacePacketFramer`](../../SpacePacketFramer/docs/sdd.md)
- [`Svc::Ccsds::SpacePacketDeframer`](../../SpacePacketDeframer/docs/sdd.md)
- [CCSDS Space Packet Protocol (CCSDS 133.0-B-2)](https://ccsds.org/Pubs/133x0b2e2.pdf)

Component Development Checklist: [checklist.md](checklist.md)
