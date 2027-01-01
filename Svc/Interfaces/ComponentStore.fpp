module Svc {
    @ Store for component state: asynchronous store and load requests, each finished by one completion.
    @ A client connects all four ports at one port index. That index is the client's persistent identity.
    @ An implementation declares: match storeDoneOut with storeIn, match loadDoneOut with loadIn,
    @ match loadIn with storeIn
    interface ComponentStore {
        @ Store request: ownership of the buffer passes to the store until storeDoneOut
        async input port storeIn: [ComponentStoreClientPorts] Svc.ComponentStoreRequest hook

        @ Load request: ownership of the destination buffer passes to the store until loadDoneOut
        async input port loadIn: [ComponentStoreClientPorts] Svc.ComponentStoreRequest hook

        @ Completion of a store request, returning the buffer to the client.
        @ With status BUSY it is called on the requesting thread before storeIn returns:
        @ connect it to an async input, or to a sync input safe to enter from inside the storeIn call
        output port storeDoneOut: [ComponentStoreClientPorts] Svc.ComponentStoreDone

        @ Completion of a load request, returning the filled buffer to the client.
        @ With status BUSY it is called on the requesting thread before loadIn returns:
        @ connect it to an async input, or to a sync input safe to enter from inside the loadIn call
        output port loadDoneOut: [ComponentStoreClientPorts] Svc.ComponentStoreDone
    }

    @ Client side of Svc.ComponentStore, for a component that keeps state in a store.
    @ Size the client's queue for one completion per outstanding request: a completion that finds it full asserts.
    @ After BUSY, retry on a later cycle, not from the completion handler
    interface ComponentStoreClient {
        @ Store request to the store
        output port storeOut: Svc.ComponentStoreRequest

        @ Load request to the store
        output port loadOut: Svc.ComponentStoreRequest

        @ Completion of a store request. May be called from inside the storeOut call (status BUSY)
        async input port storeDoneIn: Svc.ComponentStoreDone

        @ Completion of a load request. May be called from inside the loadOut call (status BUSY)
        async input port loadDoneIn: Svc.ComponentStoreDone
    }
}
