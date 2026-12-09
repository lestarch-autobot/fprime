# Svc::Ccsds::ApidSequenceGenerator

## 1. Introduction

`Svc::Ccsds::ApidSequenceGenerator` issues the Packet Sequence Count for CCSDS Space Packets that are about to be
sent, one Application Process Identifier (APID) at a time. For each APID it holds the next count to issue: counts
start at 0, advance by one per request and wrap from 16383 to 0. The component only generates: it validates
nothing, emits no events, and nothing but a request changes the counts it issues.

## 2. Requirements

| ID | Requirement | Verification |
|---|---|---|
| REQ-ApidSequenceGenerator-001 | The component shall return 0 for the first count requested for an APID after startup. | Unit Test |
| REQ-ApidSequenceGenerator-002 | Each later request for an APID shall return its previous count plus one, modulo 16384. | Unit Test |
| REQ-ApidSequenceGenerator-003 | A request for one APID shall not change the count issued for another APID. | Unit Test |
| REQ-ApidSequenceGenerator-004 | The component shall hold a count for every `ComCfg.Apid` member at the same time. | Unit Test |
| REQ-ApidSequenceGenerator-005 | The component shall assert when a requested APID is not a `ComCfg.Apid` member. | Unit Test |
| REQ-ApidSequenceGenerator-006 | Concurrent requests for one APID from different threads shall each receive a distinct, consecutive count. | Unit Test |
| REQ-ApidSequenceGenerator-007 | Packets downlinked on an APID shall carry consecutive counts while that APID is uplinked. | Integration Test |
| REQ-ApidSequenceGenerator-008 | Issued counts shall comply with CCSDS 133.0-B-2 section 4.1.3.4.3. | Unit Test |

### 2.1. External References

| Document | Identifier / Revision | Type | Governs |
|---|---|---|---|
| Space Packet Protocol | CCSDS 133.0-B-2, June 2020 | Standard | Packet Sequence Count width, modulo and per-APID independence |

## 3. Design

### 3.1. Component Diagram

![Component Svc.Ccsds.ApidSequenceGenerator](img/ApidSequenceGenerator.svg)

The component has no special ports.

### 3.2. Ports

| Name | Kind | Type | Purpose |
|---|---|---|---|
| `getApidSeqCountIn` | `guarded input` | `Ccsds.ApidSequenceCount` | Return the next count for one APID |

`getApidSeqCountIn` is guarded so that callers on different threads each receive a distinct count. The handler
runs in the caller's thread (`SpacePacketFramer`), under the port's lock.

### 3.3. State

| Name | Values | Meaning |
|---|---|---|
| `m_nextCounts` | `Fw::ArrayMap` of `ComCfg::Apid::T` to `U16` (0 to 16383), capacity `ComCfg::Apid::NUM_CONSTANTS` | Next count to issue per APID. An APID with no entry is issued 0. |

### 3.4. Configuration and Setup

The component has no configuration constants and no setup call. The next-count calculation (plus one, modulo 2 to
the power `SpacePacketSubfields::SeqCountWidth`) is `Svc::Ccsds::Utils::SequenceCount::next` in
`Svc/Ccsds/Utils/SequenceCount.hpp` (library `Svc_Ccsds_Utils`), shared with `ApidSequenceValidator`; neither component
defines its own. The APID membership check and the table are direct uses of `ComCfg::Apid::isValid` and
`Fw::ArrayMap`. The instance needs only a base identifier:

```fpp
instance apidSequenceGenerator: Svc.Ccsds.ApidSequenceGenerator base id 0x4100
```

### 3.5. Port Handlers

#### 3.5.1. getApidSeqCountIn

Any `ComCfg.Apid` member is admitted, another value asserts, and the `sequenceCount` argument is not read. The
handler returns the APID's entry, or 0 when there is none, and sets the entry to the next count.

## 4. Ground Interface

The component has no commands, parameters, telemetry channels or events.

## 5. Example Uses

```mermaid
sequenceDiagram
    participant F as SpacePacketFramer
    participant G as ApidSequenceGenerator
    F->>G: getApidSeqCountIn(FW_PACKET_FILE, 0)
    G-->>F: 0
    F->>G: getApidSeqCountIn(FW_PACKET_TELEM, 0)
    G-->>F: 0
    F->>G: getApidSeqCountIn(FW_PACKET_FILE, 0)
    G-->>F: 1
    Note over F,G: 16382 further requests for FW_PACKET_FILE
    F->>G: getApidSeqCountIn(FW_PACKET_FILE, 0)
    G-->>F: 0
```

## 6. Idiosyncrasies

| Not handled by this component | Owner |
|---|---|
| Counts restart at 0 after a flight software restart | Ground system: expect a discontinuity |
| A count issued for a packet that is then not sent leaves a gap | Caller: request a count only for a packet it sends |
| A packet descriptor that is not a `ComCfg.Apid` member halts the software by assertion (`ApidManager` tolerated it) | Deployment: add every descriptor it sends to `ComCfg.Apid` |
| Reserved APIDs `SPP_IDLE_PACKET` and `INVALID_UNINITIALIZED` are counted like any other | Caller: do not request counts for them |
