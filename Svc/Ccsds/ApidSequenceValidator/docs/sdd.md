# Svc::Ccsds::ApidSequenceValidator

## Introduction

`Svc::Ccsds::ApidSequenceValidator` checks the Packet Sequence Count of received CCSDS Space Packets, one
Application Process Identifier (APID) at a time. For each APID it holds an expected count: the count of the last
packet received for that APID plus one, modulo 16384. A received count that differs from the expected count is a
mismatch, reported as an event that names the APID. The component only validates: it issues no sequence counts,
and nothing but a received count changes what it expects.

## Requirements

| ID | Requirement | Verification |
|---|---|---|
| REQ-ApidSequenceValidator-001 | The component shall hold an expected count for every `ComCfg.Apid` member at the same time. | Unit Test |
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

### External References

| Document | Identifier / Revision | Type | Governs |
|---|---|---|---|
| Space Packet Protocol | CCSDS 133.0-B-2, June 2020 | Standard | Packet Sequence Count width, modulo and per-APID independence; Packet Name alternative; Idle Packet APID |
