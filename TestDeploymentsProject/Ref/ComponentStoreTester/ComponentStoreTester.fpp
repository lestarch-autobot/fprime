module Ref {

  @ Test component: two clients of a Svc.ComponentStore, driven by command. Every completion is reported in an event
  active component ComponentStoreTester {

    @ Number of clients: port index n of the four store ports is client n
    constant NUM_CLIENTS = 2

    @ Size in bytes of each request buffer: one byte more than the largest record of Svc.FileComponentStore
    constant BUFFER_SIZE = FileComponentStoreMaxRecordSize + 1

    # ----------------------------------------------------------------------
    # General ports: the ports of Svc.ComponentStoreClient, one set per client
    # ----------------------------------------------------------------------

    @ Store request to the store
    output port storeOut: [NUM_CLIENTS] Svc.ComponentStoreRequest

    @ Load request to the store
    output port loadOut: [NUM_CLIENTS] Svc.ComponentStoreRequest

    @ Completion of a store request
    async input port storeDoneIn: [NUM_CLIENTS] Svc.ComponentStoreDone

    @ Completion of a load request
    async input port loadDoneIn: [NUM_CLIENTS] Svc.ComponentStoreDone

    # ----------------------------------------------------------------------
    # Commands. OK means the request was sent: its outcome is reported by event only
    # ----------------------------------------------------------------------

    @ Store the data pattern of a seed
    async command STORE(
      client: U16 @< Client
      recordNumber: U16 @< Record number
      typeTag: U32 @< Type tag
      $size: FwSizeType @< Number of bytes to store
      seed: U32 @< Seed of the data pattern
    )

    @ Load a record and compare it with the data pattern of a seed
    async command LOAD(
      client: U16 @< Client
      recordNumber: U16 @< Record number
      typeTag: U32 @< Type tag
      capacity: FwSizeType @< Size of the load buffer
      seed: U32 @< Seed of the expected data pattern
    )

    @ Send a store of seedA, a store of seedB and a load expecting seedB, back to back
    async command STORE_STORE_LOAD(
      client: U16 @< Client
      recordNumber: U16 @< Record number
      typeTag: U32 @< Type tag
      $size: FwSizeType @< Number of bytes to store, and size of the load buffer
      seedA: U32 @< Seed of the first store
      seedB: U32 @< Seed of the second store and of the load
    )

    @ Send stores alternating seedA and seedB from two buffers, each as soon as its buffer is returned. A status other
    @ than OK or SUPERSEDED ends the sequence
    async command STORE_ALTERNATE(
      client: U16 @< Client
      recordNumber: U16 @< Record number
      typeTag: U32 @< Type tag
      $size: FwSizeType @< Number of bytes to store
      seedA: U32 @< Seed of the first store
      seedB: U32 @< Seed of the second store
      stores: U32 @< Number of stores to send, at least 2
    )

    @ Load a record and compare it with the data patterns of two seeds
    async command LOAD_EITHER(
      client: U16 @< Client
      recordNumber: U16 @< Record number
      typeTag: U32 @< Type tag
      capacity: FwSizeType @< Size of the load buffer
      seedA: U32 @< Seed of one expected data pattern
      seedB: U32 @< Seed of the other expected data pattern
    )

    # ----------------------------------------------------------------------
    # Events
    # ----------------------------------------------------------------------

    @ The task of this component started. Emitted once per start of the image, by no command
    event Started severity activity high format "Component store tester started"

    @ A store request completed
    event StoreDone(
      client: U16 @< Client
      recordNumber: U16 @< Record number
      status: Svc.ComponentStoreStatus @< Status of the completion
      seed: U32 @< Seed of the data stored
    ) severity activity high format "Store done client {} record {}: {} seed 0x{x}"

    @ A load request of LOAD or STORE_STORE_LOAD completed
    event LoadDone(
      client: U16 @< Client
      recordNumber: U16 @< Record number
      status: Svc.ComponentStoreStatus @< Status of the completion
      $size: FwSizeType @< Size of the returned buffer
      seed: U32 @< Seed of the expected data pattern
      mismatches: FwSizeType @< Number of returned bytes that differ from the pattern
    ) severity activity high format "Load done client {} record {}: {} size {} seed 0x{x} mismatches {}"

    @ A load request of LOAD_EITHER completed
    event LoadEitherDone(
      client: U16 @< Client
      recordNumber: U16 @< Record number
      status: Svc.ComponentStoreStatus @< Status of the completion
      $size: FwSizeType @< Size of the returned buffer
      seed: U32 @< Seed of the pattern with fewer mismatches
      mismatches: FwSizeType @< Number of returned bytes that differ from that pattern
    ) severity activity high format "Load either done client {} record {}: {} size {} seed 0x{x} mismatches {}"

    @ The last store of STORE_ALTERNATE completed
    event StoreAlternateDone(
      client: U16 @< Client
      recordNumber: U16 @< Record number
      status: Svc.ComponentStoreStatus @< OK, or the first status that was neither OK nor SUPERSEDED
      stores: U32 @< Number of stores completed
    ) severity activity high format "Store alternate done client {} record {}: {} after {} stores"

    @ A completion matches no outstanding request: wrong client or record, buffer address or capacity, a stored buffer
    @ with another size, or a second completion of one request
    event UnexpectedCompletion(
      client: U16 @< Client the completion arrived on
      recordNumber: U16 @< Record number of the completion
      status: Svc.ComponentStoreStatus @< Status of the completion
    ) severity warning high format "Unexpected completion client {} record {}: {}"

    # ----------------------------------------------------------------------
    # Special ports
    # ----------------------------------------------------------------------

    time get port timeCaller
    command reg port cmdRegOut
    command recv port cmdIn
    command resp port cmdResponseOut
    text event port logTextOut
    event port logOut
  }
}
