# Flight-Ground Interface: F´ Packet Structure

This page gives the byte layout of the data exchanged between F´ flight software and a ground system. Use it to write or
check a ground decoder, or to read a captured byte stream. It starts at the outermost layer and works inward.

For how the flight components behave, see [Communication Stack](system-functional/communication.md),
[CCSDS Protocol](system-functional/ccsds-protocol.md), and
[File Management](system-functional/file-management.md). To add your own packet types, see
[Add Custom Uplink and Downlink Data Types](../how-to/develop/custom-uplink-downlink-data.md).

> [!IMPORTANT]
> Sizes and offsets are for the **default configuration**: `FpConfig.fpp`, `FpConstants.fpp`, and `ComCfg.fpp` in
> `default/config/`. A project that overrides these files changes the layouts. The project's
> [JSON dictionary](fpp-json-dict.md) records the values that were built.

## Conventions

### Byte and bit order

Multi-byte fields are **big-endian** (most significant byte first), including checksums. In the bit diagrams, bit 0 is
the first bit sent, which is the most significant bit. In the bit tables, bit 0 is the least significant bit of the
field.

### Configurable types

| Type | Default | Bytes | Used for |
|---|---|---:|---|
| `FwPacketDescriptorType` | `U16` | 2 | Packet descriptor |
| `FwOpcodeType` | `U32` | 4 | Command opcode |
| `FwEventIdType` | `U32` | 4 | Event ID |
| `FwChanIdType` | `U32` | 4 | Telemetry channel ID |
| `FwTlmPacketizeIdType` | `U16` | 2 | Telemetry packet ID |
| `FwTimeBaseStoreType` | `U16` | 2 | Time base |
| `FwTimeContextStoreType` | `U8` | 1 | Time context |
| `FwSizeStoreType` | `FwSizeType` | 8 on 64-bit Unix platforms | Length in front of a string |

> [!WARNING]
> `FwSizeStoreType` follows the platform's `FwSizeType`, so its size can differ between platforms. Take it from the
> dictionary of the deployment that you are decoding.

### Data values

Command arguments, event arguments, and telemetry values are encoded as follows, with no padding and no type
information. The dictionary is needed to decode them.

| FPP type | Encoding |
|---|---|
| Integers | Big-endian, at their declared width |
| `F32`, `F64` | IEEE 754, big-endian |
| `bool` | One byte: `0xFF` for true, `0x00` for false |
| `enum` | The enum's representation type (`I32` unless declared otherwise) |
| `string` | Length (`FwSizeStoreType`), then that many characters, with no terminator |
| Array | Each element in order, with no count |
| Struct | Each member in order |

For example, the string `AB` is `00 00 00 00 00 00 00 02 41 42` on 64-bit Linux.

## Layer Overview

Each F´ packet (command, event, telemetry, or file) starts with a *packet descriptor*. A link then carries it in one of
two framing stacks:

```text
CCSDS                                       F´ protocol
------------------------------              ------------------------------
[ TC, TM, or AOS transfer frame ]           [ F´ frame header ]
  [ Space Packet ]                            [ packet descriptor ]
    [ packet descriptor ]                       [ packet contents ]
      [ packet contents ]                   [ F´ frame trailer ]
```

The descriptor and packet contents are the same in both.

| Stack | Subtopology | Uplink | Downlink |
|---|---|---|---|
| CCSDS | `Svc.ComCcsds` | TC frame, one Space Packet | TM frame, one or more Space Packets |
| CCSDS with link encryption | `Svc.ComCcsdsSdls` | As above, [encrypted](#link-encryption-sdls) | As above, encrypted |
| F´ protocol | `Svc.ComFprime` | F´ frame, one packet | F´ frame, one packet |

AOS frames are supported by the `Svc.Ccsds.AosFramer` and `Svc.Ccsds.AosDeframer` components, but no subtopology in the
framework uses them.

## CCSDS Transfer Frames

All three frame types can end with a Frame Error Control Field (FECF). This is a CRC-16 with polynomial `0x1021`,
initial value `0xFFFF`, and no final XOR. It covers every byte of the frame before the FECF.

The default spacecraft ID is `ComCfg.SpacecraftId`, `0x0044`.

### TC Transfer Frame (Uplink)

```mermaid
packet-beta
title TC primary header (bits)
0-1: "Version"
2: "B"
3: "C"
4-5: "Rsvd"
6-15: "Spacecraft ID"
16-21: "VCID"
22-31: "Frame length"
32-39: "Sequence number"
```

| Offset | Bytes | Field |
|---:|---:|---|
| 0 | 2 | Flags and spacecraft ID |
| 2 | 2 | Virtual channel ID and frame length |
| 4 | 1 | Frame sequence number |
| 5 | N | One Space Packet |
| 5+N | 2 | FECF (required) |

| Offset | Bits | Field | Value F´ expects |
|---:|---:|---|---|
| 0 | 15–14 | Frame version | 0 |
| 0 | 13 | Bypass flag (`B`) | 1 |
| 0 | 12 | Control command flag (`C`) | 0 |
| 0 | 11–10 | Reserved | 0 |
| 0 | 9–0 | Spacecraft ID | Configured spacecraft ID |
| 2 | 15–10 | Virtual channel ID | Any, by default |
| 2 | 9–0 | Frame length | Total bytes in the frame, including the FECF, minus 1 |

- **The first two bytes find the frame.** The frame detector looks for exactly these values, so a frame with any other
  flags is not detected. With the default spacecraft ID, the bytes are `20 44`.
- **The FECF is always checked.** CCSDS makes it optional, but F´ drops a frame without a valid one.
- **The sequence number is not checked.** F´ expects Type-BD frames, which bypass the CCSDS sequence checks (FARM).
- **Maximum size:** 1024 bytes, which leaves 1017 for the Space Packet.
- **One packet per frame:** bytes after the first Space Packet are ignored.

Sources: `Svc/Ccsds/TcDeframer`, `Svc/FrameAccumulator/FrameDetector/CcsdsTcFrameDetector.cpp`

### TM Transfer Frame (Downlink)

```mermaid
packet-beta
title TM primary header (bits)
0-1: "Ver"
2-11: "Spacecraft ID"
12-14: "VCID"
15: "O"
16-23: "Master count"
24-31: "VC count"
32: "H"
33: "S"
34: "P"
35-36: "Seg"
37-47: "First header pointer"
```

Every frame is `ComCfg.TmFrameFixedSize` bytes, 1024 by default.

| Offset | Bytes | Field |
|---:|---:|---|
| 0 | 2 | Frame and channel identification |
| 2 | 1 | Master channel frame count |
| 3 | 1 | Virtual channel frame count |
| 4 | 2 | Data field status |
| 6 | 1016 | Data field: Space Packets, filled with an idle packet |
| 1022 | 2 | FECF |

| Offset | Bits | Field | Value F´ sends |
|---:|---:|---|---|
| 0 | 15–14 | Frame version | 0 |
| 0 | 13–4 | Spacecraft ID | Configured spacecraft ID |
| 0 | 3–1 | Virtual channel ID | 1 by default |
| 0 | 0 | Operational control field flag (`O`) | 0 |
| 4 | 15 | Secondary header flag (`H`) | 0 |
| 4 | 14 | Synchronization flag (`S`) | 0 |
| 4 | 13 | Packet order flag (`P`) | 0 |
| 4 | 12–11 | Segment length ID (`Seg`) | `0b11` |
| 4 | 10–0 | First header pointer | See below |

Each framer instance serves one virtual channel, so both frame counts advance together. Each wraps from 255 to 0.

**First header pointer.** This is the offset in the data field of the first Space Packet that starts in the frame.

| Packet spanning | Meaning |
|---|---|
| Off (default) | Always 0. Every frame starts with a new packet and holds only whole packets. |
| On (`ComCcsdsConfig.Aggregator.enablePacketSpanning`) | A packet can continue into the next frame. The pointer skips the continued part, and is `0x7FF` if no packet starts in the frame. The ground must reassemble the packets. |

**Idle fill.** Unused space is filled with one idle Space Packet: APID `0x7FF`, sequence flags `0b11`, sequence count 0,
and `0x44` in every data byte. The smallest idle packet is 7 bytes. With spanning on, an idle packet can also continue
into the next frame.

Sources: `Svc/Ccsds/TmFramer`, `Svc/ComAggregator`, `Svc/Ccsds/Utils/IdlePacket.cpp`

### AOS Transfer Frame

```mermaid
packet-beta
title AOS primary header and M_PDU header (bits)
0-1: "Ver"
2-9: "Spacecraft ID (low 8)"
10-15: "VCID"
16-39: "Virtual channel frame count"
40: "R"
41: "C"
42-43: "ID hi"
44-47: "Cycle"
48-63: "First header pointer"
```

The frame size is fixed and is set by the framer's `configure()` call. The maximum and the default are both
`ComCfg.AosMaxFrameFixedSize`, 1536 bytes.

| Offset | Bytes | Field |
|---:|---:|---|
| 0 | 2 | Frame and channel identification |
| 2 | 4 | Frame count and signaling |
| 6 | 2 | First header pointer (the M_PDU header) |
| 8 | … | Packet zone: packets, filled with idle packets |
| End − 2 | 2 | FECF (on by default, can be turned off with `configure()`) |

| Offset | Bits | Field | Value F´ sends |
|---:|---:|---|---|
| 0 | 15–14 | Frame version | `0b01` |
| 0 | 13–6 | Spacecraft ID, low 8 bits | Configured spacecraft ID |
| 0 | 5–0 | Virtual channel ID | 1 by default |
| 2 | 31–8 | Virtual channel frame count | Low 24 bits of the count |
| 2 | 7 | Replay flag (`R`) | 0 |
| 2 | 6 | Cycle count in use flag (`C`) | 1 |
| 2 | 5–4 | Spacecraft ID, high 2 bits | Configured spacecraft ID |
| 2 | 3–0 | Frame count cycle | High 4 bits of the count |

Packets can always span AOS frames. The first header pointer is the offset in the packet zone of the first packet that
starts in the frame, or `0xFFFF` if none does. The deframer also accepts `0xFFFE`, which marks a frame that holds only
idle data.

The deframer accepts CCSDS Encapsulation Packets as well as Space Packets. The framer fills with idle Space Packets.

Sources: `Svc/Ccsds/AosFramer`, `Svc/Ccsds/AosDeframer`

### Sync Marker

`Svc.Ccsds.AsmFramer` is an optional component that puts an Attached Sync Marker in front of each TM or AOS frame. The
default marker is the 4 bytes `1A CF FC 1D`. It is not part of the frame, so the frame size, first header pointer, and
FECF do not include it. `Svc.ComCcsds` does not add a marker.

Source: `Svc/Ccsds/AsmFramer`

### Link Encryption (SDLS)

With `Svc.ComCcsdsSdls`, the data field of each TC or TM frame holds a security association (SA) index and protected
data instead of plain Space Packets:

| Offset in data field | Bytes | Field |
|---:|---:|---|
| 0 | 2 | SA index |
| 2 | … | Output of the encryption component |

The contents after the SA index depend on the encryption component:

| Component | Contents |
|---|---|
| `Svc.Ccsds.ClearTextEncryptor` (default) | The Space Packets, unchanged. **This gives no security.** |
| `Svc.Ccsds.AesGcmEncryptor` | Initialization vector (12 bytes), AES-256-GCM ciphertext, authentication code (16 bytes) |

AES-GCM also authenticates the virtual channel ID and SA index. See the
[AesGcmEncryptor](../../Svc/Ccsds/AesGcmEncryptor/docs/sdd.md) design document for that layout.

The TM frame size does not change, so less space is left for Space Packets. The first header pointer gives the offset
in the Space Packet data before it was encrypted.

Source: `Svc/Ccsds/CcsdsSdlsFramer`, `Svc/Ccsds/CcsdsSdlsDeframer`

## CCSDS Space Packet

```mermaid
packet-beta
title Space Packet primary header (bits)
0-2: "Version"
3: "T"
4: "S"
5-15: "APID"
16-17: "Flags"
18-31: "Sequence count"
32-47: "Data length"
```

| Offset | Bytes | Field |
|---:|---:|---|
| 0 | 2 | Packet identification |
| 2 | 2 | Sequence control |
| 4 | 2 | Data length: bytes in the data field, minus 1 |
| 6 | N | Data field: packet descriptor and packet contents |

| Offset | Bits | Field | Value F´ sends |
|---:|---:|---|---|
| 0 | 15–13 | Packet version | 0 |
| 0 | 12 | Packet type (`T`) | 0 (telemetry) |
| 0 | 11 | Secondary header flag (`S`) | 0 |
| 0 | 10–0 | APID | Same value as the packet descriptor |
| 2 | 15–14 | Sequence flags | `0b11` (not segmented) |
| 2 | 13–0 | Sequence count | Counts up separately for each APID |

These are the defaults. A project component can set the packet type, secondary header flag, and sequence flags through
the frame context.

- **On uplink, set both the APID and the packet descriptor.** F´ routes the packet by its APID, and then the receiving
  component checks the descriptor. They must have the same value.
- **A wrong sequence count does not drop the packet.** F´ reports it in an event and continues from the received value.
- **Uplink and downlink share one count per APID.** `Svc.ComCcsds` uses one `Svc.Ccsds.ApidManager` for both directions, so
  an uplinked file packet also changes the next count sent on downlinked file packets.

Sources: `Svc/Ccsds/SpacePacketFramer`, `Svc/Ccsds/SpacePacketDeframer`, `Svc/Ccsds/ApidManager`

## F´ Protocol Frame

| Offset | Bytes | Field | Value |
|---:|---:|---|---|
| 0 | 4 | Start word | `0xDEADBEEF` |
| 4 | 4 | Length | N, the payload bytes only |
| 8 | N | Payload | Packet descriptor and packet contents |
| 8+N | 4 | Checksum | Covers the header and payload |

The checksum comes from the hash that the project selects for `Utils::Hash`. The default is the IEEE 802.3 CRC-32, which
gives `0xCBF43926` for the ASCII text `123456789`.

Sources: `Svc/FprimeProtocol/FprimeProtocol.fpp`, `Svc/FprimeFramer`, `Svc/FprimeDeframer`, `Utils/Hash`

## Packet Descriptor

The first 2 bytes of every F´ packet give its type. The values are the `ComCfg.Apid` enumeration in
`default/config/ComCfg.fpp`, and projects can add their own.

| Value | Name | Contents |
|---:|---|---|
| `0x0000` | `FW_PACKET_COMMAND` | [Command](#command-packet) |
| `0x0001` | `FW_PACKET_TELEM` | [Telemetry channels](#telemetry-channel-packet) |
| `0x0002` | `FW_PACKET_LOG` | [Event](#event-packet) |
| `0x0003` | `FW_PACKET_FILE` | [File packet](#file-packets), or a CFDP PDU |
| `0x0004` | `FW_PACKET_PACKETIZED_TLM` | [Packetized telemetry](#packetized-telemetry-packet) |
| `0x0005` | `FW_PACKET_DP` | Data product. Used [inside data product files](#data-products), not sent as a packet |
| `0x0006` | `FW_PACKET_IDLE` | Reserved |
| `0x0007` | `FW_PACKET_PARAM` | Reserved |
| `0x00FE` | `FW_PACKET_HAND` | Reserved |
| `0x00FF` | `FW_PACKET_UNKNOWN` | Marks a packet whose type is not known. Not sent |
| `0x07FF` | `SPP_IDLE_PACKET` | APID of an idle Space Packet. It has no descriptor |
| `0x0800` | `INVALID_UNINITIALIZED` | Marks an invalid value. Not sent |

No component in the framework sends or receives the reserved types.

## Packet Contents

Offsets in this section start at the packet descriptor. Commands, events, and telemetry are limited to
`FW_COM_BUFFER_MAX_SIZE`, 512 bytes, including the descriptor.

### Command Packet

| Offset | Bytes | Field |
|---:|---:|---|
| 0 | 2 | Descriptor, `0x0000` |
| 2 | 4 | Opcode |
| 6 | 0 to 506 | Arguments, in the order they are declared |

Source: `Fw/Cmd/CmdPacket.cpp`

### Event Packet

| Offset | Bytes | Field |
|---:|---:|---|
| 0 | 2 | Descriptor, `0x0002` |
| 2 | 4 | Event ID |
| 6 | 11 | [Time tag](#time-tag) |
| 17 | 0 to 495 | Arguments, in the order they are declared |

For example, event `0x01020304` with one `U16` argument of `0xBEEF`:

```text
00 02 | 01 02 03 04 | 00 02 07 11 22 33 44 00 0A 0B 0C | BE EF
```

Source: `Fw/Log/LogPacket.cpp`

### Telemetry Channel Packet

Sent by `Svc.TlmChan`. One packet holds as many channel entries as fit. Each entry is:

| Offset in entry | Bytes | Field |
|---:|---:|---|
| 0 | 4 | Channel ID |
| 4 | 11 | [Time tag](#time-tag) |
| 15 | N | Value |

The first entry starts at offset 2, after the descriptor `0x0001`. There is no entry count and no value length. The
decoder must use the dictionary to find the size of each value, and so where the next entry starts. The largest value
that fits is 495 bytes.

Sources: `Fw/Tlm/TlmPacket.cpp`, `Svc/TlmChan`

### Packetized Telemetry Packet

Sent by `Svc.TlmPacketizer`. The packet ID selects a list of channels defined in FPP.

| Offset | Bytes | Field |
|---:|---:|---|
| 0 | 2 | Descriptor, `0x0004` |
| 2 | 2 | Packet ID |
| 4 | 11 | [Time tag](#time-tag) for the whole packet |
| 15 | … | Channel values in packet order, with no channel IDs or lengths |

Source: `Svc/TlmPacketizer/TlmPacketizer.cpp`

### File Packets

`Svc.FileUplink` and `Svc.FileDownlink` use these packets. Every file packet starts with the same fields:

| Offset | Bytes | Field |
|---:|---:|---|
| 0 | 2 | Descriptor, `0x0003` |
| 2 | 1 | Type: 0 = start, 1 = data, 2 = end, 3 = cancel |
| 3 | 4 | Sequence index: 0 for the start packet, then up by 1 for each packet |

**Start** then has:

| Offset | Bytes | Field |
|---:|---:|---|
| 7 | 4 | File size in bytes |
| 11 | 1 | Source path length, S |
| 12 | S | Source path |
| 12+S | 1 | Destination path length, D |
| 13+S | D | Destination path |

**Data** then has:

| Offset | Bytes | Field |
|---:|---:|---|
| 7 | 4 | Offset of this data in the file |
| 11 | 2 | Data size, N |
| 13 | N | File data |

**End** then has:

| Offset | Bytes | Field |
|---:|---:|---|
| 7 | 4 | CFDP checksum of the whole file |

**Cancel** has no other fields.

> [!NOTE]
> Path lengths are 1 byte, unlike the string encoding used everywhere else.

If a project uses `Svc.Ccsds.CfdpManager` instead, the descriptor `0x0003` is followed by a CCSDS File Delivery
Protocol PDU, not by these packets.

Sources: `Fw/FilePacket`, `Svc/Ccsds/CfdpManager`

### Data Products

Data products are written to files and sent as [file packets](#file-packets), so the ground sees this layout only after
it rebuilds the file:

| Offset | Bytes | Field |
|---:|---:|---|
| 0 | 2 | Descriptor, `0x0005` |
| 2 | 4 | Container ID |
| 6 | 4 | Priority |
| 10 | 11 | [Time tag](#time-tag) |
| 21 | 1 | Processing types |
| 22 | 32 | User data |
| 54 | 1 | State |
| 55 | 8 | Data size, N (`FwSizeStoreType`, 8 bytes on 64-bit Unix platforms) |
| 63 | 4 | Header hash |
| 67 | N | Records |
| 67+N | 4 | Data hash |

See the [data product design document](../../Fw/Dp/docs/sdd.md#51-serialized-container-format) for the record layout.

Source: `Fw/Dp/DpContainer.hpp`

## Time Tag

| Offset in tag | Bytes | Field |
|---:|---:|---|
| 0 | 2 | Time base |
| 2 | 1 | Time context, set by the project |
| 3 | 4 | Seconds |
| 7 | 4 | Microseconds |

| Time base | Value |
|---|---:|
| `TB_NONE` | 0 |
| `TB_PROC_TIME` | 1 |
| `TB_WORKSTATION_TIME` | 2 |
| `TB_SC_TIME` | 3 |
| `TB_DONT_CARE` | `0xFFFF` |

Sources: `Fw/Time/Time.hpp`, `default/config/FpConfig.fpp`
