# Svc::Ccsds::SdlsFileKeyManager

The `Svc::Ccsds::SdlsFileKeyManager` component supplies SDLS keys read from a file via the `Svc.Ccsds.SdlsKeyInterface` interface. It holds a single key file, so it serves the same key for every security association; a deployment needing per-SA key material requires a key manager that selects on the requested SA index. The key file path and the key length to read are set at runtime through a `configure()` call, since these vary across instances of the component. Each key request opens the file, reads exactly the configured number of bytes into the caller-provided `SdlsKeyBuffer`, closes the file, and returns `SdlsStatus.SUCCESS`. Any file error results in an `SdlsStatus.KEY_ERROR` return.

## Functionality

- `configure(path, keySize)` must be called during topology setup. It asserts that `keySize` is in `(0, MAX_SDLS_KEY_SIZE]`, where `MAX_SDLS_KEY_SIZE` is defined in the `SdlsKeyConfig` configuration module.
- Key requests arrive on the guarded `keyGet` port carrying the requesting security association index and a reference to an on-stack `SdlsKeyBuffer` (`Fw::LinearBufferTemplate<MAX_SDLS_KEY_SIZE>`). The SA index does not select among keys here, since the component holds only one.
- On each request the component opens the key file, reads exactly `keySize` bytes into the buffer, and returns `SUCCESS`. The file is opened and closed per request, so the key file may be replaced at runtime and no file handle is held open.
- On any file error — open error, read error, or short read — the component zeroizes the key buffer contents, returns `KEY_ERROR` with the buffer length reset to zero, and emits the `KeyReadFailed` WARNING_HI event carrying the OS status and byte counts.
- A key request before `configure()` has been called asserts (fail early).

## Requirements

| Name | Description | Validation |
|------|-------------|------------|
| SVC-CCSDS-SDLS-FILE-KEY-MANAGER-001 | The SdlsFileKeyManager shall accept key requests via the `Svc.Ccsds.SdlsKeyInterface` interface (guarded `keyGet`), filling the provided `SdlsKeyBuffer`. | Unit Test |
| SVC-CCSDS-SDLS-FILE-KEY-MANAGER-002 | Upon a key request, the SdlsFileKeyManager shall read exactly the configured key length from the configured file into the provided buffer and return `SdlsStatus.SUCCESS`. | Unit Test |
| SVC-CCSDS-SDLS-FILE-KEY-MANAGER-003 | The SdlsFileKeyManager shall return `SdlsStatus.KEY_ERROR` and emit a WARNING_HI event on any file error (open error, read error, or short read). | Unit Test |
| SVC-CCSDS-SDLS-FILE-KEY-MANAGER-004 | The key file path and key length shall be supplied at runtime via `configure()`; the key length shall be in `(0, MAX_SDLS_KEY_SIZE]`. A key request before configuration shall assert. | Unit Test |
| SVC-CCSDS-SDLS-FILE-KEY-MANAGER-005 | The SdlsFileKeyManager shall supply the cryptographic key associated with a security association of the Space Data Link Security Protocol, CCSDS 355.0-B-2, subject to the deviations listed under Idiosyncrasies. | Inspection |

## External References

| Document | Identifier / Revision | Type | Governs |
|---|---|---|---|
| [Space Data Link Security Protocol](https://ccsds.org/Pubs/355x0b2.pdf) | CCSDS 355.0-B-2 (Issue 2, July 2022) | Standard | Association of a security association with its cryptographic key (§4.2.2.1 b) |

## Component Diagram

![Component Svc.Ccsds.SdlsFileKeyManager](img/SdlsFileKeyManager.svg)

## Port Descriptions

| Kind          | Name   | Port Type          | Description |
|---------------|--------|--------------------|-------------|
| guarded input | keyGet | Svc.Ccsds.SdlsKey  | Receives a key request for a security association: fills the provided `SdlsKeyBuffer` with the key and returns the operation status. |
| text event | logTextOut | Fw.LogText | Emits text events |
| event | logOut | Fw.Log | Emits events |
| time get | timeCaller | Fw.Time | Gets time for event timestamps |

## Events

| Name | Severity | Description |
|------|----------|-------------|
| KeyReadFailed | WARNING_HI | The key file could not be read (open error, read error, or short read); carries the OS status and bytes read/expected. |

## Example Uses

```mermaid
sequenceDiagram
    participant Client as Key client
    participant Mgr as SdlsFileKeyManager
    participant File as Key file
    Client->>Mgr: keyGet
    Mgr->>File: open
    alt open fails
        Note over Mgr: event KeyReadFailed
        Mgr-->>Client: SdlsStatus.KEY_ERROR
    else open succeeds
        Mgr->>File: read keySize bytes
        alt read error or short read
            Note over Mgr: event KeyReadFailed
            Mgr-->>Client: SdlsStatus.KEY_ERROR
        else keySize bytes read
            Mgr-->>Client: SdlsStatus.SUCCESS
        end
    end
```

## Idiosyncrasies

Violations, simplifications and assumptions relative to CCSDS 355.0-B-2:

| Kind | CCSDS 355.0-B-2 | Observed | Code |
|---|---|---|---|
| Simplification | §4.2.2.1 b), Table 6-1: each SA is associated with its own authentication and encryption key(s). | One key file serves every SA index and both link directions. | `Svc/Ccsds/SdlsFileKeyManager/SdlsFileKeyManager.cpp:41-47` |
| Simplification | §3.4.3, §1.8 [6]: key management over the link is specified by the SDLS Extended Procedures, CCSDS 355.1-B-1. | Not implemented; the key changes only when the file is replaced. | `Svc/Ccsds/SdlsFileKeyManager/SdlsFileKeyManager.cpp:45-57` |

## See Also

- [`Svc/Ccsds/Interfaces/SdlsKey.fpp`](../../Interfaces/SdlsKey.fpp)
- [`Svc/Ccsds/Types/SdlsKeyBuffer.hpp`](../../Types/SdlsKeyBuffer.hpp)

Component Development Checklist: [checklist.md](checklist.md)
