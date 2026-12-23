# Svc::Ccsds::ApidManager

**Deprecated** — see [Idiosyncrasies](#idiosyncrasies).

The `Svc::Ccsds::ApidManager` component manages CCSDS Application Process Identifier (APID) sequence counts for the F Prime communications stack. It provides per-APID sequence count tracking and validation, supporting the construction and checking of CCSDS Space Packet headers by other components (such as `SpacePacketFramer` and `SpacePacketDeframer`).

The `ApidManager` is typically used in conjunction with the [`SpacePacketFramer`](../../SpacePacketFramer/docs/sdd.md) (to provide incrementing sequence counts for each APID) and the [`SpacePacketDeframer`](../../SpacePacketDeframer/docs/sdd.md) (to validate received sequence counts and detect dropped or out-of-order packets).

## Functionality

- Maintains a `Fw::ArrayMap` of APIDs and their associated 14-bit sequence counts. The map is sized to the number of APIDs configured in the ComCfg.Apid enum.
- Provides a way to retrieve the current sequence count for a given APID through a port call.
- Provides a way to validate a received sequence count for a given APID through a port call.

## Port Descriptions

| Kind            | Name                  | Port Type                | Description                                                                 |
|-----------------|-----------------------|--------------------------|-----------------------------------------------------------------------------|
| guarded input   | validateApidSeqCountIn| Ccsds.ApidSequenceCount  | Validates a received sequence count for a given APID.                       |
| guarded input   | getApidSeqCountIn     | Ccsds.ApidSequenceCount  | Returns and increments the sequence count for a given APID.                 |

## Events

| Name                   | Severity      | Description                                                                 |
|------------------------|---------------|-----------------------------------------------------------------------------|
| UnexpectedSequenceCount| warning low   | Received an unexpected sequence count for an APID.                          |

## Usage

- The `getApidSeqCountIn` port is called by a component (e.g., `SpacePacketFramer`) to obtain and increment the sequence count for a given APID when constructing a new Space Packet.
- The `validateApidSeqCountIn` port is called by a component (e.g., `SpacePacketDeframer`) to check the sequence count of a received Space Packet. If the count does not match the expected value, an event is logged and the onboard count is synchronized.

## Idiosyncrasies

`ApidManager` is deprecated and kept unchanged for existing deployments. New designs should use
[`Svc::Ccsds::ApidSequenceGenerator`](../../ApidSequenceGenerator/docs/sdd.md) for outgoing packets and
[`Svc::Ccsds::ApidSequenceValidator`](../../ApidSequenceValidator/docs/sdd.md) for received packets. Its known
defects and idiosyncrasies follow.

- **One count per APID for both directions.** `getApidSeqCountIn` and `validateApidSeqCountIn` read and advance the
  same count. An APID used both ways, such as `FW_PACKET_FILE`, has its uplink checked against a count that
  downlink packets also advance.
- **False mismatch events.** Each packet sent on an APID advances the count the next received packet of that APID
  is checked against, so `UnexpectedSequenceCount` is emitted with no packet lost.
- **Masked losses.** A lost uplink packet goes unreported when one downlink packet of the same APID advanced the
  count in its place.
- **Downlink counts are not continuous.** Every validated packet advances the count used for downlink, and every
  mismatch sets it to the received count plus one, so downlink counts on a shared APID skip, rewind or repeat.
- **The event does not name the APID.** `UnexpectedSequenceCount` carries only the received and expected counts.
- **The event is not throttled.** A lossy link emits one event per mismatch.
- **The first received packet is expected to carry count 0.** A sender that is already counting, for example a
  ground system that kept running across a flight software restart, causes an event on its first packet.
- **Received counts are not range checked.** A value above 16383 always mismatches; the count is then set to that
  value plus one, modulo 16384.
- **A Packet Name is validated as a count.** CCSDS 133.0-B-2 lets a telecommand packet carry a Packet Name in the
  14-bit field instead of a count. The component cannot tell the two apart and reports such names as mismatches.
- **Every APID is validated alike.** `SPP_IDLE_PACKET` is counted as an ordinary APID, and so is
  `INVALID_UNINITIALIZED`, which `SpacePacketDeframer` substitutes for every APID it does not know; unknown APIDs
  therefore share one count.
- **The table holds `ComCfg::Apid::NUM_CONSTANTS` entries.** A caller that passes more distinct values than that,
  which requires values that are not `ComCfg.Apid` members, trips an assertion.

## Requirements

| Name                              | Description                                                                 | Validation           |
|-----------------------------------|-----------------------------------------------------------------------------|----------------------|
| SVC-Ccsds-APID-MANAGER-001         | The ApidManager shall track a 14-bit sequence count for each APID.          | Unit Test            |
| SVC-Ccsds-APID-MANAGER-002         | The ApidManager shall provide the current sequence count for a given APID.  | Unit Test            |
| SVC-Ccsds-APID-MANAGER-003         | The ApidManager shall increment the sequence count for each APID on request.| Unit Test            |
| SVC-Ccsds-APID-MANAGER-004         | The ApidManager shall provide validation of a received sequence counts for each APID.  | Unit Test |
| SVC-Ccsds-APID-MANAGER-005         | The ApidManager shall emit an event if an unexpected sequence count is received.| Unit Test        |
| SVC-Ccsds-APID-MANAGER-007         | The ApidManager shall synchronize the onboard sequence count if a mismatch is detected.| Unit Test   |

## See Also

- [`Svc::Ccsds::SpacePacketFramer`](../../SpacePacketFramer/docs/sdd.md)
- [`Svc::Ccsds::SpacePacketDeframer`](../../SpacePacketDeframer/docs/sdd.md)
- [CCSDS Space Packet Protocol (CCSDS 133.0-B-2)](https://ccsds.org/Pubs/133x0b2e2.pdf)
