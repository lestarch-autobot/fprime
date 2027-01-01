# Svc FPP Interfaces

The Svc interfaces are a set of `.fpp` files that define FPP interfaces for components to implement. An FPP interface is an FPP file that defines a set of ports. A component that implements an FPP interface must implement handlers for the input ports and has access to the output ports of the interface.

## Svc.Com

The `Svc.Com` interface is an interface for implementing the [Communications Adapter Interface](../../../docs/reference/communication-adapter-interface.md). Components implementing this interface must follow the [Communication Adapter Protocol](../../../docs/reference/communication-adapter-interface.md#communication-adapter-protocol), which defines when `Fw::Success::SUCCESS` and `Fw::Success::FAILURE` may be emitted via `comStatusOut`. [`Svc::ComStub`](../../ComStub/docs/sdd.md) implements this interface and uses a ByteStream driver to send and receive data on a TCP/UDP/UART link, and is often used in development and early testing.

## Svc.Deframer

The `Svc.Deframer` interface is an interface for implementing a Deframer component. This interface allows a component to be dropped in the common F´ Uplink stack and implement deframing for a specific communications protocol. The [`Svc::FprimeDeframer`](../../FprimeDeframer/docs/sdd.md) component implements this interface for the [F´ communications protocol](../../FprimeProtocol/docs/sdd.md).

## Svc.Framer

The `Svc.Framer` interface is an interface for implementing the Framer component. This interface allows a component to be dropped in the common F´ Downlink stack and implement framing for a specific communications protocol. The [`Svc::FprimeFramer`](../../FprimeFramer/docs/sdd.md) component implements this interface for the [F´ communications protocol](../../FprimeProtocol/docs/sdd.md).

## Svc.Router

The `Svc.Router` interface is an interface for implementing a Router component. This interface allows a component to be dropped in the common F´ Uplink stack and implement routing for a project. The [`Svc::FprimeRouter`](../../FprimeRouter/docs/sdd.md) component implements this interface routing the common F´ packets, as well as passing unknown packets down to another component for further processing.

## Svc.FrameAccumulator

The `Svc.FrameAccumulator` interface is an interface for implementing a Frame Accumulator component. This allows a component to be dropped in the common F´ Uplink stack and implement frame accumulation, using any desirable algorithm. The [`Svc::FrameAccumulator`](../../FrameAccumulator/docs/sdd.md) component implements this interface by storing the data in a circular buffer and using a `Svc::FrameDetector` to detect frames in the buffer.

## Svc.Time

The `Svc.Time` interface is an interface for implementing a Time provider. A time provider must provide a way for other components to get the current time. The [`Svc::PosixTime`](../../PosixTime/docs/sdd.md) component implements this interface, using common Posix functions to retrieve the current time.

## Svc.BufferAllocation

The `Svc.BufferAllocation` interface is an interface for components that allocate and deallocate buffers. It provides an `allocate` output port (`Fw.BufferGet`) for requesting buffers from a buffer manager and a `deallocate` output port (`Fw.BufferSend`) for returning them.

## Svc.ComponentStore

The `Svc.ComponentStore` interface is an interface for implementing a store of component state. A client sends a store or load request (`Svc.ComponentStoreRequest`) carrying a record number, a type tag and an `Fw.Buffer`, and receives exactly one completion (`Svc.ComponentStoreDone`) that carries a status and returns the buffer; the store owns the buffer between the two calls. A client connects all four ports at one port index, which is its persistent identity in the store. A completion with status `BUSY` is called on the requesting thread before the request call returns. The [`Svc::FileComponentStore`](../../FileComponentStore/docs/sdd.md) component implements this interface with files through `Os::File`.

## Svc.ComponentStoreClient

The `Svc.ComponentStoreClient` interface is the client side of `Svc.ComponentStore`: request outputs `storeOut` and `loadOut`, and async completion inputs `storeDoneIn` and `loadDoneIn`.
