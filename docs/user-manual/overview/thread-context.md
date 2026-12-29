# Thread-Context Matrix: "Where Does My Code Run?"

This page is a lookup table for which thread runs each kind of handler. For how work moves through a whole system, see
the [Execution Model](execution-model.md).

## How to Read the Table

Find what your code handles and the kind declared for it in FPP. Then use the column for your component's kind.
"Not allowed" means that FPP rejects the combination.

"The dispatching thread" of a queued component is whichever thread calls the `sync` or `guarded` handler that
dispatches its queue. That is often a rate group's thread.

| What you handle | Kind | Passive component | Queued component | Active component |
|---|---|---|---|---|
| Input port | `sync` | Caller's thread | Caller's thread | Caller's thread |
| Input port | `guarded` | Caller's thread, holding the component's mutex | Same as passive | Same as passive |
| Input port | `async` | Not allowed | The dispatching thread | Component's own thread |
| Command | `sync` | Command dispatcher's thread | Command dispatcher's thread | Command dispatcher's thread |
| Command | `guarded` | Command dispatcher's thread, holding the component's mutex | Same as passive | Same as passive |
| Command | `async` | Not allowed | The dispatching thread | Component's own thread |
| Internal port | always queued | Not allowed | The dispatching thread | Component's own thread |
| State machine actions and guards | always queued | Not allowed | The dispatching thread | Component's own thread |
| `parameterUpdated` | none | Command dispatcher's thread | Command dispatcher's thread | Command dispatcher's thread |

The table shows three things that are easy to miss:

- **An active component does not run all of its code on its own thread.** Its `sync` and `guarded` handlers run on the
  caller's thread.
- **A schedule handler is an ordinary input port.** Its "caller's thread" is the rate group's thread. With a
  `Svc.PassiveRateGroup`, it is the thread that drives the rate group.
- **Setting a parameter by command is always synchronous.** The framework stores the new value and calls
  `parameterUpdated` on the command dispatcher's thread, even in an active component. Use the generated
  `paramGet_<name>` functions to read parameters, because they lock access to the value.

> [!NOTE]
> State machine rows apply to signals sent to a component's state machine instances. The *initial* transition runs
> on the thread that initializes the component. See [State Machines](../framework/state-machines.md).

## What This Means for Your Code

### Handlers on the caller's thread

- **Do not block or run for long.** The caller waits for you. In a rate group, every later member waits too, and the
  rate group may slip. In a `sync` command, no other command is dispatched until you return.
- **Expect concurrent calls.** Two callers on different threads can run the same `sync` handler at the same time.

### Handlers dispatched from the queue

- **They never overlap each other.** One message is dispatched at a time.
- **They can overlap `sync` and `guarded` handlers.** Those run on other threads, and the framework does not take the
  component's mutex for `async` handlers. If they share data, protect it yourself. For example, call `this->lock()` and
  `this->unLock()`, which use the same mutex as the `guarded` handlers.
- **They run later.** Arguments passed by value are copied into the message, but a buffer's memory is not. See
  [Memory Management](../framework/memory-management/index.md).
- **They need enough queue depth.** By default, a call to a full queue fails an assertion. See
  [Queues](execution-model.md#queues).

### Guarded handlers

- **One mutex covers the whole component.** While one `guarded` handler runs, callers of every other `guarded` handler
  on that component wait.
- **Avoid call loops.** If a `guarded` handler calls out, and that call comes back to a `guarded` input on the same
  component, the thread tries to take a mutex it already holds. It deadlocks or fails an assertion, depending on the
  platform. Two components that call each other's `guarded` ports from different threads can also deadlock.

## Examples

**A passive sensor reader in a rate group**, with a `sync` schedule port. The read delays the rest of the rate group:

```
Rate group thread: calls sensor.schedIn -> reads hardware -> returns -> calls the next member
```

**An active controller with an `async` command.** The dispatcher is free as soon as the message is queued:

```
Dispatcher thread: calls the controller -> queues a message -> returns
Controller thread: takes the message -> runs the command handler -> sends the response
```

**A `guarded` data store called from two threads:**

```
Thread A: calls getData -> takes the mutex -> reads -> releases the mutex -> returns
Thread B: calls getData -> waits for the mutex ->     takes the mutex -> reads -> releases -> returns
```

## Further Reading

- [Execution Model](execution-model.md): how work moves between threads across a system
- [Core Constructs: Ports, Components, and Topologies](03-port-comp-top.md): port and component kinds in detail
- [Selecting Component, Port, and Command Kinds](../framework/component-and-port-selection.md): choosing the kinds for
  your own component
