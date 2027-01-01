module Svc {

  @ Outcome of a component store request
  enum ComponentStoreStatus : U8 {
    OK @< The request finished
    SUPERSEDED @< A newer store of the same record replaced this store before it was written
    NOT_FOUND @< The record was never stored
    TAG_MISMATCH @< The stored type tag differs from the requested type tag
    BUFFER_TOO_SMALL @< The load buffer is smaller than the stored record
    CORRUPT @< No valid copy of the record exists
    STORAGE_ERROR @< A storage operation failed
    INVALID_RECORD @< The record number is outside the configured range
    INVALID_BUFFER @< The buffer has a null address or zero size
    TOO_LARGE @< The store data is larger than the store accepts for one record
    BUSY @< The store could not queue the request
  }

  @ Request to store or load one record
  port ComponentStoreRequest(
    recordNumber: U16 @< Record number, unique within the requesting client
    typeTag: U32 @< Client-chosen identifier of the owning component and of the type and layout of the data, unique across the clients of one store
    ref data: Fw.Buffer @< Store: the bytes to keep. Load: the destination buffer
  )

  @ Completion of a store or load request
  port ComponentStoreDone(
    recordNumber: U16 @< Record number of the request
    status: ComponentStoreStatus @< Outcome of the request
    ref data: Fw.Buffer @< The buffer of the request. Load: size is the record size with OK, zero otherwise
  )

}
