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
| REQ-ApidSequenceValidator-014 | The component shall telemeter the number of mismatches since startup, including those without an event. | Unit Test |

### 2.1. External References

| Document | Identifier / Revision | Type | Governs |
|---|---|---|---|
| Space Packet Protocol | CCSDS 133.0-B-2, June 2020 | Standard | Packet Sequence Count width, modulo and per-APID independence; Packet Name alternative; Idle Packet APID |

## 3. Design

### 3.1. Component Diagram

![Component Svc.Ccsds.ApidSequenceValidator](img/ApidSequenceValidator.svg)

Special ports: `timeCaller` (time get), `logOut` (event), `logTextOut` (text event), `tlmOut` (telemetry).

### 3.2. Ports

| Name | Kind | Type | Purpose |
|---|---|---|---|
| `validateApidSeqCountIn` | `guarded input` | `Ccsds.ApidSequenceCount` | Validate one received count for one APID |
| `timeCaller` | `time get` | `Fw.Time` | Time tag for event, throttle and telemetry |
| `logOut` | `event` | `Fw.Log` | Event output |
| `logTextOut` | `text event` | `Fw.LogText` | Text event output |
| `tlmOut` | `telemetry` | `Fw.Tlm` | Telemetry output |

`validateApidSeqCountIn` is guarded so that callers on different threads cannot interleave within one validation.
The handler runs in the caller's thread (`SpacePacketDeframer`), under the port's lock, including the event and
telemetry output.

### 3.3. State

| Name | Values | Meaning |
|---|---|---|
| `m_expectedCounts` | `Fw::ArrayMap` of `ComCfg::Apid::T` to `U16` (0 to 16383), capacity `ComCfg::Apid::NUM_CONSTANTS` | Expected count per APID. An APID has no entry until its first count is received. |
| `m_mismatchCount` | `U32`, 0 to 4294967295 | Mismatches since startup; holds at the maximum. |

### 3.4. Configuration and Setup

The component has no configuration constants and no setup call. The next-count calculation (plus one, modulo 2 to
the power `SpacePacketSubfields::SeqCountWidth`) is `Svc::Ccsds::Utils::SequenceCount::next` in
`Svc/Ccsds/Utils/SequenceCount.hpp` (library `Svc_Ccsds_Utils`), shared with `ApidSequenceGenerator`; neither component
defines its own. The APID membership check and the table are direct uses of `ComCfg::Apid::isValid` and
`Fw::ArrayMap`. The instance needs only a base identifier:

```fpp
instance apidSequenceValidator: Svc.Ccsds.ApidSequenceValidator base id 0x4000
```

The throttle window is measured with `timeCaller`, so that port must be connected for mismatch events to resume
after five; `MismatchCount` counts regardless. The window is the absolute difference between the time of its
first event and the current time, so a time step in either direction can shorten or lengthen one window.

### 3.5. Port Handlers

#### 3.5.1. validateApidSeqCountIn

Any `ComCfg.Apid` member is admitted and another value asserts; the handler always returns the low 14 bits of the
count, and for `INVALID_UNINITIALIZED` and `SPP_IDLE_PACKET` does nothing else. Otherwise those bits are compared
with the APID's entry; when an entry exists and differs, `m_mismatchCount` is incremented (unless at its maximum)
and written to `MismatchCount` and `SequenceCountMismatch` is emitted; the entry is then set to the next count.

## 4. Ground Interface

The component has no commands or parameters.

### 4.1. Telemetry

| Name | Type | Description |
|---|---|---|
| `MismatchCount` | `U32` | Mismatches since startup, including those with no event. Updated on change; holds at 4294967295. |

### 4.2. Events

| Name | Severity | Arguments | Description |
|---|---|---|---|
| `SequenceCountMismatch` | `warning low` | `apid: ComCfg.Apid`, `received: U16`, `expected: U16` | The low 14 bits of a received count (`received`, 0 to 16383) differed from the expected count. Throttled to five per 60-second window; a window starts at the first event after the previous window ends. |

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
| Telecommand packets that carry a Packet Name instead of a count | Not handled: the name is validated as a count and reported as mismatches |
| Telling a dropped packet from a repeated or reordered one | Operator, from the event arguments |
| A mismatch on one APID after another APID has used the window's five events | No event; counted in `MismatchCount`, which does not name the APID |
| Mismatch on the first packet after a flight software restart | Not detected: the first count is accepted |
| Packets with an APID outside `ComCfg.Apid` | Not reported: `SpacePacketDeframer` maps them to `INVALID_UNINITIALIZED`, which this component ignores |
