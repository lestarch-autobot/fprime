# Svc::Ccsds::ApidSequenceGenerator

## Introduction

`Svc::Ccsds::ApidSequenceGenerator` issues the Packet Sequence Count for CCSDS Space Packets that are about to be
sent, one Application Process Identifier (APID) at a time. For each APID it holds the next count to issue: counts
start at 0, advance by one per request and wrap from 16383 to 0. The component only generates: it validates
nothing, emits no events, and nothing but a request changes the counts it issues.

## Requirements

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

### External References

| Document | Identifier / Revision | Type | Governs |
|---|---|---|---|
| Space Packet Protocol | CCSDS 133.0-B-2, June 2020 | Standard | Packet Sequence Count width, modulo and per-APID independence |
