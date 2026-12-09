# Svc::Ccsds::ApidSequenceValidator

## 1. Introduction

`Svc::Ccsds::ApidSequenceValidator` checks the Packet Sequence Count of received CCSDS Space Packets, one
Application Process Identifier (APID) at a time. For each APID it holds an expected count: the count of the last
packet received for that APID plus one, modulo 16384. A received count that differs from the expected count is a
mismatch, reported as an event that names the APID. The component only validates: it issues no sequence counts,
and nothing but a received count changes what it expects.

## 2. Requirements

| ID | Requirement | Verification |
|---|---|---|
| REQ-ApidSequenceValidator-001 | The component shall simultaneously hold an expected count for every `ComCfg.Apid` member not ignored. | Unit Test |
| REQ-ApidSequenceValidator-002 | The component shall accept an APID's first count received after startup without an event. | Unit Test |
| REQ-ApidSequenceValidator-003 | The component shall accept a received count equal to the expected count without an event. | Unit Test |
| REQ-ApidSequenceValidator-004 | After each received count, the APID's expected count shall be it plus one, modulo 16384. | Unit Test |
| REQ-ApidSequenceValidator-005 | The component shall emit a `WARNING_LO` event with APID, received and expected counts on mismatch. | Unit Test |
| REQ-ApidSequenceValidator-006 | The component shall emit at most five mismatch events per 60-second window, across all APIDs. | Unit Test |
| REQ-ApidSequenceValidator-007 | A count received for one APID shall not change the expected count of another APID. | Unit Test |
| REQ-ApidSequenceValidator-008 | The component shall validate only the low 14 bits of a received count. | Unit Test |
| REQ-ApidSequenceValidator-009 | The component shall ignore counts for APIDs `INVALID_UNINITIALIZED` and `SPP_IDLE_PACKET`, emitting no event. | Unit Test |
| REQ-ApidSequenceValidator-010 | The component shall assert when a received APID is not a `ComCfg.Apid` member. | Unit Test |
| REQ-ApidSequenceValidator-011 | Counts received concurrently for different APIDs shall be validated against their own APID's expected count. | Unit Test |
| REQ-ApidSequenceValidator-012 | In-order uplink on an APID shall cause no mismatch event while that APID is downlinked. | Integration Test |
| REQ-ApidSequenceValidator-013 | Every received count shall be treated as a Packet Sequence Count, never a Packet Name. | Unit Test |

### 2.1. External References

| Document | Identifier / Revision | Type | Governs |
|---|---|---|---|
| Space Packet Protocol | CCSDS 133.0-B-2, June 2020 | Standard | Packet Sequence Count width, modulo and per-APID independence; Packet Name alternative; Idle Packet APID |

## 3. Design

### 3.1. Component Diagram

![Component Svc.Ccsds.ApidSequenceValidator](img/ApidSequenceValidator.svg)

Special ports: `timeCaller` (time get), `logOut` (event), `logTextOut` (text event).

### 3.2. Ports

| Name | Kind | Type | Purpose |
|---|---|---|---|
| `validateApidSeqCountIn` | `guarded input` | `Ccsds.ApidSequenceCount` | Validate one received count for one APID |
| `timeCaller` | `time get` | `Fw.Time` | Time tag for the event and its throttle |
| `logOut` | `event` | `Fw.Log` | Event output |
| `logTextOut` | `text event` | `Fw.LogText` | Text event output |

`validateApidSeqCountIn` is guarded so that callers on different threads cannot interleave within one validation.

### 3.3. State

| Name | Values | Meaning |
|---|---|---|
| `m_expectedCounts` | `Fw::ArrayMap` of `ComCfg::Apid::T` to `U16` (0 to 16383), capacity `ComCfg::Apid::NUM_CONSTANTS` | Expected count per APID. An APID has no entry until its first count is received. |

### 3.4. Configuration and Setup

The component has no configuration constants and no setup call. The 14-bit width comes from
`SpacePacketSubfields::SeqCountWidth`. The instance needs only a base identifier:

```fpp
instance apidSequenceValidator: Svc.Ccsds.ApidSequenceValidator base id 0x4000
```

The throttle window is measured with `timeCaller`, so that port must be connected for mismatch reporting to
resume after five events.

### 3.5. Port Handlers

#### 3.5.1. validateApidSeqCountIn

Any `ComCfg.Apid` member is admitted, another value asserts, and `INVALID_UNINITIALIZED` and `SPP_IDLE_PACKET`
return at once with no effect. Otherwise the low 14 bits of the count are compared with the APID's entry,
`SequenceCountMismatch` is emitted when an entry exists and differs, the entry is set to those bits plus one modulo
16384, and those bits are returned.

## 4. Ground Interface

The component has no commands, parameters or telemetry channels.

### 4.1. Events

| Name | Severity | Arguments | Description |
|---|---|---|---|
| `SequenceCountMismatch` | `warning low` | `apid: ComCfg.Apid`, `received: U16`, `expected: U16` | A received count differed from the expected count. Throttled to five per 60 seconds. |

## 5. Example Uses

```mermaid
sequenceDiagram
    participant D as SpacePacketDeframer
    participant V as ApidSequenceValidator
    participant E as Event log
    D->>V: validateApidSeqCountIn(FW_PACKET_FILE, 7)
    Note over V: first count for the APID, accepted, expects 8
    D->>V: validateApidSeqCountIn(FW_PACKET_FILE, 8)
    Note over V: match, expects 9
    D->>V: validateApidSeqCountIn(FW_PACKET_FILE, 10)
    V->>E: SequenceCountMismatch(FW_PACKET_FILE, 10, 9)
    Note over V: expects 11
    D->>V: validateApidSeqCountIn(FW_PACKET_FILE, 11)
    Note over V: match, expects 12
```

## 6. Idiosyncrasies

| Not handled by this component | Owner |
|---|---|
| Telecommand packets that carry a Packet Name instead of a count | Deployment: do not connect the validator |
| Telling a dropped packet from a repeated or reordered one | Operator, from the event arguments |
| Number of mismatches suppressed by the throttle | Not reported |
| Mismatch on the first packet after a flight software restart | Not detected: the first count is accepted |
| Packets with an APID outside `ComCfg.Apid` | `SpacePacketDeframer` reports them and sends `INVALID_UNINITIALIZED` |
