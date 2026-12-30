# Protocol Implementation Conformance Statement (PICS): F Prime SDLS, CCSDS 355.0-B-2

Completed from the Annex A proforma of CCSDS 355.0-B-2, as §7 of that standard requires, for the SDLS components in this repository. A project that deploys them completes the fields marked UNDETERMINED for its own target. Item numbering, naming and ordering follow the proforma (A1.2). Paths are relative to `Svc/Ccsds/` unless they start with `Svc/`.

Conventions:

- Support: `Y` implemented, `N` not implemented, `N-A` not applicable (the proforma's "–").
- Code line citations are as of the commit that added this file.
- "Partial" in a note means the feature exists but departs from the clause; the SDD row that documents the departure is cited as `<Component> sdd:<line>` (line in that component's `docs/sdd.md`).
- "UNDETERMINED" marks information that cannot be established from the repository and must be supplied by the implementer.
- The flight software is one end of each link: it is the sending end for TM and the receiving end for TC only. The proforma has no per-direction column in A7.1.1 and A7.1.2, so the TC sending items and TM receiving items are answered `N`.
- Reference clauses are copied from the proforma as printed, including where it appears to misnumber (A7.1.1/5 and A7.1.2/5 cite 3.2.2.5 and 3.3.2.5 for GVCID; the GVCID clauses are 3.2.2.6 and 3.3.2.6).

## A3 General information

### A3.2 Identification of the PICS

| Field | Entry |
|---|---|
| Date of statement (yyyy-mm-dd) | 2026-12-29 |
| PICS version | 1 |
| System Conformance Statement cross-reference | None exists in the repository |
| Other information | Completed by review of the code and SDDs |

### A3.3 Identification of the system supplier and/or test laboratory client

| Field | Entry |
|---|---|
| Organization name | UNDETERMINED (to be supplied by the deploying project) |
| Contact name | UNDETERMINED |
| Address | UNDETERMINED |
| Telephone | UNDETERMINED |
| E-mail | UNDETERMINED |
| Other information | None |

### A3.4 Identification of the implementation under test

| Field | Entry |
|---|---|
| Implementation name | F Prime SDLS: `Svc/Ccsds/AesGcmEncryptor`, `AesGcmDecryptor`, `CcsdsSdlsFramer`, `CcsdsSdlsDeframer`, `SdlsSaRouter`, `SdlsFileKeyManager`, `ClearTextEncryptor`, `ClearTextDecryptor`, `Utils` (`SdlsAad`, `SdlsIvSequence`, `AesGcm`), `Svc/Subtopologies/ComCcsdsSdls` |
| Implementation version | The F Prime revision containing this file |
| Machine name | UNDETERMINED (no target named; unit tests were run on an x86-64 Linux host) |
| Machine version | UNDETERMINED |
| Operating system name | UNDETERMINED for a target; Ubuntu Linux for the unit-test run |
| Operating system version | UNDETERMINED |
| Special configuration | Requires OpenSSL 3.x (`Utils/AesGcm/CMakeLists.txt`). The default `ComCcsdsSdls` subtopology wires `ClearTextEncryptor`/`ClearTextDecryptor` (no security); this PICS describes the configuration with `AesGcmEncryptor`/`AesGcmDecryptor` selected. |
| Other information | Flight end only: TM sending end and TC receiving end |

### A3.5 Identification of the protocol

| Field | Entry |
|---|---|
| Protocol specification / version | CCSDS 355.0-B-2, Space Data Link Security Protocol, Blue Book, Issue 2 |
| Technical corrigenda implemented | UNDETERMINED (the published 355.0-B-2 text was used; whether corrigenda exist was not checked) |
| Other amendments implemented (explain) | None |

### A3.6 Global statement of conformance

| Field | Entry |
|---|---|
| Are all mandatory features implemented? (Yes or No) | No |
| Non-conforming capabilities (explain) | A6/1: no per-SA GVCID is held; the association is the single virtual channel the deployment configures. A6/2, A7.1.1/6, A7.1.2/6: no GMAP_ID (TC Segment Headers are not supported). A7.1.1/2: no TC sending end. A7.1.2/1: no TM receiving end. A7.1.2/7: the SA is tied to the frame's Global Virtual Channel only when `TcDeframer` is configured for one virtual channel; its default accepts all. In addition, several items answered `Y` are partial: SA parameters are compile-time constants common to all SAs, the anti-replay comparison (A7.1.2/19 to /21) can be turned off and its managed value is not initialized, and the sequence number and window are held per component rather than per SA. |

## A4 Supported Space Data Link Protocols

| Item | Protocol feature | Reference | Status | Support | Note |
|---|---|---|---|---|---|
| 1 | TM Space Data Link Protocol | Reference [1] | O.1 | Y | Sending end only (`AesGcmEncryptor`, `SdlsTmAad`). |
| 2 | TC Space Data Link Protocol | Reference [2] | O.1 | Y | Receiving end only (`AesGcmDecryptor`, `SdlsTcAad`). |
| 3 | AOS Space Data Link Protocol | Reference [3] | O.1 | N | Only TM and TC header layouts are authenticated. AesGcmEncryptor sdd:165, AesGcmDecryptor sdd:168. |
| 4 | Unified Space Data Link Protocol | Reference [5] | O.1 | N | As item 3. |

O.1: support for at least one of A4/1 to A4/4 is M. Met.

## A5 Supported security services

| Item | Protocol feature | Reference | Status | Support | Note |
|---|---|---|---|---|---|
| 1 | Encryption | 4.2.2.4 | O.2 | N | No encryption-only SA type. |
| 2 | Authentication | 4.2.2.4 | O.2 | N | No authentication-only SA type (so the Annex E2 TC baseline, AES-CMAC, is not available). |
| 3 | Authenticated Encryption | 4.2.2.4 | O.2 | Y | AES-256-GCM, `Utils/AesGcm/AesGcmCipher.cpp`. `ClearText*` is a no-op "clear mode" (4.2.2.4 NOTE) with a different frame layout: ClearTextEncryptor sdd:107-108, ClearTextDecryptor sdd:107-108. |

O.2: support for at least one of A5/1 to A5/3 is M. Met.

## A6 Security association management data

| Item | Protocol feature | Reference | Status | Support | Note |
|---|---|---|---|---|---|
| 1 | GVCID | 3.4.2.2.1, 4.2.2.2.1 | M | N | The SA table maps SPI to a port only (`SdlsSaRouter/SdlsSaRouter.cpp:25-32`). Every SA is used with the one virtual channel the deployment configures: the downlink sends on the one `ComCfg` default VCID unless a deployment changes the frame context (`TmFramer` does not check it), and `TcDeframer::configure(vcId, spacecraftId, false)` accepts one (`TcDeframer/TcDeframer.cpp:85-89`); the `TcDeframer` default accepts all. SdlsSaRouter sdd:151, CcsdsSdlsFramer sdd:142. |
| 2 | GMAP_ID | 3.4.2.2.2, 4.2.2.2.1 | C.1 (M) | N | Not held. Segment Headers, the only case in which it applies to TC, are not supported: AesGcmDecryptor sdd:167. |
| 3 | SPI | 3.4.2.2.3, 4.2.2.3 | M | Y | `SdlsSaRouter/SdlsSaRouter.cpp:25-32`; sender value from the frame context or the `SA_INDEX` parameter (`CcsdsSdlsFramer/CcsdsSdlsFramer.cpp:46-52`). Partial: reserved values 0 and 65535 are not rejected. SdlsSaRouter sdd:152, CcsdsSdlsFramer sdd:143, CcsdsSdlsDeframer sdd:124. |
| 4 | SA_service_type | 3.4.2.2.4, 4.2.2.4 | M | Y | Partial: not stored per SA; fixed by the component wired behind the router port. SdlsSaRouter sdd:150. |
| 5 | SA_length_SN | 3.4.2.2.5, 4.2.2.5 c) | M | Y | Partial: fixed at 0 octets for every SA (the IV is the sequence number). AesGcmEncryptor sdd:163, AesGcmDecryptor sdd:165. |
| 6 | SA_length_IV | 3.4.2.2.6, 4.2.2.5 b) | M | Y | Partial: fixed at 12 octets, `SdlsAesGcmIvSize` in `Types/Types.fpp`. Same SDD rows as item 5. |
| 7 | SA_length_PL | 3.4.2.2.7, 4.2.2.5 d) | M | Y | Partial: fixed at 0 octets. Same SDD rows as item 5. |
| 8 | SA_length_MAC | 3.4.2.2.8, 4.2.2.5 e) | M | Y | Partial: fixed at 16 octets, `SdlsAesGcmMacSize` in `Types/Types.fpp`. Same SDD rows as item 5. |
| 9 | SA_authentication_algorithm | 3.4.2.3.1, 4.2.2.6.1 a) | C.2 (M) | Y | Partial: fixed, AES-256-GCM. Same SDD rows as item 5. |
| 10 | SA_authentication_key | 3.4.2.3.2 | C.2 (M) | Y | Requested per SA index on `keyGet` (`AesGcmEncryptor/AesGcmEncryptor.cpp:84`, `AesGcmDecryptor/AesGcmDecryptor.cpp:81`). Partial with the in-tree key source: one key for every SA and both directions. SdlsFileKeyManager sdd:104. |
| 11 | SA_authentication_mask | 3.4.2.3.3, 4.2.2.6.1 b), 4.2.2.6.2 | C.2 (M) | Y | Partial: one fixed mask per direction, `Utils/SdlsAad.hpp:26-48` (TC), `:55-77` (TM). Same SDD rows as item 5. |
| 12 | SA_sequence_number | 3.4.2.3.4, 4.2.2.6.1 c) | C.2 (M) | Y | Sender `m_nextIv`, receiver `m_lastAcceptedIv`. Partial: one value per component, not per SA; random start at the sender; no initial value at the receiver; not retained across a restart. AesGcmEncryptor sdd:162, AesGcmDecryptor sdd:161. |
| 13 | SA_sequence_window | 3.4.2.3.5, 4.2.2.6.1 d) | C.2 (M) | Y | `configureAntiReplay(enabled, window)`, enabled by default with a window of 10 (`AesGcmDecryptor/AesGcmDecryptor.cpp:38-45`). Partial: one value per component. AesGcmDecryptor sdd:161. |
| 14 | SA_encryption_algorithm | 3.4.2.4, 4.2.2.7 a) | C.3 (M) | Y | Partial: fixed, AES-256-GCM. Same SDD rows as item 5. |
| 15 | SA_encryption_key | 3.4.2.4.2 | C.3 (M) | Y | Same key as item 10 (GCM uses one key). |
| 16 | SA_initialization_vector | 3.4.2.4.3, 4.2.2.7 b) | C.4 (M) | Y | Same counter as item 12 (`m_nextIv`). Partial as item 12. |

## A7 Service primitives

| Item | Protocol feature | Reference | Sender status | Sender support | Receiver status | Receiver support | Note |
|---|---|---|---|---|---|---|---|
| 1 | ApplySecurity | 3.2.1 | M | Y | n/a | N-A | TM only: `CcsdsSdlsFramer` with `AesGcmEncryptor`. |
| 2 | ProcessSecurity | 3.3.1 | n/a | N-A | M | Y | TC only: `CcsdsSdlsDeframer` with `AesGcmDecryptor`. |

### A7.1.1 ApplySecurity (sending)

| Item | Protocol feature | Reference | Status | Support | Note |
|---|---|---|---|---|---|
| 1 | TM ApplySecurity Payload | 3.2.2.2 | C.5 (M) | Y | Partial: the function is called on the data field before the primary header exists; the authenticated header fields are rebuilt from the context. AesGcmEncryptor sdd:164. |
| 2 | TC ApplySecurity Payload | 3.2.2.3 | C.1 (M) | N | No TC sending end. AesGcmEncryptor sdd:165. |
| 3 | AOS ApplySecurity Payload | 3.2.2.4 | C.6 (n/a) | N-A | |
| 4 | USLP ApplySecurity Payload | 3.2.2.5 | C.7 (n/a) | N-A | |
| 5 | GVCID | 3.2.2.5 | M | Y | Partial: the VCID from the frame context is authenticated (`AesGcmEncryptor/AesGcmEncryptor.cpp:115`) but is not used to select the SA, and no Master Channel ID is passed. CcsdsSdlsFramer sdd:142. |
| 6 | GMAP_ID | 3.2.2.7 | C.1 (M) | N | Not passed. See A6/2. |
| 7 | AEAD algorithms' plaintext | 4.2.3.2.2.3 a) 1) | C.8 (M) | Y | `AesGcmEncryptor/AesGcmEncryptor.cpp:117-118`. |
| 8 | AEAD algorithms' AAD | 4.2.3.2.2.3 a) 2) | C.8 (M) | Y | `Utils/SdlsAad.hpp:68-73`. Octets checked against an independent computation. |
| 9 | Encrypt frame data | 4.2.3.3 a) | C.3 (M) | Y | `Utils/AesGcm/AesGcmCipher.cpp:60-65`. |
| 10 | Put length of pad in header | 4.2.3.3 b) | O | N | GCM uses no padding; Pad Length is zero octets. |
| 11 | Increment SN | 4.2.3.4 a) | C.2 (M) | Y | `AesGcmEncryptor/AesGcmEncryptor.cpp:122-124`. Partial: one counter for all SAs served by the instance; a frame dropped after encryption leaves a gap. AesGcmEncryptor sdd:162. |
| 12 | Put SN in header | 4.2.3.4 b) | C.2 (M) | Y | In the Initialization Vector field, `AesGcmEncryptor/AesGcmEncryptor.cpp:111`. |
| 13 | Get Authentication Payload data | 4.2.3.4 c) | C.2 (M) | Y | Partial: SPI written by `CcsdsSdlsFramer/CcsdsSdlsFramer.cpp:98`, IV by the encryptor. CcsdsSdlsFramer sdd:144. |
| 14 | Apply mask | 4.2.3.4 d) | C.2 (M) | Y | Partial: the masked header is constructed directly rather than by a bitwise AND over the frame; the result is the same octets. AesGcmEncryptor sdd:164. |
| 15 | Compute MAC | 4.2.3.4 e) | C.2 (M) | Y | `Utils/AesGcm/AesGcmCipher.cpp:65-71`. |
| 16 | Truncate MAC | 4.2.3.4 f) | O | N | The full 128-bit MAC is sent. |
| 17 | Put MAC in trailer | 4.2.3.4 g) | C.2 (M) | Y | `AesGcmEncryptor/AesGcmEncryptor.cpp:110`. |
| 18 | Return status to caller | 3.2.3 | M | Y | `SdlsStatus` on `encryptOut` (`AesGcmEncryptor/AesGcmEncryptor.cpp:138`, `:165`); failure event at `CcsdsSdlsFramer/CcsdsSdlsFramer.cpp:73`. |

### A7.1.2 ProcessSecurity (receiving)

| Item | Protocol feature | Reference | Status | Support | Note |
|---|---|---|---|---|---|
| 1 | TM ProcessSecurity Payload | 3.3.2.2 | C.5 (M) | N | No TM receiving end. AesGcmDecryptor sdd:168. |
| 2 | TC ProcessSecurity Payload | 3.3.2.3 | C.1 (M) | Y | Partial: the function receives the data field after `TcDeframer` has removed the primary header and FECF; the authenticated header fields are rebuilt from the context VCID. AesGcmDecryptor sdd:164, AesGcmDecryptor sdd:167. |
| 3 | AOS ProcessSecurity Payload | 3.3.2.4 | C.6 (n/a) | N-A | |
| 4 | USLP ProcessSecurity Payload | 3.3.2.5 | C.7 (n/a) | N-A | |
| 5 | GVCID | 3.3.2.5 | M | Y | Partial: the received VCID is carried in the context (`TcDeframer/TcDeframer.cpp:121`) and authenticated (`AesGcmDecryptor/AesGcmDecryptor.cpp:97`); no Master Channel ID is passed. |
| 6 | GMAP_ID | 3.3.2.7 | C.1 (M) | N | Not passed. See A6/2. |
| 7 | Discard frames with wrong SA and report exceptions | 4.2.4.3 | M | N | Partial: a frame with an unknown SPI is reported and discarded (`SdlsSaRouter/SdlsSaRouter.cpp:43-44`, `CcsdsSdlsDeframer/CcsdsSdlsDeframer.cpp:65-70`), but the SA is tied to the frame's Global Virtual Channel only by configuring `TcDeframer` for one virtual channel, which discards other frames with `TC_INVALID_VCID` (`TcDeframer/TcDeframer.cpp:85-89`); its default accepts all. AesGcmDecryptor sdd:164, CcsdsSdlsDeframer sdd:123, SdlsSaRouter sdd:151. |
| 8 | AEAD algorithms' plaintext | 4.2.4.2.3.2 a) 1) | C.8 (M) | Y | `AesGcmDecryptor/AesGcmDecryptor.cpp:89-93`. |
| 9 | AEAD algorithms' AAD | 4.2.4.2.3.2 a) 2) | C.8 (M) | Y | `Utils/SdlsAad.hpp:39-44`. Octets checked against an independent computation. |
| 10 | Get Authentication Payload data | 4.2.4.4 a) | C.2 (M) | Y | Partial: see item 2. |
| 11 | Apply mask | 4.2.4.4 a) | C.2 (M) | Y | Partial: constructed directly, same octets. AesGcmDecryptor sdd:165. |
| 12 | Compute MAC | 4.2.4.4 b) | C.2 (M) | Y | `Utils/AesGcm/AesGcmCipher.cpp:96-111`. |
| 13 | Truncate computed MAC | 4.2.4.4 c) | O | N | Full 128-bit MAC. |
| 14 | Compare to received MAC | 4.2.4.4 d) | C.2 (M) | Y | `Utils/AesGcm/AesGcmCipher.cpp:104-114`. |
| 15 | Report MAC exceptions | 4.2.4.4 e) | C.2 (M) | Y | `MAC_VERIFICATION_FAILURE` in the `DecryptionFailed` event, `CcsdsSdlsDeframer/CcsdsSdlsDeframer.cpp:65-67`. |
| 16 | Discard frames with bad MAC | 4.2.4.4 e) | C.2 (M) | Y | `CcsdsSdlsDeframer/CcsdsSdlsDeframer.cpp:64-70`. |
| 17 | Archive rejected-MAC frames | 4.2.4.4 e) | O | N | |
| 18 | Read received SN | 4.2.4.4 f) | C.2 (M) | Y | From the Initialization Vector field, `AesGcmDecryptor/AesGcmDecryptor.cpp:106-107`. |
| 19 | Compare to managed SN | 4.2.4.4 g) | C.2 (M) | Y | `AesGcmDecryptor/AesGcmDecryptor.cpp:108-109`, `Utils/SdlsIvSequence.hpp:50-71`. Partial: on by default but a project can turn it off with `configureAntiReplay(false, n)`; no managed value until the first frame is accepted. AesGcmDecryptor sdd:161, AesGcmDecryptor sdd:162. |
| 20 | Report SN exceptions | 4.2.4.4 i) | C.2 (M) | Y | `IvReplayed` event and `ANTI_REPLAY_FAILURE`, `AesGcmDecryptor/AesGcmDecryptor.cpp:112-113`. Partial as item 19. |
| 21 | Discard frames with bad SN | 4.2.4.4 i) | C.2 (M) | Y | `AesGcmDecryptor/AesGcmDecryptor.cpp:113-114`. Partial as item 19. |
| 22 | Archive rejected-SN frames | 4.2.4.4 i) | O | N | |
| 23 | Update managed SN | 4.2.4.4 j) | C.2 (M) | Y | Only after the MAC and window checks pass, `AesGcmDecryptor/AesGcmDecryptor.cpp:116-117`. |
| 24 | Remove trailer | 4.2.4.4 | C.2 (M) | Y | `AesGcmDecryptor/AesGcmDecryptor.cpp:121`. |
| 25 | Decrypt frame data | 4.2.4.5 a) | C.3 (M) | Y | `AesGcmDecryptor/AesGcmDecryptor.cpp:98`. |
| 26 | Remove header | 4.2.4.5 b) | M | Y | SPI at `CcsdsSdlsDeframer/CcsdsSdlsDeframer.cpp:47`, IV at `AesGcmDecryptor/AesGcmDecryptor.cpp:120`. |
| 27 | Return status to caller | – | M | Y | `SdlsStatus` on `decryptOut`, reported in the `DecryptionFailed` event. Partial: no padding-error code (AesGcmDecryptor sdd:163); `errorNotify` carries one value for every cause (`CcsdsSdlsDeframer/CcsdsSdlsDeframer.cpp:67`, CcsdsSdlsDeframer sdd:125). |

## A8 Protocol data units

### A8.1 Security Header

| Item | Protocol feature | Reference | Status | Support | Note |
|---|---|---|---|---|---|
| 1 | SPI | 4.1.1.1.3 a), 4.1.1.2 | M | Y | 16 bits, big-endian, `CcsdsSdlsFramer/CcsdsSdlsFramer.cpp:98`. Partial: reserved values not rejected (see A6/3). |
| 2 | IV | 4.1.1.1.3 b), 4.1.1.3 | C.4 (M) | Y | 12 octets, all transmitted. |
| 3 | SN | 4.1.1.1.3 c), 4.1.1.4 | C.2 (M) | Y | Zero octets; the IV serves as the sequence number (4.1.1.4.2 NOTE). |
| 4 | PL | 4.1.1.1.3 d), 4.1.1.5 | C.3 (M) | Y | Zero octets; no padding (4.1.1.5.3). |
| 5 | Max length | 4.1.1.1.4 | M | Y | 14 octets. |

### A8.2 Security Trailer

| Item | Protocol feature | Reference | Status | Support | Note |
|---|---|---|---|---|---|
| 1 | MAC | 4.1.2.1 | C.9 (M) | Y | 16 octets, between the data field and the FECF. |

Conditions (from the proforma): C.1 if A4/2 then M else n/a; C.2 if A5/2 or A5/3 then M else n/a; C.3 if A5/1 or A5/3 then M else n/a; C.4 if A5/1 or A5/3 then M else O; C.5 if A4/1 then M else n/a; C.6 if A4/3 then M else n/a; C.7 if A4/4 then M else n/a; C.8 if A5/3 then M else n/a; C.9 if A5/2 or A5/3 then M else O.
