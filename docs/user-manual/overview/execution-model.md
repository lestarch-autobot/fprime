# Execution Model: From Clock Tick to Downlink

This page follows commands, telemetry, events, and periodic work through a running F´ system, and shows where execution
moves from one thread to another. It assumes the port and component kinds introduced in
[Core Constructs: Ports, Components, and Topologies](03-port-comp-top.md). To look up which thread runs one specific
handler, use the [Thread-Context Matrix](thread-context.md).

## The One Rule

The **input** side of a connection decides which thread runs the handler:

- **`sync` and `guarded`**: the handler runs on the caller's thread, like a function call. The caller waits until the
  handler returns.
- **`async`**: the framework serializes the arguments into a message on the receiver's queue, and the caller continues.
  The handler runs later, when the receiver dispatches that message.

Execution therefore changes thread only where a call reaches an `async` input (or another queued item, such as an
internal port or a state machine signal). Everything between two such points runs on one thread, however many
components it passes through.

```mermaid
sequenceDiagram
    participant Caller as Caller's thread
    participant Q as Receiver's queue
    participant T as Receiver's thread
    Caller->>Caller: sync or guarded call: runs the handler here
    Caller->>Q: async call: adds a message
    Note over Caller: continues immediately
    Q->>T: dispatches the message
    Note over T: runs the handler here
```

Only **active** components have a thread of their own to dispatch their queue. A **queued** component has a queue but no
thread, so one of its `sync` or `guarded` handlers must dispatch the messages, on the thread of whoever called it.
`Svc.Health` is an example: it dispatches its queue from the handler its rate group calls. A **passive** component has
neither and cannot have `async` inputs.

> [!NOTE]
> Threads can also come from outside the component kinds. For example, `Drv.TcpClient` is a passive component that
> starts its own task to read from the socket, and that task is the "caller's thread" for everything it calls.

## Queues

- **Order:** messages are dispatched highest `priority` first, and in arrival order among messages of equal priority.
  The priority is set in FPP on the `async` item and defaults to 0, so a queue with no priorities is first in, first out.
- **Depth:** the topology sets it, with `queue size` on the component instance.
- **When the queue is full:** the caller never waits. By default, the call fails an assertion. An `async` item can
  instead be declared with `drop`, to discard the message, or `hook`, to call a function that you write.

```fpp
async input port dataIn: Fw.BufferSend priority 10 drop
```

> [!NOTE]
> This is the *message* priority inside one component's queue. It is separate from the *thread* priority given to an
> active component instance in the topology, which decides which component's thread the operating system runs first.

## Periodic Work

```mermaid
flowchart LR
    CLK["Clock source<br/>(clock thread)"] -- "sync" --> RGD["RateGroupDriver<br/>(clock thread)"]
    RGD -- "async" --> RG1["ActiveRateGroup 1<br/>(own thread)"]
    RGD -- "async" --> RG2["ActiveRateGroup 2<br/>(own thread)"]
    RG1 -- "sync" --> A["Component A<br/>(rate group 1's thread)"]
    RG1 -- "async" --> B["Component B<br/>(own thread)"]
    RG2 -- "sync" --> C["Component C<br/>(rate group 2's thread)"]
```

1. A **clock source** produces the base tick. In the `Ref` deployment this is `Svc.LinuxTimer`, running on the thread
   that called `startTimer`.
2. `Svc.RateGroupDriver` is passive. It divides the tick and calls each rate group that is due.
3. Each `Svc.ActiveRateGroup` wakes on its own thread and calls its members in port order. A member with a `sync`
   `Svc.Sched` port runs to completion before the next member is called. A member with an `async` one only gets a
   message.

`Svc.PassiveRateGroup` has no thread, so its `sync` members run on the clock source's thread.

If an active rate group receives its next tick before its members return, it reports a cycle slip. Work done by `async`
members is not included in that check. See [Rate Groups and Timeliness](../design-patterns/rate-group.md) and
[Selecting Component, Port, and Command Kinds](../framework/component-and-port-selection.md#cyclic-work).

## Commands

```mermaid
flowchart LR
    DRV["Driver, deframer, and router<br/>(driver's receive thread)"] -- "async" --> D["CommandDispatcher<br/>(own thread)"]
    D -- "command kind decides" --> C["Target component"]
    C -- "response, async" --> D
```

1. The communication driver receives bytes. Frame accumulation, deframing, and routing are done by passive components in
   the standard communication subtopologies, so they run on the thread that delivers those bytes.
2. The router passes the command to `Svc.CommandDispatcher` through an `async` port. A command sequencer sends its
   commands to the same port.
3. The dispatcher looks up the opcode and calls the component that registered it.
4. The command's kind decides what happens next. A `sync` or `guarded` handler runs on the dispatcher's thread, so no
   other command is dispatched until it returns. An `async` handler runs when the target dispatches its queue.
5. The component calls `cmdResponse_out` when the command is finished. The response returns to the dispatcher through an
   `async` port, and the dispatcher reports it to the sender if the sender connected a status port.

## Telemetry

```mermaid
flowchart LR
    C["Component<br/>(writing thread)"] -- "guarded" --> DB[("TlmChan<br/>latest values")]
    RG["Rate group"] -- "async" --> T["TlmChan<br/>(own thread)"]
    DB --> T
    T -- "async" --> Q["ComQueue<br/>(own thread)"]
```

A `tlmWrite` call stores the value on the thread that made the call. Nothing is sent at that point. When a rate group
triggers the telemetry component, its own thread sends the stored values to `Svc.ComQueue`. If a channel is written
several times between two sends, only the latest value is sent.

`Svc.TlmPacketizer` can replace `Svc.TlmChan`. It also stores values on the writing thread and sends from its own.

## Events

```mermaid
flowchart LR
    C["Component<br/>(emitting thread)"] -- "sync" --> F["EventManager filters<br/>(emitting thread)"]
    F -- "internal port" --> E["EventManager<br/>(own thread)"]
    E -- "async" --> Q["ComQueue<br/>(own thread)"]
```

`Svc.EventManager` applies its filters on the thread that emitted the event, and then queues the event for its own
thread to send. Unlike telemetry, each event is queued separately rather than overwriting the previous one. Events are
dropped if that queue is full.

## Downlink

`Svc.ComQueue` holds outgoing data until the communication link reports that it is ready, and then sends one item from
its own thread. With the F´ protocol, framing and the call to the driver continue on that thread. The CCSDS
subtopology adds the active component `Svc.ComAggregator`, so transfer frames are built and sent from the aggregator's
thread instead. See [Ground Interface Architecture and Customization](../framework/ground-interface.md).

## Further Reading

- [Thread-Context Matrix](thread-context.md): which thread runs each kind of handler
- [Selecting Component, Port, and Command Kinds](../framework/component-and-port-selection.md): choosing the kinds for
  your own component
- [Rate Groups and Timeliness](../design-patterns/rate-group.md)
- [Commands, Events, Channels, and Parameters](04-cmd-evt-chn-prm.md)
- [Rate Group Scheduling](../../reference/system-functional/rate-group-scheduling.md) and
  [Command Dispatch](../../reference/system-functional/command-dispatch.md) reference pages
