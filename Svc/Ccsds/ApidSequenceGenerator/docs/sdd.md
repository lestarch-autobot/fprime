# Svc::Ccsds::ApidSequenceGenerator

## 1. Introduction

`Svc::Ccsds::ApidSequenceGenerator` is a passive component that issues the Packet Sequence Count for CCSDS Space
Packets that are about to be sent, one Application Process Identifier (APID) at a time. For each APID it holds the
next count to issue: counts start at 0, advance by one per request and wrap from 16383 to 0. The component only
generates: it validates nothing, emits no events, and nothing but a request changes the counts it issues.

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

The state is fixed in size: one table entry per `ComCfg.Apid` member, with no memory allocated after
construction. The component performs no hardware I/O. Each call is one bounded table lookup and update in the
caller's thread; no runtime performance constraint applies.

### 3.4. Configuration and Setup

The component has no configuration constants and no setup call. The next-count calculation (plus one, modulo 2 to
the power `SpacePacketSubfields::SeqCountWidth`) is `Svc::Ccsds::Utils::SequenceCount::next` in
`Svc/Ccsds/Utils/SequenceCount.hpp` (library `Svc_Ccsds_Utils`), shared with `ApidSequenceValidator`; neither component
defines its own. The APID membership check and the table are direct uses of `ComCfg::Apid::isValid` and
`Fw::ArrayMap`. Compile-time checks that a project's `ComCfg.Apid` keeps the reserved and framework APIDs are in
`Svc/Ccsds/Utils/ApidChecks.hpp`, included by the component header and shared with `ApidSequenceValidator`. The instance needs only a base identifier:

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
| A packet descriptor that is not a `ComCfg.Apid` member halts the software by assertion in `ComQueue`, before a count is requested; this component's own assertion is reached only by a caller that bypasses the `ComCfg.Apid` type | Deployment: add every descriptor it sends to `ComCfg.Apid` |
| Reserved APIDs `SPP_IDLE_PACKET` and `INVALID_UNINITIALIZED` are counted like any other | Caller: do not request counts for them |

## Tests

The system tests run on the `ApidSequenceTest` deployment of the test repository
[`lestarch-autobot/fprime-apid-sequence-test`](https://github.com/lestarch-autobot/fprime-apid-sequence-test), which holds F Prime as a
submodule and is not part of F Prime. Their plan is `ApidSequenceTest/test/int/apid_sequence_generator/plan.md` there.

<!-- fth:tests:begin -->
_Generated by `fth render-sdd-tests` from the plan — do not edit by hand; the package renderer fails when this table and the plan disagree._

| Test | Purpose | Requirements |
|---|---|---|
| L0-1 | Confirms the running ApidSequenceTest image is the manifest's build, from its Svc.Version payloads. | — |
| L0-2 | Proves the marker round-trips and every downlinked APID carries consecutive counts on an idle link. | REQ-ApidSequenceGenerator-002, REQ-ApidSequenceGenerator-003 |
| L2-1 | Proves an APID's first count after startup is 0 and later counts are consecutive. | REQ-ApidSequenceGenerator-001, REQ-ApidSequenceGenerator-002 |
| L2-2 | Proves requests on one APID leave the count of another APID unchanged. | REQ-ApidSequenceGenerator-003, REQ-ApidSequenceGenerator-004 |
| L2-3 | Proves SPP_IDLE_PACKET and INVALID_UNINITIALIZED each hold their own count like any other member. | REQ-ApidSequenceGenerator-004 |
| L2-4 | Proves counts run 0 to 16383 without a break and the next count is 0. | REQ-ApidSequenceGenerator-002, REQ-ApidSequenceGenerator-008 |
| L3-1 | Proves the first count issued on every APID after a restart is 0. | REQ-ApidSequenceGenerator-001 |
| L5-1 | Proves downlinked file packets carry consecutive counts while counts arrive on the file APID. | REQ-ApidSequenceGenerator-002, REQ-ApidSequenceGenerator-007 |
| L5-2 | Proves gaps in counts received on the file APID do not disturb its downlinked counts. | REQ-ApidSequenceGenerator-003, REQ-ApidSequenceGenerator-007, REQ-ApidSequenceGenerator-008 |
| L6-1 | Proves counts received for validation on an APID do not advance its issued count. | REQ-ApidSequenceGenerator-002, REQ-ApidSequenceGenerator-003 |
| L7-1 | Leaves next counts the auditor recomputes from the command record and the link capture alone. | REQ-ApidSequenceGenerator-002, REQ-ApidSequenceGenerator-003, REQ-ApidSequenceGenerator-004 |
<!-- fth:tests:end -->

## Unit-test list

| Test | Description | Requirements |
|---|---|---|
| `FirstCountZero` | The first count requested for each APID after startup is 0. | REQ-ApidSequenceGenerator-001 |
| `Increment` | Each later request returns the previous count plus one. | REQ-ApidSequenceGenerator-002 |
| `WrapAt16384` | The count after 16383 is 0; no issued count exceeds 16383. | REQ-ApidSequenceGenerator-002, -008 |
| `ApidIndependence` | Requests for one APID leave the next count of every other APID unchanged. | REQ-ApidSequenceGenerator-003, -008 |
| `AllApids` | Every `ComCfg.Apid` member, reserved ones included, holds its own count at once. | REQ-ApidSequenceGenerator-004 |
| `InvalidApidAsserts` | An APID value outside `ComCfg.Apid` asserts. | REQ-ApidSequenceGenerator-005 |
| `ConcurrentRequests` | Two threads requesting one APID receive distinct counts that together are consecutive. | REQ-ApidSequenceGenerator-006 |
| `ArgumentUnused` | The `sequenceCount` argument does not change the count returned. | REQ-ApidSequenceGenerator-002 |
| `RandomRequests` | Random requests over random APIDs match a reference model of the counts; the model uses the literal 16384, not the shared helper. | REQ-ApidSequenceGenerator-001, -002, -003, -004, -008 |
| `DownlinkDuringUplink` | Integration test (L5-1, L5-2); no unit test. | REQ-ApidSequenceGenerator-007 |

Component Development Checklist: [checklist.md](checklist.md)
