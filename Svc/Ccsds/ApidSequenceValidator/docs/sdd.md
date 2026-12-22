# Svc::Ccsds::ApidSequenceValidator

## 1. Introduction

`Svc::Ccsds::ApidSequenceValidator` is a passive component that checks the Packet Sequence Count of received CCSDS
Space Packets, one Application Process Identifier (APID) at a time. For each APID it holds an expected count: the
count of the last packet received for that APID plus one, modulo 16384. A received count that differs from the
expected count is a mismatch. Every mismatch is counted in telemetry; mismatches are also reported as an event
that names the APID, up to a throttle and unless a command has disabled the event. The component only validates: it issues no sequence counts, and nothing
but a received count changes what it expects.

## 2. Requirements

| ID | Requirement | Verification |
|---|---|---|
| REQ-ApidSequenceValidator-001 | The component shall simultaneously hold an expected count for every `ComCfg.Apid` member not ignored. | Unit Test |
| REQ-ApidSequenceValidator-002 | The component shall accept an APID's first count received after startup without an event. | Unit Test |
| REQ-ApidSequenceValidator-003 | The component shall accept a received count equal to the expected count without an event. | Unit Test |
| REQ-ApidSequenceValidator-004 | After each received count, the APID's expected count shall be it plus one, modulo 16384. | Unit Test |
| REQ-ApidSequenceValidator-005 | The component shall emit a `WARNING_LO` event with APID, received and expected counts on mismatch. | Unit Test |
| REQ-ApidSequenceValidator-006 | At most five mismatch events in total shall follow startup or the latest matching count. | Unit Test |
| REQ-ApidSequenceValidator-007 | A count received for one APID shall not change the expected count of another APID. | Unit Test |
| REQ-ApidSequenceValidator-008 | The component shall validate only the low 14 bits of a received count. | Unit Test |
| REQ-ApidSequenceValidator-009 | The component shall ignore counts for APIDs `INVALID_UNINITIALIZED` and `SPP_IDLE_PACKET`, emitting no event. | Unit Test |
| REQ-ApidSequenceValidator-010 | The component shall discard a count whose APID is not a `ComCfg.Apid` member, emitting no event. | Unit Test |
| REQ-ApidSequenceValidator-011 | Counts received concurrently for different APIDs shall be validated against their own APID's expected count. | Unit Test |
| REQ-ApidSequenceValidator-012 | In-order uplink on an APID shall cause no mismatch event while that APID is downlinked. | Integration Test |
| REQ-ApidSequenceValidator-013 | Every received count shall be treated as a Packet Sequence Count, never a Packet Name. | Unit Test |
| REQ-ApidSequenceValidator-014 | The component shall telemeter the number of mismatches since startup, including those without an event. | Unit Test |
| REQ-ApidSequenceValidator-015 | The component shall provide a command that enables or disables mismatch events. | Unit Test |
| REQ-ApidSequenceValidator-016 | While mismatch events are disabled, the component shall still count mismatches and update expected counts. | Unit Test |
| REQ-ApidSequenceValidator-017 | Mismatch events shall be enabled at startup. | Unit Test |
| REQ-ApidSequenceValidator-018 | The component shall telemeter whether mismatch events are enabled. | Unit Test |
| REQ-ApidSequenceValidator-019 | Each enable or disable command shall emit an event carrying the resulting state. | Unit Test |

### 2.1. External References

| Document | Identifier / Revision | Type | Governs |
|---|---|---|---|
| Space Packet Protocol | CCSDS 133.0-B-2, June 2020 | Standard | Packet Sequence Count width, modulo and per-APID independence; Packet Name alternative; Idle Packet APID |

## 3. Design

### 3.1. Component Diagram

![Component Svc.Ccsds.ApidSequenceValidator](img/ApidSequenceValidator.svg)

Special ports: `timeCaller` (time get), `logOut` (event), `logTextOut` (text event), `tlmOut` (telemetry),
`cmdIn` (command recv), `cmdRegOut` (command reg), `cmdResponseOut` (command resp).

### 3.2. Ports

| Name | Kind | Type | Purpose |
|---|---|---|---|
| `validateApidSeqCountIn` | `guarded input` | `Ccsds.ApidSequenceCount` | Validate one received count for one APID |
| `timeCaller` | `time get` | `Fw.Time` | Time tag for event and telemetry |
| `logOut` | `event` | `Fw.Log` | Event output |
| `logTextOut` | `text event` | `Fw.LogText` | Text event output |
| `tlmOut` | `telemetry` | `Fw.Tlm` | Telemetry output |
| `cmdIn` | `command recv` | `Fw.Cmd` | Command input |
| `cmdRegOut` | `command reg` | `Fw.CmdReg` | Command registration |
| `cmdResponseOut` | `command resp` | `Fw.CmdResponse` | Command response |

`validateApidSeqCountIn` is guarded so that callers on different threads cannot interleave within one validation.
The handler runs in the caller's thread (`SpacePacketDeframer`), under the port's lock, including the event and
telemetry output. `SET_REPORTING` is a guarded command: it runs in the command dispatcher's thread under the same
lock, so the reporting state never changes inside a validation.

### 3.3. State

| Name | Values | Meaning |
|---|---|---|
| `m_expectedCounts` | `Fw::ArrayMap` of `ComCfg::Apid::T` to `U16` (0 to 16383), capacity `ComCfg::Apid::NUM_CONSTANTS` | Expected count per APID. An APID has no entry until its first count is received. |
| `m_mismatchCount` | `FwSizeType`, 0 to its maximum | Mismatches since startup; holds at the maximum. |
| `m_reporting` | `Fw::Enabled`, initially `ENABLED` | Whether a mismatch emits `SequenceCountMismatch`. |

The event throttle count (0 to 5) is held by the generated component base, not by a member of this component.

The state is fixed in size: one table entry per `ComCfg.Apid` member, with no memory allocated after
construction. The component performs no hardware I/O. Each call is one bounded table lookup and update in the
caller's thread; no runtime performance constraint applies.

### 3.4. Configuration and Setup

The component has no configuration constants and no setup call. The next-count calculation (plus one, modulo 2 to
the power `SpacePacketSubfields::SeqCountWidth`) is `Svc::Ccsds::Utils::SequenceCount::next` in
`Svc/Ccsds/Utils/SequenceCount.hpp` (library `Svc_Ccsds_Utils`), shared with `ApidSequenceGenerator`; neither component
defines its own. The APID membership check and the table are direct uses of `ComCfg::Apid::isValid` and
`Fw::ArrayMap`. Compile-time checks that a project's `ComCfg.Apid` keeps the reserved APIDs this component ignores
and the framework APIDs are in `Svc/Ccsds/Utils/ApidChecks.hpp`, included by the component header and shared with
`ApidSequenceGenerator`. The instance needs only a base identifier:

```fpp
instance apidSequenceValidator: Svc.Ccsds.ApidSequenceValidator base id 0x4000
```

The component registers its command with `regCommands()`, as any commanded component does.

### 3.5. Port Handlers

#### 3.5.1. validateApidSeqCountIn

The handler always returns the low 14 bits of the count. For `INVALID_UNINITIALIZED`, `SPP_IDLE_PACKET` and any
value that is not a `ComCfg.Apid` member it does nothing else: the APID is ground input and is never asserted on.
Otherwise those bits are compared with the APID's entry:

| Entry for the APID | Effect |
|---|---|
| None (first count) | No event; the throttle is left as it is. |
| Equal to the count (match) | The event throttle is cleared. |
| Different (mismatch) | `m_mismatchCount` is incremented unless at its maximum; when `m_reporting` is `ENABLED`, `SequenceCountMismatch` is emitted, subject to the throttle. |

The entry is then set to the next count, and `m_mismatchCount` and `m_reporting` are written to `MismatchCount`
and `ReportingEnabled`, so both channels have a value once one count has been validated.

The throttle is one count for all APIDs: after five emitted events no further event is emitted until a match on
any non-ignored APID clears it. A mismatch while reporting is disabled emits nothing and does not use the throttle.

### 3.6. Command Handlers

#### 3.6.1. SET_REPORTING

Sets `m_reporting` to the argument, writes `ReportingEnabled`, emits `ReportingSet` with the new state, and responds
`OK`. The event is emitted on every command, also when the state does not change. The command changes neither the
expected counts, nor `m_mismatchCount`, nor the throttle. An argument that is not an `Fw.Enabled` member is rejected
by the generated base with a format error before the handler runs.

## 4. Ground Interface

The component has no parameters.

### 4.1. Commands

| Command | Arguments | Description |
|---|---|---|
| `SET_REPORTING` | `enabled: Fw.Enabled` | `DISABLED` stops `SequenceCountMismatch` events; `ENABLED` restores them. Mismatches are counted and expected counts tracked in both states. Reporting is `ENABLED` at startup. Emits `ReportingSet` with the resulting state on every command. |

### 4.2. Telemetry

| Channel | Type | Description |
|---|---|---|
| `MismatchCount` | `FwSizeType` | Mismatches since startup, including those with no event. Written on every validated count, sent on change; holds at the `FwSizeType` maximum. |
| `ReportingEnabled` | `Fw.Enabled` | Whether mismatches emit `SequenceCountMismatch`. Written on every validated count and on `SET_REPORTING`, sent on change. |

### 4.3. Events

| Event | Severity | Arguments | Description |
|---|---|---|---|
| `SequenceCountMismatch` | `warning low` | `apid: ComCfg.Apid`, `received: U16`, `expected: U16` | The low 14 bits of a received count (`received`, 0 to 16383) differed from the expected count. Throttled to five, across all APIDs; a matching count on any non-ignored APID clears the throttle. Not emitted while reporting is disabled. |
| `ReportingSet` | `activity high` | `enabled: Fw.Enabled` | A `SET_REPORTING` command was carried out; `enabled` is the state after it. Not throttled, and it neither uses nor clears the throttle of `SequenceCountMismatch`. |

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
| A mismatch on one APID after five events on any APIDs and no match since | No event; counted in `MismatchCount`, which does not name the APID |
| Mismatches that alternate with matches, on the same or another APID | Never throttled: every match clears the throttle, so an event is emitted for each; Operator: `SET_REPORTING(DISABLED)` |
| A link on which no count matches any more | Five events, then none until a match; Operator, from `MismatchCount` |
| Reporting state after a flight software restart | Not kept: reporting is `ENABLED` at startup |
| Mismatch on the first packet after a flight software restart | Not detected: the first count is accepted |
| Packets with an APID outside `ComCfg.Apid` | Not reported: `SpacePacketDeframer` maps them to `INVALID_UNINITIALIZED`, which this component ignores |

## Tests

The system tests run on the `ApidSequenceTest` deployment of the test repository
[`lestarch-autobot/fprime-apid-sequence-test`](https://github.com/lestarch-autobot/fprime-apid-sequence-test), which holds F Prime as a
submodule and is not part of F Prime. Their plan is `ApidSequenceTest/test/int/apid_sequence_validator/plan.md` there.

<!-- fth:tests:begin -->
_Generated by `fth render-sdd-tests` from the plan — do not edit by hand; the package renderer fails when this table and the plan disagree._

| Test | Purpose | Requirements |
|---|---|---|
| L0-1 | Confirms the running ApidSequenceTest image is the manifest's build, from its Svc.Version payloads. | — |
| L0-2 | Proves the marker round-trips and a fresh validator counts from zero with reporting enabled. | REQ-ApidSequenceValidator-003, REQ-ApidSequenceValidator-014, REQ-ApidSequenceValidator-017 |
| L2-1 | Proves ten in-order commands through the real uplink path produce no mismatch. | REQ-ApidSequenceValidator-003, REQ-ApidSequenceValidator-004 |
| L2-2 | Proves a skipped count raises one mismatch event; validation continues from the received count. | REQ-ApidSequenceValidator-002, REQ-ApidSequenceValidator-004, REQ-ApidSequenceValidator-005, REQ-ApidSequenceValidator-014, REQ-ApidSequenceValidator-017 |
| L2-3 | Proves an out-of-order count is reported for commands arriving through SpacePacketDeframer. | REQ-ApidSequenceValidator-004, REQ-ApidSequenceValidator-005, REQ-ApidSequenceValidator-014 |
| L2-4 | Proves a gap on one APID is reported for it alone, leaving another APID undisturbed. | REQ-ApidSequenceValidator-001, REQ-ApidSequenceValidator-002, REQ-ApidSequenceValidator-007 |
| L2-5 | Proves only the low 14 bits are compared and the expected count wraps to 0. | REQ-ApidSequenceValidator-004, REQ-ApidSequenceValidator-005, REQ-ApidSequenceValidator-008 |
| L3-1 | Proves a restart accepts the first count, zeroes the mismatch count and re-enables reporting that was disabled before it. | REQ-ApidSequenceValidator-002, REQ-ApidSequenceValidator-003, REQ-ApidSequenceValidator-014, REQ-ApidSequenceValidator-017, REQ-ApidSequenceValidator-018, REQ-ApidSequenceValidator-019 |
| L4-1 | Proves seven mismatches with no match between give five events; a match clears the throttle. | REQ-ApidSequenceValidator-006, REQ-ApidSequenceValidator-014 |
| L4-2 | Proves a disabled validator emits no mismatch event, yet still counts mismatches and tracks expected counts. | REQ-ApidSequenceValidator-014, REQ-ApidSequenceValidator-015, REQ-ApidSequenceValidator-016, REQ-ApidSequenceValidator-018, REQ-ApidSequenceValidator-019 |
| L5-1 | Proves in-order counts on the file APID raise no mismatch during a file downlink. | REQ-ApidSequenceValidator-012 |
| L5-2 | Proves a real gap on the file APID is still reported during a file downlink. | REQ-ApidSequenceValidator-005, REQ-ApidSequenceValidator-007, REQ-ApidSequenceValidator-012 |
| L6-1 | Proves counts for SPP_IDLE_PACKET and INVALID_UNINITIALIZED are ignored: no event and no counted mismatch. | REQ-ApidSequenceValidator-009 |
| L7-1 | Leaves a mismatch count and per-APID expected counts the auditor recomputes independently. | REQ-ApidSequenceValidator-001, REQ-ApidSequenceValidator-004, REQ-ApidSequenceValidator-008, REQ-ApidSequenceValidator-014, REQ-ApidSequenceValidator-017 |
<!-- fth:tests:end -->

## Unit-test list

| Test | Description | Requirements |
|---|---|---|
| `FirstCountAccepted` | The first count of each APID after startup raises no event. | REQ-ApidSequenceValidator-002 |
| `InOrderCounts` | Consecutive counts raise no event and advance the expected count by one. | REQ-ApidSequenceValidator-003, -004 |
| `WrapAt16384` | The expected count after 16383 is 0. | REQ-ApidSequenceValidator-004 |
| `MismatchEvent` | A mismatch emits one `WARNING_LO` event with APID, received and expected counts, then resynchronises. | REQ-ApidSequenceValidator-004, -005 |
| `EventThrottle` | Five mismatches over two APIDs emit five events; a sixth on a third APID emits none; a first count does not clear the throttle. | REQ-ApidSequenceValidator-006 |
| `ThrottleClearedByMatch` | After five events, a match on another APID is followed by five more events; mismatches alternating with matches each emit an event. | REQ-ApidSequenceValidator-006 |
| `ReportingCommand` | Reporting is enabled at startup; `SET_REPORTING` responds `OK`, sets `ReportingEnabled` and emits `ReportingSet` with the new state for each argument value, also when the state does not change. | REQ-ApidSequenceValidator-015, -017, -018, -019 |
| `ReportingDisabled` | While disabled, mismatches emit no event, are counted, and update the expected count; they do not use the throttle; re-enabling restores the event. | REQ-ApidSequenceValidator-015, -016 |
| `ApidIndependence` | Every non-ignored member holds its own expected count; a count changes only its APID's. | REQ-ApidSequenceValidator-001, -007 |
| `LowFourteenBits` | Counts differing only above bit 13 validate alike; the port returns the low 14 bits. | REQ-ApidSequenceValidator-008 |
| `IgnoredApids` | Counts for `INVALID_UNINITIALIZED` and `SPP_IDLE_PACKET` raise no event and no counted mismatch. | REQ-ApidSequenceValidator-009 |
| `InvalidApidDiscarded` | An APID value outside `ComCfg.Apid` is discarded: no event, no telemetry, no state change, and later counts are validated as before. | REQ-ApidSequenceValidator-010 |
| `ConcurrentApids` | Two threads validating different APIDs see only their own APID's expected counts. | REQ-ApidSequenceValidator-011 |
| `PacketNameAsCount` | Arbitrary 14-bit patterns are compared as counts: each non-consecutive one is a mismatch. | REQ-ApidSequenceValidator-013 |
| `MismatchCountTelemetry` | `MismatchCount` reads 0 before any mismatch and counts every mismatch, throttled ones included. | REQ-ApidSequenceValidator-014 |
| `MismatchCountSaturates` | `MismatchCount` holds at the `FwSizeType` maximum. | REQ-ApidSequenceValidator-014 |
| `ThrottleWhileDisabled` | A match while disabled clears the throttle; `SET_REPORTING` itself leaves the throttle as it is. | REQ-ApidSequenceValidator-006, -016 |
| `RandomSequences` | Random counts over random APIDs and random `SET_REPORTING` commands match a reference model of events and count; the model uses the literal 16384, not the shared helper. | REQ-ApidSequenceValidator-001, -002, -003, -004, -005, -006, -007, -014, -016 |
| `SequenceCountNext` | `Utils::SequenceCount::next` returns the count plus one, and 0 after 16383; the one test of the shared helper. | REQ-ApidSequenceValidator-004 |
| `UplinkDuringDownlink` | Integration test (L5-1, L5-2); no unit test. | REQ-ApidSequenceValidator-012 |

Component Development Checklist: [checklist.md](checklist.md)
