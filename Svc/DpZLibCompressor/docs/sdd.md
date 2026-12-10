# Svc::DpZLibCompressor

`Svc::DpZLibCompressor` is a Data Product Compressor using ZLib and the DEFLATE algorithm to compress data product chunks. `Svc::DpZLibCompressor` is responsible for receiving chunks of data to compress from DpCompressProc and attempting to compress them.

## Requirements
Add requirements in the chart below
| Name | Description | Validation |
|---|---|---|
| SVC-DPZLIBCOMPRESSOR-001 | `Svc::DpZLibCompressor` shall attempt to compress incoming data chunks per the protocol defined by DpCompressProc | Unit Test
| SVC-DPZLIBCOMPRESSOR-002 | `Svc::DpZLibCompressor` shall either return `Svc::CompressionAlgorithm::UNCOMPRESSED` or `Svc::CompressionAlgorithm::ZLIB_DEFLATE` from the compressChunk input port | Unit Test

## Component Diagram

![Component Svc.DpZLibCompressor](img/DpZLibCompressor.svg)

## Port Descriptions
| Name | Description |
|---|---|
|compressChunk| Receive chunks of data to compress. See DpCompressProc for more information|
|bufferCompressionGet| Get an `Fw::Buffer`. This compression buffer is used as a temporary buffer to store the results of the compression|
|bufferCompressionReturn| Return the compression buffer |
|bufferZLibGet| Get an `Fw::Buffer`. This zlib buffer is used as a memory pool to implement malloc/free for zlib through an internal bump allocator|
|bufferZLibReturn| Return the zlib buffer |

### Ports

| Name | Kind | Type | Use case |
|---|---|---|---|
| `compressChunk` | `sync input` | `Svc.CompressChunk` | Receive a chunk to compress |
| `bufferCompressionGet` | `output` | `Fw.BufferGet` | Get the compression output buffer |
| `bufferCompressionReturn` | `output` | `Fw.BufferSend` | Return the compression output buffer |
| `bufferZLibGet` | `output` | `Fw.BufferGet` | Get the zlib memory pool buffer |
| `bufferZLibReturn` | `output` | `Fw.BufferSend` | Return the zlib memory pool buffer |
| `timeCaller` | `time get` | `Fw.Time` | Get time for events |
| `cmdRegOut` | `command reg` | `Fw.CmdReg` | Register parameter commands |
| `cmdIn` | `command recv` | `Fw.Cmd` | Receive parameter commands |
| `cmdResponseOut` | `command resp` | `Fw.CmdResponse` | Send command responses |
| `logTextOut` | `text event` | `Fw.LogText` | Send text events |
| `logOut` | `event` | `Fw.Log` | Send events |
| `prmGetOut` | `param get` | `Fw.PrmGet` | Get parameter values |
| `prmSetOut` | `param set` | `Fw.PrmSet` | Save parameter values |

## Component States

None. DpZLibCompressor is stateless between invocations

## Parameters
| Name | Description |
|---|---|
| CompressionLevel | Compression level to pass to zlib in the range [0, 9] inclusive. 0 indicates no compression and 9 indicates maximum compression at the cost of runtime |
| ZLibBufferSize | Size of the ZLib allocator buffer to request through the bufferZLibGet port |

## Events

| Name                  | Description                                                               |
|-----------------------|---------------------------------------------------------------------------|
| ZLibCompressBadBuffer | WARNING\_LO Unable to allocate a compression buffer through BufferManager |
| ZLibAllocBadBuffer    | WARNING\_LO Unable to allocate an alloc buffer through BufferManager      |
| ZLibInitError         | WARNING\_LO ZLib error during deflateInit call                            |
| ZLibDeflateError      | WARNING\_LO ZLib error during deflate call                                |
| BufferTooBigForZLib   | WARNING\_LO Buffer size exceeds zlib integer size limits                  |
| ZLibNoCompression     | DIAGNOSTIC  ZLib unable to compress buffer                                |
| ZLibCompression       | DIAGNOSTIC  ZLib compressed buffer                                        |
| ZLibMemoryUsage       | DIAGNOSTIC  ZLib maximum memory usage during compression                  |


## Usage Examples

See DpCompressProc

## Sequence Diagrams

See DpCompressProc

The following diagram shows one chunk compressed by `DpZLibCompressor`. The participants other than `dpZLibCompressor` stand for whatever a deployment connects to the named ports.

```mermaid
sequenceDiagram
    participant proc as DpCompressProc
    participant z as dpZLibCompressor
    participant cbm as Compression buffer manager
    participant zbm as ZLib buffer manager
    proc->>z: Chunk C, min_compression, write_offset [compressChunk]
    z->>cbm: Get min_compression bytes [bufferCompressionGet]
    cbm-->>z: Compression buffer
    Note over z,cbm: Size 0 ends with event ZLibCompressionBadBuffer and UNCOMPRESSED
    z->>zbm: Get ZLibBufferSize bytes [bufferZLibGet]
    zbm-->>z: ZLib buffer
    Note over z,zbm: Size 0 ends with event ZLibAllocBadBuffer, return of the compression buffer and UNCOMPRESSED
    z->>z: deflate C into compression buffer
    alt deflate output fits the compression buffer
        z->>z: event ZLibCompression [logOut]
        z->>z: event ZLibMemoryUsage [logOut]
        z->>z: Copy compression buffer into C at write_offset
    else not compressed
        opt deflate returned an error
            z->>z: event ZLibDeflateError [logOut]
        end
        z->>z: event ZLibNoCompression [logOut]
    end
    z->>cbm: Return compression buffer [bufferCompressionReturn]
    z->>zbm: Return ZLib buffer [bufferZLibReturn]
    z-->>proc: ZLIB_DEFLATE or UNCOMPRESSED
```

## Change Log
| Date | Description |
|---|---|
|04/14/2026| Initial Draft |

Component Development Checklist: [checklist.md](checklist.md)
