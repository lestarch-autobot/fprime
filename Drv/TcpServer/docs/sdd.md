# Drv::TcpServer Tcp Server Component

## 1. Introduction

`Drv::TcpServer` is a passive component.

The TCP server component bridges the byte stream driver model interface to a remote TCP client to which this tcp server
connects and sends/receives bytes. It implements the callback formation (shown below) using a thread to receive data
and producing the callback port call. Since it is a server, it must startup and listen for client connections. Designed
for single client communication, it does not permit a queue of connecting clients.

For more information on the supporting TCP implementation see: [Drv::TcpServerSocket](../../Ip/docs/sdd.md#drvtcpserversocket-class).
For more information on the ByteStreamModelDriver see: [Drv::ByteStreamDriverModel](../../ByteStreamDriverModel/docs/sdd.md).

## 2. Requirements

| Name | Description | Validation |
|---|---|---|
| TCP-SERVER-COMP-001 | The tcp server component shall implement the ByteStreamDriverModel  | inspection |
| TCP-SERVER-COMP-002 | The tcp server component shall provide a read thread | unit test |
| TCP-SERVER-COMP-003 | The tcp server component shall provide bidirectional communication with a tcp client | unit test |

### 2.1. External References

| Document | Identifier / Revision | Type | Governs |
|---|---|---|---|
| None | - | - | - |

## 3. Design

The TcpServer component implements the design specified by the [`Drv::ByteStreamDriverModel`](../../ByteStreamDriverModel/docs/sdd.md).

### 3.1. Component Diagram

![Component Drv.TcpServer](img/TcpServer.svg)

### 3.2. Ports

| Name | Kind | Type | Description | Requirements |
|---|---|---|---|---|
| `ready` | `output` | `Drv.ByteStreamReady` | Signal that the client connection is open | TCP-SERVER-COMP-001 |
| `recv` | `output` | `Drv.ByteStreamData` | Deliver received bytes and receive status | TCP-SERVER-COMP-001, TCP-SERVER-COMP-003 |
| `send` | `guarded input` | `Drv.ByteStreamSend` | Send bytes to the connected TCP client | TCP-SERVER-COMP-001, TCP-SERVER-COMP-003 |
| `recvReturnIn` | `guarded input` | `Fw.BufferSend` | Take back buffers sent on `recv` | TCP-SERVER-COMP-001 |
| `allocate` | `output` | `Fw.BufferGet` | Allocate the buffer for received data | - |
| `deallocate` | `output` | `Fw.BufferSend` | Deallocate buffers returned on `recvReturnIn` | - |

### 3.3. State

State is held in the member variables declared in [`TcpServerComponentImpl.hpp`](../TcpServerComponentImpl.hpp).

### 3.4. Configuration and Setup

The listening address is set with the setup function `configure`:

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

### Usage

The Drv::TcpServer must be configured with the address of the remote connection using the `configure` method.
The `configure` method will also start the TCP server listening for remote connections. However, clients will not be accepted
until the connection is opened. Sockets are opened using `open`. When the component is set to automatically open,
`open` is called done via the first send or receive. Users declining to use automatic opening or who wish to control when
open initially happens should call `open` before any send or receive.  

Automatic opening is the default.  Call `setAutomaticOpen(false);` to disable this behavior.

Users desiring to receive via TCP should start the receive thread using `start`, may stop the thread using `stop` and may
wait for the thread to exit using `join`.

The Drv::TcpServerComponentImpl must be configured with the address of the remote connection, and the socket must be
open to begin. When the user calls `configure` the listening port of the TCP server is automatically connected and begins
listening for incoming connections.

When configured to automatically connect as is the default, the single queued client will be accepted on the first send
data call, or when the receive thread is started. Usually, the user runs the Drv::TcpServerComponentImpl's read thread
with automatic connection enabled, which will automatically accept the client connection.

`configure` must be called before any data is sent or received. `start` must be called for the component to receive data.


Users should call `stop` to stop the receive task and `join` to wait for it to exit.

Users turning off automatic connection must call `open` to open the connection.

```c++
Drv::TcpServerComponentImpl comm = Drv::TcpServerComponentImpl("TCP Server");

bool constructApp(bool dump, U32 port_number, char* ipv4_address) {
    ... configure 
    comm.configure(ipv4_address, port_number);
    ...
    Os::TaskString name("ReceiveTask");
    comm.start(name);
}

void exitTasks() {
    ...
    comm.stop();
    (void) comm.join();
}
```

The sequence below shows the read task receiving data and a client sending data.

```mermaid
sequenceDiagram
    participant Client as Byte stream client
    participant TcpServer
    participant Mgr as Buffer manager
    participant Remote as TCP client
    Note over TcpServer: configure() listens, start() starts the read task
    Remote->>TcpServer: connect
    opt ready port connected
        TcpServer->>Client: ready
    end
    loop read task, while running
        TcpServer->>Mgr: allocate (size)
        Mgr-->>TcpServer: Fw::Buffer
        Remote->>TcpServer: bytes
        Note over TcpServer: status is OP_OK, RECV_NO_DATA or OTHER_ERROR
        TcpServer->>Client: recv (buffer, status)
        Client->>TcpServer: recvReturnIn (buffer)
        TcpServer->>Mgr: deallocate (buffer)
    end
    Client->>TcpServer: send (buffer)
    TcpServer->>Remote: bytes
    TcpServer-->>Client: OP_OK, SEND_RETRY or OTHER_ERROR
```

## 6. Tests

Unit tests are in [`test/ut`](../test/ut).

Component Development Checklist: [checklist.md](checklist.md)
