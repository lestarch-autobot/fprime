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
| FW-RUST-002 | A Rust panic shall be logged with its message. | An assertion carries no text. The message often holds the values that explain the panic. | Unit Test |
| FW-RUST-003 | A thread that panicked shall not run Rust code again and shall not terminate the process. | A panic cannot be resumed. How the system responds is the decision of the assert hook and of `Svc::FatalHandler`. | Unit Test |
| FW-RUST-004 | Requirements 001 to 003 shall hold with and without the Rust standard library in the executable. | Embedded targets have no standard library. | Unit Test |

## 3. Design

### 3.1 Path of a panic

| Step | Without the Rust standard library | With the Rust standard library |
|---|---|---|
| 1. Rust calls | the panic handler, defined by `fprime_panic` | the panic handler of the standard library, which calls the panic hook that `fprime_panic` installed |
| 2. `fprime_panic` | formats the message into a buffer of 256 bytes on the stack | the same; the standard library formats a message with arguments on the heap first |
| 3. `fprime_rust_panic` | logs the message through `Fw::Logger` and calls `Fw::SwAssert` with the Rust file and line | the same |
| 4. The assert hook | reports the assertion: `Svc::AssertFatalAdapter` emits the FATAL event `AF_ASSERT_0` | the same |
| 5. When the hook returns | the thread waits forever in `Os::Task::delay` | the same |

An executable can hold one panic handler, and the standard library brings its own. The build system therefore selects the variant with the `std` feature of `fprime_panic`: it is on when a crate of the archive uses the standard library. The panic hook is installed during static initialization, before `main`.

### 3.2 The panicking thread

The thread does not return from `fprime_rust_panic`. Consequences:

- It keeps every lock it holds. If a guarded port handler panics, the component's mutex stays locked, and threads that then call a guarded port of the component wait forever.
- An active component whose thread panicked handles no more messages. Its queue fills up, and `Svc::Health` reports the missing ping responses when it monitors the component.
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

The Rust standard library ends the process itself, without a panic, in these cases:

- a panic while the same thread handles a panic, for example in a Rust component that the FATAL event reaches
- failure to allocate memory
- a stack overflow it detects

An archive without the standard library has none of these: a second panic raises a second assertion, and code that does not use the `alloc` crate does not allocate.

A panic in a static initializer that runs before that of `Fw/Rust` ends the process if the archive holds the standard library, because the hook is not installed yet.

## 4. Unit Tests

`test/ut/PanicTest.cpp` is built into two executables, `Fw_Rust_std_ut_exe` and `Fw_Rust_no_std_ut_exe`. Each links a small crate that panics.
