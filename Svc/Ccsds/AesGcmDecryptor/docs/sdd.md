# Svc::Ccsds::AesGcmDecryptor

## 1. Introduction

`Svc::Ccsds::AesGcmDecryptor` is a passive component. The `Svc::Ccsds::AesGcmDecryptor` component decrypts and authenticates uplink data under AES-256-GCM, per CCSDS. It implements `Svc.Ccsds.CcsdsSdlsDecrypt` toward a decryption client (typically [`Svc::Ccsds::CcsdsSdlsDeframer`](../../CcsdsSdlsDeframer/docs/sdd.md) via [`Svc::Ccsds::SdlsSaRouter`](../../SdlsSaRouter/docs/sdd.md)) and `Svc.Ccsds.SdlsKeyInterfaceClient` toward a key supplier such as [`Svc::Ccsds::SdlsFileKeyManager`](../../SdlsFileKeyManager/docs/sdd.md). It is the security-providing alternative to [`Svc::Ccsds::ClearTextDecryptor`](../../ClearTextDecryptor/docs/sdd.md), and the uplink mirror of [`Svc::Ccsds::AesGcmEncryptor`](../../AesGcmEncryptor/docs/sdd.md).

## 2. Requirements

| Name | Description | Rationale | Validation |
|---|---|---|---|
| SVC-CCSDS-AES-DECRYPTOR-001 | On a successful request, the AesGcmDecryptor shall decrypt the buffer in place and emit the plaintext on `decryptOut` with status `SUCCESS`. | Plaintext is never longer than ciphertext, so no second buffer is needed. | Unit Test |
| SVC-CCSDS-AES-DECRYPTOR-002 | The AesGcmDecryptor shall authenticate, as AES-GCM AAD, the masked TC primary header carrying the virtual channel ID together with the SA index, and reject a frame authenticated for any other VC or SA. | CCSDS 355.0-B-2 binds a frame to its VC and SA. | Unit Test |
| SVC-CCSDS-AES-DECRYPTOR-003 | The AesGcmDecryptor shall return `MAC_VERIFICATION_FAILURE`, distinct from `DECRYPTION_FAILURE`, when the IV, ciphertext, or MAC has been modified or the frame was not built for this SA and VC, and shall remain able to decrypt subsequent frames. | CCSDS 355.0-B-2 sect. 3.3.3.2 requires an authentication verdict distinguishable from a processing error; the two call for different ground responses. | Unit Test |
| SVC-CCSDS-AES-DECRYPTOR-004 | The AesGcmDecryptor shall return `DECRYPTION_FAILURE`, without requesting a key, for a buffer too short to hold an IV and a MAC. | An uplink buffer is attacker-influenced and must be bounded before use; the ciphertext length is handed to OpenSSL as an `int`. | Unit Test |
| SVC-CCSDS-AES-DECRYPTOR-005 | The AesGcmDecryptor shall return `KEY_ERROR` when the key manager reports failure or supplies a key that is not AES-256 sized. | A wrong-sized key would otherwise decrypt under unintended material. | Unit Test |
| SVC-CCSDS-AES-DECRYPTOR-006 | The buffer emitted on `decryptOut` shall retain the allocation context and original allocation pointer of the buffer received on `decryptIn`. | `Svc.BufferManager` deallocates by context and asserts the data pointer lies within the slot it issued. | Unit Test |
| SVC-CCSDS-AES-DECRYPTOR-007 | A buffer received on `decryptReturnIn` shall be returned on `bufferReturnOut`. | Every buffer emitted is the one that arrived. | Unit Test |
| SVC-CCSDS-AES-DECRYPTOR-008 | The AesGcmDecryptor shall perform the authenticated-encryption receiving procedure of the Space Data Link Security Protocol, CCSDS 355.0-B-2, on TC frame data, subject to the deviations listed under Idiosyncrasies. | States the standard and issue the component is written against. | Inspection |
| SVC-CCSDS-AES-DECRYPTOR-009 | When anti-replay checking is enabled and a reference IV is held, the AesGcmDecryptor shall accept an authenticated frame only if its IV, read as a 96-bit big-endian sequence number, is one of the next `window` values after the reference modulo 2^96, and shall otherwise return `ANTI_REPLAY_FAILURE` on `decryptOut` without narrowing the buffer received. | CCSDS 355.0-B-2 §4.2.4.4 requires replayed frames to be discarded; a captured TC frame otherwise authenticates again. The forward-only window matches the ground segment's check. | Unit Test |
| SVC-CCSDS-AES-DECRYPTOR-010 | The AesGcmDecryptor shall move the reference IV only to the IV of a frame that authenticated and was accepted. | A forged, out-of-window, or undecryptable frame must not be able to desynchronize the window. | Unit Test |
| SVC-CCSDS-AES-DECRYPTOR-011 | The AesGcmDecryptor shall report each frame refused by the anti-replay check with the `IvReplayed` event, limited to 5 reports in any 60 seconds. | A replay is evidence of an attack or of a ground sequence fault and must reach the operator without flooding the event channel. | Unit Test |
| SVC-CCSDS-AES-DECRYPTOR-012 | Anti-replay checking shall be enabled from construction with a window of `DEFAULT_ANTI_REPLAY_WINDOW`, shall be disabled only through `configureAntiReplay`, and while disabled the IV shall not be compared with the reference. | CCSDS 355.0-B-2 §4.2.4.4 requires the receiver to check the sequence number, so the protection must not depend on a project remembering to enable it; a ground segment that does not send sequential IVs must remain usable by an explicit choice. | Unit Test |
| SVC-CCSDS-AES-DECRYPTOR-013 | While no reference IV is held, the AesGcmDecryptor shall accept the first authenticated frame whatever its IV and take that IV as the reference. | After a restart the ground segment's sequence position is unknown unless the project restores it; refusing every frame would lock the command link out. | Unit Test |

### 2.1. External References

| Document | Identifier / Revision | Type | Governs |
|---|---|---|---|
| [Space Data Link Security Protocol](https://ccsds.org/Pubs/355x0b2.pdf) | CCSDS 355.0-B-2 (Issue 2, July 2022) | Standard | Security Header and Trailer layout, authentication mask, receiving procedure and verification status codes |

## 3. Design

### 3.1. Component Diagram

![Component Svc.Ccsds.AesGcmDecryptor](img/AesGcmDecryptor.svg)

### 3.2. Ports

The component is passive with no commands, telemetry, or parameters, and allocates no memory after construction. It composes two interfaces and the event ports:

| Name | Kind | Type | Description | Requirements |
|---|---|---|---|---|
| `decryptIn` | `guarded input` | `Svc.Ccsds.CcsdsSdlsEncryption` | Receives the SA index and ciphertext buffer to decrypt. | SVC-CCSDS-AES-DECRYPTOR-001, SVC-CCSDS-AES-DECRYPTOR-002, SVC-CCSDS-AES-DECRYPTOR-003, SVC-CCSDS-AES-DECRYPTOR-004, SVC-CCSDS-AES-DECRYPTOR-005, SVC-CCSDS-AES-DECRYPTOR-006, SVC-CCSDS-AES-DECRYPTOR-008, SVC-CCSDS-AES-DECRYPTOR-009, SVC-CCSDS-AES-DECRYPTOR-010, SVC-CCSDS-AES-DECRYPTOR-012, SVC-CCSDS-AES-DECRYPTOR-013 |
| `decryptOut` | `output` | `Svc.Ccsds.CcsdsSdlsData` | Sends the operation status and decrypted data upstream. | SVC-CCSDS-AES-DECRYPTOR-001, SVC-CCSDS-AES-DECRYPTOR-002, SVC-CCSDS-AES-DECRYPTOR-003, SVC-CCSDS-AES-DECRYPTOR-004, SVC-CCSDS-AES-DECRYPTOR-005, SVC-CCSDS-AES-DECRYPTOR-006, SVC-CCSDS-AES-DECRYPTOR-008, SVC-CCSDS-AES-DECRYPTOR-009, SVC-CCSDS-AES-DECRYPTOR-010, SVC-CCSDS-AES-DECRYPTOR-012, SVC-CCSDS-AES-DECRYPTOR-013 |
| `decryptReturnIn` | `sync input` | `Svc.ComDataWithContext` | Receives back ownership of buffers sent on `decryptOut`. | SVC-CCSDS-AES-DECRYPTOR-007 |
| `bufferReturnOut` | `output` | `Svc.ComDataWithContext` | Returns the incoming buffer for deallocation. | SVC-CCSDS-AES-DECRYPTOR-007 |
| `keyGet` | `output` | `Svc.Ccsds.SdlsKey` | Requests the AES-256 key bound to the frame's security association. | SVC-CCSDS-AES-DECRYPTOR-005 |
| `logOut` | `event` | `Fw.Log` | Emits the `IvReplayed` event. | SVC-CCSDS-AES-DECRYPTOR-011 |
| `logTextOut` | `text event` | `Fw.LogText` | Emits the `IvReplayed` event as text. | - |
| `timeCaller` | `time get` | `Fw.Time` | Gets the time tag of `IvReplayed` and the time its throttle is measured against. Must be connected when anti-replay checking is enabled. | SVC-CCSDS-AES-DECRYPTOR-011 |

Every outcome, including a failed authentication, is reported as an `SdlsStatus` on `decryptOut`. The one event, `IvReplayed`, additionally reports a frame refused by the anti-replay check.

### 3.3. State

State is held in the member variables declared in [`AesGcmDecryptor.hpp`](../AesGcmDecryptor.hpp):

| Member | Meaning |
|---|---|
| `m_cipher` | The component's own `Svc::Ccsds::Utils::AesGcmCipher`: one OpenSSL cipher context, built at construction and re-keyed per frame. |
| `m_aad` | The AAD for the most recent (VC, SA) pair, rebuilt only when either changes. |
| `m_antiReplayEnabled`, `m_antiReplayWindow` | Whether the anti-replay check runs, and how many IVs past the reference it accepts. |
| `m_lastAcceptedIvValid`, `m_lastAcceptedIv` | Whether a reference IV is held, and the IV of the last frame accepted. |

None of this state survives a restart.

### 3.4. Configuration and Setup

Compile time: none.

Runtime, both optional and both callable during topology setup or while frames are flowing (they take the same lock as `decryptIn`):

| Call | Effect | Default |
|---|---|---|
| `configureAntiReplay(enabled, window)` | Turns the anti-replay check on or off and sets the window, which must be greater than zero. | Enabled; `DEFAULT_ANTI_REPLAY_WINDOW` (10) |
| `setLastAcceptedIv(iv)` | Sets the reference IV the window is measured from, for a project that restores it from non-volatile storage. | No reference: the first authenticated frame supplies it |

`getLastAcceptedIv(iv)` returns the current reference so that a project can persist it.

The cipher operation and the AES-256-GCM sizes (`KEY_LEN`, `IV_LEN`, `TAG_LEN`, generated from `Svc.Ccsds.SdlsAesGcmKeySize`, `SdlsAesGcmIvSize` and `SdlsAesGcmMacSize`) are shared with the encryptor through [`Svc::Ccsds::Utils::AesGcmCipher`](../../Utils/AesGcm/AesGcmCipher.hpp); each component owns its own instance, which builds its `EVP_CIPHER_CTX` once at construction so `decryptIn` is free of dynamic allocation. The authenticated virtual channel arrives per frame on the frame context. The [`Svc/Ccsds/AesGcmEncryptor`](../../AesGcmEncryptor/docs/sdd.md) downlink path is built the same way.

Because the anti-replay check is on by default, a project must connect `timeCaller` to a time source and `logOut` to an event logger. The `IvReplayed` throttle of 5 reports is cleared only when the time read from `timeCaller` has advanced 60 seconds, so with the port unconnected the time stays at zero and the event falls silent for the rest of the run after its fifth report; frames are still refused.

A key source must be connected to `keyGet` and made ready before the first frame arrives; the component requests a key per frame and reports `KEY_ERROR` if none is available. The in-tree `Svc.Ccsds.SdlsFileKeyManager` needs `configure(path, keySize)` during topology setup.

### 3.5. Port Handlers

Decrypting a frame proceeds as follows:

1. Receive an SA index, ciphertext buffer (`IV (12) | ciphertext | MAC (16)`), and frame context on `decryptIn`.
2. Reject a buffer too short to hold an IV and a MAC with `DECRYPTION_FAILURE` — before requesting a key, since the uplink is attacker-influenced.
3. Request the AES-256 key for the frame's security association via `keyGet`; on failure or a wrong-sized key, report `KEY_ERROR`. The key buffer is wiped on every path, including these.
4. Decrypt in place, authenticating the SA index and virtual channel as AES-GCM additional authenticated data (AAD).
5. On a failed MAC check, report `MAC_VERIFICATION_FAILURE`, distinct from `DECRYPTION_FAILURE`; the component remains able to decrypt subsequent frames.
6. If anti-replay checking is enabled and a reference IV is held, compare the frame's IV with it. An IV that is not one of the next `window` values is refused: emit `IvReplayed`, and report `ANTI_REPLAY_FAILURE` with the buffer at the address and size received (its contents were decrypted in step 4).
7. Take the frame's IV as the new reference, narrow the buffer to the plaintext, and emit it on `decryptOut` with status `SUCCESS`.

The anti-replay check reads the 12-byte IV as one unsigned big-endian number and computes `received - reference` modulo 2^96; the frame is accepted when that distance is in `[1, window]`. A reused IV has distance 0 and an older one has a distance near 2^96, so both are refused, and the sequence may wrap from all ones to zero. The check runs only after the MAC has verified, because the IV of an unauthenticated frame is attacker-chosen. The reference follows accepted frames whether or not the check is enabled, so enabling it later starts from the last frame received. On `ANTI_REPLAY_FAILURE` the buffer has already been decrypted in place and holds the plaintext of the replayed frame; like every non-`SUCCESS` status it must be discarded by the client, which `Svc::Ccsds::CcsdsSdlsDeframer` does.

Decryption is in place, so the emitted buffer is the one received, advanced past the IV and narrowed to the plaintext length; `Fw::Buffer` keeps its allocation context independently of the data pointer, so it remains deallocatable by the issuing `Svc.BufferManager`. Buffers returned on `decryptReturnIn` are passed upstream via `bufferReturnOut` unconditionally, since every buffer emitted is the one that arrived.

The AAD is built by `Svc::Ccsds::Utils::SdlsTcAad`, whose layout matches the ground segment's independent implementation of the same contract. The virtual channel comes from the frame context: `Svc::Ccsds::TcDeframer` reads it from the TC primary header and sets it on the context before stripping that header, so it is still available by decryption time.

### 3.6. Security Considerations

What this component provides: confidentiality, integrity, and authentication of the frame body, bound to the SA index and the virtual channel. A frame modified in flight, built under a different key, or presented on a different virtual channel or SA fails the MAC check.

What it does not provide, and which an operator must plan for:

- **Anti-replay is on by default and requires sequential IVs from the ground.** The ground segment must send IVs as an incrementing sequence number, as CCSDS 355.0-B-2 §4.1.1.4.2 allows for an IV that is a counter. A ground segment that draws a random IV per frame, or that restarts its counter at or behind the reference, is refused from its second frame on with `ANTI_REPLAY_FAILURE`. A project with such a ground segment must call `configureAntiReplay(false, window)` at start-up; with the check disabled, a previously valid TC frame captured off the link and re-injected later passes the MAC check and reaches the command path unchanged.
- **The window is forward-only and has no in-band recovery.** A frame is never accepted at or behind the reference, and a gap of more than `window` lost frames puts every later frame outside the window. The only ways back are `setLastAcceptedIv`, `configureAntiReplay`, or a restart, and none of them is reachable by command through this component, because the command arrives on the link that is refusing frames. A project should size `window` for the worst loss burst it expects and keep a recovery path that does not depend on this link.
- **The reference does not survive a restart.** After a restart the first authenticated frame is accepted whatever its IV. An adversary holding a recording of the link can therefore replay one frame after a restart, and then every recorded frame that followed it, in order, because each is inside the window of the one before. If the first replayed frame is older than the ground segment's position by more than `window`, the genuine frames that follow are refused until the reference is corrected. A project that needs to close this restores the reference with `setLastAcceptedIv` from storage it writes from `getLastAcceptedIv`.
- **One window per component, not per SA.** The reference is shared by every SA routed to this instance. Separate ground senders with separate counters need separate decryptor instances behind `Svc.Ccsds.SdlsSaRouter`.
- **No key rotation.** The key is fetched per frame from the connected key source, so rotation is that component's responsibility. The in-tree `Svc.Ccsds.SdlsFileKeyManager` serves one static key for the life of the process.

## 4. Ground Interface

### 4.1. Commands

This component has no commands.

### 4.2. Parameters

This component has no parameters.

### 4.3. Telemetry

This component has no telemetry.

### 4.4. Events

| Event | Severity | Description | Requirements |
|---|---|---|---|
| `IvReplayed` | WARNING_HI | An authenticated frame carried an IV that was already used, or one outside the anti-replay window, and was dropped. Reports the SA index, the IV received and the reference IV. Throttled to 5 in any 60 seconds. | SVC-CCSDS-AES-DECRYPTOR-011 |

## 5. Example Uses

The diagram below shows one frame decrypted successfully, followed by the buffer return.

```mermaid
sequenceDiagram
    participant Client as Decryption client
    participant Dec as Svc.Ccsds.AesGcmDecryptor
    participant Key as Key source
    Client->>Dec: decryptIn (SA index, IV + ciphertext + MAC, context)
    Note over Dec: Check size holds an IV and a MAC
    Dec->>Key: keyGet (SA index, key buffer)
    Key-->>Dec: SdlsStatus and key
    Note over Dec: Decrypt in place and verify the MAC
    Dec->>Client: decryptOut (SUCCESS, plaintext, context)
    Client->>Dec: decryptReturnIn (buffer, context)
    Dec->>Client: bufferReturnOut (buffer, context)
```

## 6. Idiosyncrasies

Violations, simplifications and assumptions relative to CCSDS 355.0-B-2:

| Kind | CCSDS 355.0-B-2 | Observed | Code |
|---|---|---|---|
| Simplification | §4.2.4.4 f)–j): the receiver shall compare a received anti-replay sequence number against a managed value and window, and discard replayed frames. | The comparison is on by default. A project can turn it off with `configureAntiReplay(false, window)`, after which a replayed authenticated frame is accepted; that configuration does not conform. When on, the IV is the sequence number, the window accepts only values ahead of the last accepted one, and one managed value is held per component rather than per SA; it is not retained across a restart. | `AesGcmDecryptor::decryptIn_handler` in `Svc/Ccsds/AesGcmDecryptor/AesGcmDecryptor.cpp`, `SdlsIvSequence::isInWindow` in `Svc/Ccsds/Utils/SdlsIvSequence.hpp` |
| Violation | §4.2.1.2, Table 6-1: both ends shall initialize a common SA data base before operation, including the receiver's expected sequence number. | The managed value starts unset unless the project calls `setLastAcceptedIv`. The first authenticated frame is then accepted whatever its IV, so after a restart a recorded frame and every recorded frame after it can be replayed in order. | `AesGcmDecryptor::decryptIn_handler` in `Svc/Ccsds/AesGcmDecryptor/AesGcmDecryptor.cpp` |
| Violation | §3.3.3.2: the status codes shall at a minimum include anti-replay sequence number failure and padding error. | `SdlsStatus` has `ANTI_REPLAY_FAILURE` but no padding error code; AES-GCM uses no padding. | `SdlsStatus` in `Svc/Ccsds/Types/Types.fpp` |
| Assumption | §4.2.4.3 a): the receiver shall verify that the SA referenced by the SPI is associated with the frame's Global Virtual Channel. | The VCID authenticated is the one carried by the received frame; no SA-to-VC association is held or checked in this component. A frame whose VCID was altered in transit fails the MAC check through the AAD and is reported as `MAC_VERIFICATION_FAILURE`, not as an SA mismatch. The association is instead a deployment configuration: with `TcDeframer::configure(vcId, spacecraftId, false)` only one virtual channel reaches the SDLS components, so every SA is used with that channel and a frame on any other is discarded with `TC_INVALID_VCID`. With `acceptAllVcid` true, which is the `TcDeframer` and `ComCcsds` subtopology default, a correctly keyed frame is accepted on any virtual channel and the clause is not met. | `AesGcmDecryptor::decryptIn_handler` in `Svc/Ccsds/AesGcmDecryptor/AesGcmDecryptor.cpp` |
| Simplification | §4.2.2.5, §4.2.2.8, Table 6-1: algorithm, IV length, MAC length and authentication mask are managed parameters of each SA. | AES-256-GCM, a 12-octet IV, a 16-octet MAC and one mask are compile-time constants for every SA. | `Svc/Ccsds/Utils/AesGcm/AesGcmCipher.hpp`, `SdlsTcAad` in `Svc/Ccsds/Utils/SdlsAad.hpp` |
| Assumption | Annex E2 (informative): the TC baseline mode for interoperability is authentication only with AES-CMAC, a 6-octet Security Header and a 32-bit Sequence Number. | The uplink uses AES-256-GCM authenticated encryption with a 14-octet Security Header, which Table 6-1 allows. A ground segment limited to the TC baseline mode does not interoperate. | `Svc/Ccsds/Utils/AesGcm/AesGcmCipher.hpp`, `SdlsTcAad` in `Svc/Ccsds/Utils/SdlsAad.hpp` |
| Assumption | §4.2.2.6.2 f): the mask bits of the TC Segment Header shall be all ones. | The AAD assumes no Segment Header; a link using one fails authentication. | `SdlsTcAad` in `Svc/Ccsds/Utils/SdlsAad.hpp` |
| Simplification | §5.1–§5.4: the protocol applies to TM, TC, AOS and USLP frames. | Only the TC primary header layout is authenticated. | `AesGcmDecryptor::decryptIn_handler` in `Svc/Ccsds/AesGcmDecryptor/AesGcmDecryptor.cpp` |

## 7. Tests

Direct tests covering in-place decryption and its allocation context, the short-buffer shape-check rejection, both key-error paths, and the buffer return path. Authentication is exercised by tampering with the IV, ciphertext, and MAC in turn, and by presenting frames built for another VC and another SA, with a following good frame confirming the cipher context survives a rejection. The anti-replay check is exercised in its default enabled configuration, disabled, at window sizes of 1, 10 and 2^32 - 1, across the 2^96 wrap and a carry between bytes, at distances whose low 32 bits are in the window while a higher byte is not, with no reference held, and with forged, out-of-window and unkeyed frames that must not move the reference; the `IvReplayed` throttle is checked through its limit and its 60-second reset. The AAD and a known-answer frame are checked against an independently built reference rather than assumed self-consistent. Requirements are traced with `REQUIREMENT()` macros in the test main.

## See Also

- [`Svc/Ccsds/Interfaces/CcsdsSdlsDecrypt.fpp`](../../Interfaces/CcsdsSdlsDecrypt.fpp)
- [`Svc/Ccsds/Interfaces/SdlsKey.fpp`](../../Interfaces/SdlsKey.fpp)
- [`Svc/Ccsds/AesGcmEncryptor`](../../AesGcmEncryptor/docs/sdd.md)
- [`Svc/Ccsds/CcsdsSdlsDeframer`](../../CcsdsSdlsDeframer/docs/sdd.md)
- [`Svc/Ccsds/SdlsSaRouter`](../../SdlsSaRouter/docs/sdd.md)

Component Development Checklist: [published checklist](https://nasa.github.io/fprime/Svc/Ccsds/AesGcmDecryptor/checks/index.html)
