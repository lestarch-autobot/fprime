# Drv::TcpClient TCP Client Component

## 1. Introduction

`Drv::TcpClient` is a passive component.

The TCP client component bridges the byte stream driver model interface to a remote TCP server to which this tcp client
connects and sends/receives bytes. It implements the callback formation (shown below) using a thread to receive data
and producing the callback port call.

For more information on the supporting TCP implementation see: Drv::TcpClientSocket.
For more information on the ByteStreamModelDriver see: [`Drv::ByteStreamDriverModel`](../../ByteStreamDriverModel/docs/sdd.md).

## 2. Requirements

| Name | Description | Validation |
|---|---|---|
| TCP-CLIENT-COMP-001 | The tcp client component shall implement the ByteStreamDriverModel  | inspection |
| TCP-CLIENT-COMP-002 | The tcp client component shall provide a read thread | unit test |
| TCP-CLIENT-COMP-003 | The tcp client component shall provide bidirectional communication with a tcp server | unit test |

### 2.1. External References

| Document | Identifier / Revision | Type | Governs |
|---|---|---|---|
| None | - | - | - |

## 3. Design

The TcpClient component implements the design specified by the [`Drv::ByteStreamDriverModel`](../../ByteStreamDriverModel/docs/sdd.md).

### 3.1. Component Diagram

![Component Drv.TcpClient](img/TcpClient.svg)

Special ports: none.

### 3.2. Ports

| Name | Kind | Type | Description | Requirements |
|---|---|---|---|---|
| `ready` | `output` | `Drv.ByteStreamReady` | Signal that the socket has connected | TCP-CLIENT-COMP-001 |
| `recv` | `output` | `Drv.ByteStreamData` | Deliver received bytes with receive status | TCP-CLIENT-COMP-001, TCP-CLIENT-COMP-003 |
| `send` | `guarded input` | `Drv.ByteStreamSend` | Send bytes to the TCP server | TCP-CLIENT-COMP-001, TCP-CLIENT-COMP-003 |
| `recvReturnIn` | `guarded input` | `Fw.BufferSend` | Take back buffers sent on `recv` | TCP-CLIENT-COMP-001 |
| `allocate` | `output` | `Fw.BufferGet` | Allocate the buffer for received data | - |
| `deallocate` | `output` | `Fw.BufferSend` | Free buffers returned on `recvReturnIn` | - |

### 3.3. State

State is held in the member variables declared in [`TcpClientComponentImpl.hpp`](../TcpClientComponentImpl.hpp).

### 3.4. Configuration and Setup

The remote address is set with the setup function `configure`:

```c++
SocketIpStatus configure(const char* const ipv4_address,
                         const U16 port,
                         const U32 send_timeout_seconds = SOCKET_SEND_TIMEOUT_SECONDS,
                         const U32 send_timeout_microseconds = SOCKET_SEND_TIMEOUT_MICROSECONDS,
                         FwSizeType buffer_size = 1024);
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

The receive thread opens the socket and delivers received data; the client sends data on its own thread.

```mermaid
sequenceDiagram
    participant Client as Client component
    participant TcpClient
    participant Alloc as Buffer allocator
    participant Server as TCP server
    Note over TcpClient: receive thread opens the socket
    opt ready port connected
        TcpClient->>Client: ready()
    end
    loop while the receive thread runs
        TcpClient->>Alloc: allocate(size)
        Alloc-->>TcpClient: buffer
        Server-->>TcpClient: bytes (socket recv)
        TcpClient->>Client: recv(buffer, status)
        Client->>TcpClient: recvReturnIn(buffer)
        TcpClient->>Alloc: deallocate(buffer)
    end
    Client->>TcpClient: send(buffer)
    TcpClient->>Server: bytes (socket send)
    TcpClient-->>Client: ByteStreamStatus
```

### Usage

The Drv::TcpClientComponentImpl must be configured with the address of the remote connection using the `configure` method.
The sockets must also be opened to send and receive data using `open`. When the component is set to automatically open,
`open` is called via the first send or receive. Users declining to use automatic opening or who wish to control when open
initially happens should call `open` before any send or receive. 

Automatic opening is the default.  Call `setAutomaticOpen(false);` to disable this behavior.

Users desiring to receive via TCP should start the receive thread using `start`, may stop the thread using `stop` and may
wait for the thread to exit using `join`.

```c++
Drv::TcpClientComponentImpl comm = Drv::TcpClientComponentImpl("TCP Client");

bool constructApp(bool dump, U32 port_number, char* ipv4_address) {
    ...
    comm.configure(ipv4_address, port_number);
    ...
    if (ipv4_address != nullptr && port_number != 0) {
        Os::TaskString name("ReceiveTask");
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
