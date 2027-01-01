module Svc {

  @ A component store that keeps records in files through Os::File
  active component FileComponentStore {

    # ----------------------------------------------------------------------
    # Types
    # ----------------------------------------------------------------------

    @ When accepted stores are written to storage
    enum WriteMode : U8 {
      ON_REQUEST @< Each store is written when it is dispatched
      ON_SCHEDULE @< Accepted stores are held and written on the next schedIn call
    }

    @ The two copies of a record
    enum Copy : U8 {
      A
      B
    }

    @ Why a record copy was rejected
    enum CopyDefect : U8 {
      ABSENT @< The file does not exist
      OPEN @< The file could not be opened
      READ @< The file could not be read
      HEADER @< The header is short, or its magic, version, client or record number is wrong
      SIZE @< The header declares a size of zero or above the maximum, or the file size differs from it
      CRC @< The checksum does not verify
    }

    @ Storage operations reported in StorageError
    enum StorageOp : U8 {
      OPEN
      WRITE
      FLUSH
      RENAME
      REMOVE
      READ
      MKDIR @< Creation of the record directory in configure
    }

    @ Header of a record file. The file is the header, the data bytes, then a U32 CRC-32 of both
    struct RecordHeader {
      magic: U32 @< File format identifier
      version: U8 @< File format version
      client: U16 @< Client port number
      recordNumber: U16 @< Record number
      typeTag: U32 @< Type tag given with the store request
      generation: U32 @< Count of stores of this record, modulo 2^32. The valid copy ahead in serial-number order is current
      dataSize: U32 @< Number of data bytes
    }

    # ----------------------------------------------------------------------
    # General ports
    # ----------------------------------------------------------------------

    import Svc.ComponentStore

    match storeDoneOut with storeIn

    match loadDoneOut with loadIn

    match loadIn with storeIn

    @ Schedule call: in ON_SCHEDULE mode, writes the held stores
    async input port schedIn: Svc.Sched drop

    @ Ping input port
    async input port pingIn: Svc.Ping drop

    @ Ping output port
    output port pingOut: Svc.Ping

    # ----------------------------------------------------------------------
    # Special ports
    # ----------------------------------------------------------------------

    command recv port cmdIn

    command reg port cmdRegOut

    command resp port cmdResponseOut

    event port eventOut

    text event port textEventOut

    time get port timeGetOut

    telemetry port tlmOut

    # ----------------------------------------------------------------------
    # Commands
    # ----------------------------------------------------------------------

    @ Erase both copies of one record
    async command ERASE_RECORD(
      client: U16 @< Client port number: the index at which the client is connected to storeIn
      recordNumber: U16 @< Record number
    ) hook

    @ Value that ERASE_ALL must carry
    constant ERASE_ALL_KEY = 0x45524153

    @ Erase every record of every client
    async command ERASE_ALL(
      key: U32 @< Must equal ERASE_ALL_KEY
    ) hook

    # ----------------------------------------------------------------------
    # Events
    # ----------------------------------------------------------------------

    @ A load found no copy of the record
    event RecordNotFound(
      client: U16 @< Client port number
      recordNumber: U16 @< Record number
    ) severity warning low \
      format "Record {}.{} not found"

    @ One copy of a record was rejected during a load and the other copy was used
    event RecordCopyInvalid(
      client: U16 @< Client port number
      recordNumber: U16 @< Record number
      copy: Copy @< The rejected copy
      defect: CopyDefect @< Why it was rejected
    ) severity warning low \
      format "Record {}.{} copy {} rejected: {}"

    @ Both copies of a record were rejected during a load
    event RecordCorrupt(
      client: U16 @< Client port number
      recordNumber: U16 @< Record number
      defectA: CopyDefect @< Why copy A was rejected
      defectB: CopyDefect @< Why copy B was rejected
    ) severity warning high \
      format "Record {}.{} has no valid copy: A {}, B {}"

    @ A storage operation failed
    event StorageError(
      client: U16 @< Client port number
      recordNumber: U16 @< Record number
      op: StorageOp @< The operation that failed
      status: I32 @< Os::File::Status for OPEN, WRITE, FLUSH, READ. Os::FileSystem::Status for RENAME, REMOVE, MKDIR
    ) severity warning high \
      format "Record {}.{} storage operation {} failed with status {}" \
      throttle 10 every { seconds = 60 }

    @ A store request was completed with a failure status that has no other event
    event StoreRejected(
      client: U16 @< Client port number
      recordNumber: U16 @< Record number
      status: Svc.ComponentStoreStatus @< Completion status
    ) severity warning low \
      format "Store of record {}.{} completed with {}" \
      throttle 10 every { seconds = 60 }

    @ A load request was completed with a failure status that has no other event
    event LoadRejected(
      client: U16 @< Client port number
      recordNumber: U16 @< Record number
      status: Svc.ComponentStoreStatus @< Completion status
    ) severity warning low \
      format "Load of record {}.{} completed with {}" \
      throttle 10 every { seconds = 60 }

    @ ERASE_RECORD removed a record
    event RecordErased(
      client: U16 @< Client port number
      recordNumber: U16 @< Record number
    ) severity activity high \
      format "Record {}.{} erased"

    @ ERASE_RECORD named a client or record number outside the configured range
    event EraseInvalid(
      client: U16 @< Client port number
      recordNumber: U16 @< Record number
    ) severity warning low \
      format "Cannot erase record {}.{}: outside the configured range"

    @ ERASE_ALL carried a wrong key
    event EraseAllKeyInvalid(
      key: U32 @< The key received
    ) severity warning low \
      format "Erase all refused: key 0x{x} is wrong"

    @ ERASE_ALL finished
    event AllErased(
      failures: U32 @< Number of records that could not be removed
    ) severity activity high \
      format "Erase all finished, {} failures"

    # ----------------------------------------------------------------------
    # Telemetry
    # ----------------------------------------------------------------------

    @ Number of store requests completed with OK
    telemetry StoresCompleted: U32

    @ Number of load requests completed with OK
    telemetry LoadsCompleted: U32

    @ Number of requests completed with a status other than OK or SUPERSEDED
    telemetry RequestsFailed: U32

    @ Number of stores received and not yet written to storage
    telemetry StoresPending: U32

  }

}
