# Drv::Udp UDP Component

## 1. Introduction

`Drv::Udp` is a passive component.

The UDP client component bridges the byte stream driver model interface to a remote UDP port to which this udp component
sends/receives bytes. It implements the callback formation (shown below) using a thread to receive data and producing
the callback port call.  Udp does not require bidirectional operation and can be used in a single direction.

For more information on the supporting UDP implementation see: Drv::UdpSocket.
For more information on the ByteStreamModelDriver see: Drv::ByteStreamDriverModel.

## 2. Requirements

| Name | Description | Validation |
|---|---|---|
| UDP-COMP-001 | The udp component shall implement the ByteStreamDriverModel  | inspection |
| UDP-COMP-002 | The udp component shall provide a read thread | unit test |
| UDP-COMP-003 | The udp component shall provide single and bidirectional communication across udp | unit test |

### 2.1. External References

| Document | Identifier / Revision | Type | Governs |
|---|---|---|---|
| None | - | - | - |

## 3. Design

The Udp component implements the design specified by the [`Drv::ByteStreamDriverModel`](../../ByteStreamDriverModel/docs/sdd.md).

### 3.1. Component Diagram

![Component Drv.Udp](img/Udp.svg)

### 3.2. Ports

| Name | Kind | Type | Description | Requirements |
|---|---|---|---|---|
| `ready` | `output` | `Drv.ByteStreamReady` | Signal that the socket is open | UDP-COMP-001 |
| `recv` | `output` | `Drv.ByteStreamData` | Deliver received datagram and receive status | UDP-COMP-001, UDP-COMP-003 |
| `send` | `guarded input` | `Drv.ByteStreamSend` | Send caller's buffer as a datagram | UDP-COMP-001, UDP-COMP-003 |
| `recvReturnIn` | `guarded input` | `Fw.BufferSend` | Take back buffers sent on `recv` | UDP-COMP-001 |
| `allocate` | `output` | `Fw.BufferGet` | Allocate a buffer for each receive | - |
| `deallocate` | `output` | `Fw.BufferSend` | Deallocate buffers returned on `recvReturnIn` | - |

`ready`, `recv`, `send` and `recvReturnIn` come from the imported `Drv.ByteStreamDriver` interface. The component has no special ports.

### 3.3. State

State is held in the member variables declared in [`UdpComponentImpl.hpp`](../UdpComponentImpl.hpp).

### 3.4. Configuration and Setup

The send and receive addresses are set with the setup functions `configureSend` and `configureRecv`:

```c++
SocketIpStatus configureSend(const char* const ipv4_address,
                             const U16 port,
                             const U32 send_timeout_seconds = SOCKET_SEND_TIMEOUT_SECONDS,
                             const U32 send_timeout_microseconds = SOCKET_SEND_TIMEOUT_MICROSECONDS);

SocketIpStatus configureRecv(const char* const ipv4_address, const U16 port, FwSizeType buffer_size = 1024);
```

### 3.5. Port Handlers

The Ports table states what each handler does.

## 4. Ground Interface

### 4.1. Commands

This component has no commands.

### 4.2. Parameters

This component has no parameters.

### 4.3. Telemetry

This component has no telemetry.

### 4.4. Events

This component has no events.

## 5. Example Uses

The diagram below shows the socket opening, one pass of the receive thread, and one send.

```mermaid
sequenceDiagram
    participant Client as Byte stream client
    participant Udp as Drv.Udp
    participant Mgr as Buffer manager
    participant Sock as Drv::UdpSocket
    Note over Udp,Sock: Socket opened
    Udp->>Client: ready
    Note over Udp,Sock: Receive thread, one pass of the read loop
    Udp->>Mgr: allocate
    Mgr-->>Udp: Fw::Buffer
    Udp->>Sock: recv
    Sock-->>Udp: SocketIpStatus and size
    Udp->>Client: recv (buffer, ByteStreamStatus)
    Client->>Udp: recvReturnIn
    Udp->>Mgr: deallocate
    Note over Client,Sock: Send, on the caller's thread
    Client->>Udp: send
    Udp->>Sock: send
    Sock-->>Udp: SocketIpStatus
    Udp-->>Client: ByteStreamStatus
```

### Usage

The Drv::UdpComponentImpl must be configured with the address(es) of the remote entity. Users can configure send and
receive independently using `configureSend` and `configureRecv`.  The sockets must also be opened to send and receive
data using the `open` call. When the component is set to automatically open, `open` is called via the first send or
receive call. Users declining to use automatic opening or who wish to control when open initially happens should call
`open` before sending or receiving.

Automatic opening is the default.  Call `setAutomaticOpen(false);` to disable this behavior.

Users desiring to receive via UDP should start the receive thread using `start`, may stop the thread using `stop` and may
wait for the thread to exit using `join`.

Since UDP support single or bidirectional communication, configuring each direction is done separately using the two
methods `configureSend` and `configureRecv`. The user must call at least one of the configure methods and may call both.

### Ephemeral Port Support

The Drv::UdpComponentImpl supports ephemeral ports for receiving data. This is done by setting the port number to 0
when calling `configureRecv`. The port number will be returned when the socket is opened.

When configured as a receiver-only the Drv::UdpComponentImpl can also be set up to send a response back to the sender and use the
response port that the sender has indicated in the UDP datagram. This is done by setting the port number to 0 when calling
`configureSend`.

```c++
Drv::UdpComponentImpl comm = Drv::UdpComponentImpl("UDP Client");

bool constructApp(bool dump, U32 port_number, char* ipv4_address) {
    ...
    comm.configureSend(ipv4_address, port_number);
    comm.configureRecv(ipv4_address, port_number);
    ...
    if (ipv4_address != nullptr && port_number != 0) {
        Os::TaskString name("ReceiveTask");
        // Needed for receiving only, remove if not configuring to receive
        comm.start(name);
    }
}

void exitTasks() {
    ...
    comm.stop();
    (void) comm.join();
}
```

## 6. Tests

Unit tests are in [`test/ut`](../test/ut).

Component Development Checklist: [checklist.md](checklist.md)
