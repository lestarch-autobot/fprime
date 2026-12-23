# Fw::Rust: Rust Panics

## 1. Introduction

A Rust panic is the Rust counterpart of a failed `FW_ASSERT`. `Fw/Rust` raises each panic of an executable's Rust code as an F´ assertion, so that both take the same path: the registered `Fw::AssertHook`, and in a deployment with `Svc::AssertFatalAdapter` a FATAL event and the response of `Svc::FatalHandler`.

The module has two parts, which the build system adds to every [Rust archive](../../../docs/user-manual/build-system/rust.md):

- `fprime_panic`, a Rust crate that receives the panics
- `Panic.cpp`, which raises them

## 2. Requirements

| Requirement | Description | Rationale | Verification Method |
|---|---|---|---|
| FW-RUST-001 | A Rust panic shall raise an F´ assertion with the Rust source file and line. | The assert hook of the deployment then handles it as any other software error. | Unit Test |
| FW-RUST-002 | A Rust panic shall be reported with its message. | An assertion carries no text. The message often holds the values that explain the panic. | Unit Test |
| FW-RUST-003 | A thread that panicked, or for which an allocation by the Rust standard library failed, shall not continue and shall not terminate the process. Section 3.4 lists the exceptions. | A panic cannot be resumed. How the system responds is the decision of the assert hook and of `Svc::FatalHandler`. | Unit Test |
| FW-RUST-004 | Requirements 001 to 003 shall hold with and without the Rust standard library in the executable. | Embedded targets have no standard library. | Unit Test |

## 3. Design

### 3.1 Path of a panic

| Step | Without the Rust standard library | With the Rust standard library |
|---|---|---|
| 1. Rust calls | the panic handler, defined by `fprime_panic` | the panic handler of the standard library, which calls the panic hook that `fprime_panic` installed |
| 2. `fprime_panic` | formats the message into a buffer of 256 bytes on the stack | the same; the standard library formats a message with arguments on the heap first |
| 3. `fprime_rust_panic` | reports the message through `Fw::Logger`, or where the assertion is printed if no assert hook is registered, and calls `Fw::SwAssert` with the Rust file and line | the same |
| 4. The assert hook | reports the assertion: `Svc::AssertFatalAdapter` emits the FATAL event `AF_ASSERT_0` | the same |
| 5. When the hook returns | the thread waits forever in `Os::Task::delay` | the same |

An executable can hold one panic handler, and the standard library brings its own. The build system therefore selects the variant with the `std` feature of `fprime_panic`: it is on when a crate of the archive uses the standard library. The panic hook is installed during static initialization, before `main` and, on platforms with ELF executables, before every static initializer that does not ask for a priority itself.

**Failed allocations.** The Rust standard library ends the process when memory runs out. `fprime_panic` therefore defines the global allocator of an archive with the standard library: it calls the system allocator, and a failure takes steps 2 to 5 with the size in the message and a location in `fprime_panic`. A crate that handles failed allocations itself, for example with `Vec::try_reserve`, gets the assertion too.

### 3.2 The panicking thread

The thread does not return from `fprime_rust_panic`. Consequences:

- It keeps every lock it holds. If a guarded port handler panics, the component's mutex stays locked, and threads that then call a guarded port of the component wait forever.
- An active component whose thread panicked handles no more messages. Its queue fills up, so its callers fail an assertion of their own if the port asserts on a full queue. `Svc::Health` reports the missing ping responses when it monitors the component.
- A passive component panics on the thread of its caller, which may belong to the path that downlinks the event.

The system is expected to respond to the FATAL event: F´'s `Svc::FatalHandler` runs on the panicking thread, called through `Svc::EventManager`. On Linux and macOS it waits one second and terminates the process.

### 3.3 Configuration

| Setting | Effect on a Rust panic |
|---|---|
| No assert hook registered | F´'s default assert handling terminates the program. When `NDEBUG` is defined the shipped implementations return, and the thread waits instead. |
| `FW_ASSERTIONS_ALWAYS_ABORT` | F´ aborts after the hook returns, as for any assertion. |
| `FW_ASSERT_LEVEL` is `FW_NO_ASSERT` | None: the assertion is still raised. Rust has no code to continue with. |
| `FW_ASSERT_LEVEL` is `FW_FILEID_ASSERT` | The file ID is 0, because Rust sources have none. The file is logged. |
| `Os::Task` implementation without delay | The waiting thread uses the processor. |

### 3.4 Limits

In an archive with the Rust standard library, stable Rust offers no way to prevent these:

| Case | What happens |
|---|---|
| A second panic on a thread that already handles one: in Rust code that the assertion reaches, such as a Rust component that receives the FATAL event, or while the message of the first panic is formatted | The standard library aborts the process before it calls the panic hook. |
| A crate calls `std::process::abort` or `std::process::exit`, or replaces the panic hook with `std::panic::set_hook` | The crate decides. Crates must not do this. |
| An internal check of the standard library fails (`fatal runtime error`) | The standard library aborts the process. |

An archive without the standard library has none of these: a second panic raises a second assertion.

These apply to both:

- A stack overflow is a segmentation fault, as in C++. The standard library reports one only in programs with a Rust `main`.
- On macOS the order of static initializers follows the link order. A panic in one that runs before that of `Fw/Rust` ends the process if the archive holds the standard library.

## 4. Unit Tests

`test/ut/PanicTest.cpp` is built into two executables, `Fw_Rust_std_ut_exe` and `Fw_Rust_no_std_ut_exe`. Each links a small crate that panics. `PanicTester.hpp` runs such code on a thread of its own and stops that thread where it starts to wait, because a test process that exits must not have a thread that uses F´ objects.
