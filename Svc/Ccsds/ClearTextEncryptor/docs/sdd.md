# Svc::Ccsds::ClearTextEncryptor

> [!WARNING]
> **This component provides NO security.** It performs no authentication, no integrity
> protection, and no encryption. All data passes through unmodified. It is intended only
> for clear-mode operation (e.g. as the default encryptor in a standard subtopology) and
> for testing. Do not use it where confidentiality, integrity, or authenticity of the
> data link is required.

The `Svc::Ccsds::ClearTextEncryptor` component is a pass-through implementation of the `Svc.Ccsds.CcsdsSdlsEncrypt` interface. It is a pure pass-through in both dimensions: requests received on `encryptIn` are forwarded out `encryptOut` with the buffer and context unmodified (alongside an `SdlsStatus.SUCCESS` status), and buffer ownership returned on `encryptReturnIn` is passed upstream via `bufferReturnOut` for deallocation. No memory is allocated.

## Functionality

- Receives an SA index, iv/data buffer, and frame context on the guarded `encryptIn` port; the SA index is ignored.
- Forwards the buffer and context unmodified out `encryptOut` alongside an `SdlsStatus.SUCCESS` status.
- Passes ownership returns received on `encryptReturnIn` upstream via `bufferReturnOut` (the forwarded buffer is the incoming buffer, as no allocation occurs).

## Requirements

| Name | Description | Validation |
|------|-------------|------------|
| SVC-CCSDS-CLEARTEXT-ENCRYPTOR-001 | The ClearTextEncryptor shall accept an SA index, iv/data buffer, and frame context via the `Svc.Ccsds.CcsdsSdlsEncrypt` interface (guarded `encryptIn`). | Unit Test |
| SVC-CCSDS-CLEARTEXT-ENCRYPTOR-002 | The ClearTextEncryptor shall perform no authentication and no encryption, passing the received buffer and context unmodified out `encryptOut`. | Unit Test |
| SVC-CCSDS-CLEARTEXT-ENCRYPTOR-003 | The ClearTextEncryptor shall pass an `SdlsStatus.SUCCESS` status forward for every request. | Unit Test |
| SVC-CCSDS-CLEARTEXT-ENCRYPTOR-004 | Upon receiving ownership of a buffer back on `encryptReturnIn`, the ClearTextEncryptor shall pass it upstream via `bufferReturnOut` for deallocation. | Unit Test |
| SVC-CCSDS-CLEARTEXT-ENCRYPTOR-005 | The ClearTextEncryptor shall raise a throttled `NullCipherInUse` WARNING_HI event, carrying the SA index, for every frame it handles, so that the absence of security is visible in telemetry. | Unit Test |
| SVC-CCSDS-CLEARTEXT-ENCRYPTOR-006 | The ClearTextEncryptor shall stand in for the sending security function of the Space Data Link Security Protocol, CCSDS 355.0-B-2, as a clear mode (no cryptographic operation), subject to the deviations listed under Idiosyncrasies. | Inspection |

## External References

| Document | Identifier / Revision | Type | Governs |
|---|---|---|---|
| [Space Data Link Security Protocol](https://ccsds.org/Pubs/355x0b2.pdf) | CCSDS 355.0-B-2 (Issue 2, July 2022) | Standard | Clear mode security association (§4.2.2.4 note) and the sending interface it stands in for |

## Component Diagram

![Component Svc.Ccsds.ClearTextEncryptor](img/ClearTextEncryptor.svg)

## Port Descriptions

| Kind          | Name            | Port Type                     | Description |
|---------------|-----------------|-------------------------------|-------------|
| guarded input | encryptIn       | Svc.Ccsds.CcsdsSdlsEncryption | Receives the SA index and iv/data buffer (from `CcsdsSdlsEncrypt` interface). |
| output        | encryptOut      | Svc.Ccsds.CcsdsSdlsData       | Sends the operation status and (unmodified) data downstream. |
| sync input    | encryptReturnIn | Svc.ComDataWithContext        | Receives back ownership of buffers sent on `encryptOut`. |
| output        | bufferReturnOut | Svc.ComDataWithContext        | Returns the incoming iv/data buffer for deallocation. |
| event         | logOut          | Fw.Log                        | Emits events. |
| text event    | logTextOut      | Fw.LogText                    | Emits text events. |
| time get      | timeCaller      | Fw.Time                       | Gets time for event time tags. |

## Events

| Name | Severity | Description |
|------|----------|-------------|
| NullCipherInUse | WARNING_HI (throttle 5) | Raised for every frame handled, carrying the SA index. Its presence in telemetry means a frame was accepted or emitted with no authentication and no encryption; a deployment requiring security must replace this component and must not leave any SA mapped to it. |

## Example Uses

The following sequence diagram shows one frame passing through the component, where the client is typically `Svc.Ccsds.CcsdsSdlsFramer`:

```mermaid
sequenceDiagram
    participant F as Svc.Ccsds.CcsdsSdlsFramer
    participant E as Svc.Ccsds.ClearTextEncryptor
    participant L as Svc.EventManager
    F->>E: encryptIn (securityAssociationIndex, data, context)
    E->>L: logOut (NullCipherInUse)
    E->>F: encryptOut (SUCCESS, data, context)
    F->>E: encryptReturnIn (data, context)
    E->>F: bufferReturnOut (data, context)
```

## Idiosyncrasies

Violations, simplifications and assumptions relative to CCSDS 355.0-B-2:

| Kind | CCSDS 355.0-B-2 | Observed | Code |
|---|---|---|---|
| Simplification | §4.2.2.4: every SA shall specify one of authentication, encryption or authenticated encryption. | No cryptographic function is performed and `SUCCESS` is always reported. | `Svc/Ccsds/ClearTextEncryptor/ClearTextEncryptor.cpp:25-32` |
| Assumption | §4.2.2.4 note: a clear mode SA keeps the Security Header and Trailer field lengths constant across configurations, and is not recommended in normal operation. | No Initialization Vector or MAC field is added or removed, so the frame layout differs from an AES-GCM SA; the component is the default in `ComCcsdsSdls`. | `Svc/Ccsds/ClearTextEncryptor/ClearTextEncryptor.cpp:31`, `Svc/Subtopologies/ComCcsdsSdls/ComCcsdsSdlsConfig/ComCcsdsSdlsConfig.fpp:25` |

## See Also

- [`Svc/Ccsds/Interfaces/CcsdsSdlsEncrypt.fpp`](../../Interfaces/CcsdsSdlsEncrypt.fpp)
- [`Svc/Ccsds/ClearTextDecryptor`](../../ClearTextDecryptor/docs/sdd.md)

Component Development Checklist: [checklist.md](checklist.md)
