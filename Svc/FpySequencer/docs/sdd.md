# Svc::FpySequencer

**The FpySequencer is currently in development. Use at own risk**

The FpySequencer loads, validates and runs up to one Fpy sequence at a time.

The FpySequencer is primarily composed of a state machine and a runtime environment. The state machine controls the loading, validation, starting and stopping of the sequence, and the actual execution takes place in a sectioned-off runtime.

The FpySequencer runs files compiled by `fprime-fpyc` (in the `fprime-gds` package). See the compiler documentation for the details of the Fpy language.

> [!CAUTION]
> The FpySequencer depends on `float` and `double` conforming to IEEE-754 standard on the target system. Users should ensure `SKIP_FLOAT_IEEE_754_COMPLIANCE` is defined as `0` to guarantee compliance.

> [!CAUTION]
> The FpySequencer depends on a 2's complement representation of integers.

## Requirements

| **ID**      | **Requirement**                                                                                                                                   | **Verification**                |
| ----------- | ------------------------------------------------------------------------------------------------------------------------------------------------- | ------------------------------- |
| FPY-SEQ-001 | The sequencer shall support branching on conditionals.                                                                                            | Unit Test                       |
| FPY-SEQ-002 | The sequencer shall support arithmetic and logical operations on 64bit signed, unsigned, and floating point numbers.                              | Unit Test                       |
| FPY-SEQ-003 | The sequencer shall support accessing telemetry.                                                                                                  | Unit Test                       |
| FPY-SEQ-004 | The sequencer shall support accessing the parameter database.                                                                                     | Unit Test                       |
| FPY-SEQ-005 | The sequencer shall support calling subroutines with arguments and a single return value.                                                         | Unit Test                       |
| FPY-SEQ-006 | The sequencer shall support scoped variables.                                                                                                     | Unit Test                       |
| FPY-SEQ-007 | The sequencer shall support executing directives at relative times.                                                                               | Unit Test                       | 
| FPY-SEQ-008 | The sequencer shall support executing directives at absolute times.                                                                               | Unit Test                       | 
| FPY-SEQ-009 | The sequencer shall support sequence-local variables.                                                                                             | Unit Test                       |
| FPY-SEQ-010 | The sequencer shall support dispatching commands with dynamic and constant arguments.                                                             | Unit Test                       |
| FPY-SEQ-011 | The sequencer shall support running sequences with arguments.                                                                                     | Unit Test                       |
| FPY-SEQ-012 | The sequencer shall read a binary-encoded sequence file of the format produced by the `fprime-fpyc` compiler (in the `fprime-gds` package)                                                        | Unit Test                       |
| FPY-SEQ-013 | The sequencer shall support sending commands for dispatch.                                                                                        | Unit Test                       |
| FPY-SEQ-014 | The sequencer shall support parameterized sequences.                                                                                              | Unit Test                       |
| FPY-SEQ-015 | The sequencer shall support conversions between F Prime signed, unsigned, and floating-point primitive types and their equivalent 64-bit types.   | Unit Test                       |
| FPY-SEQ-016 | The sequencer shall support exiting the sequence execution with a specified exit code.                                                            | Unit Test                       |
| FPY-SEQ-017 | The sequencer shall support looping constructs.                                                                                                   | Unit Test                       |
| FPY-SEQ-018 | The sequencer shall support NO OP functionality.                                                                                                  | Unit Test                       |
| FPY-SEQ-019 | The sequencer shall support working with complex modeled data structures (Arrays, Serializables).                                                 | Unit Test                       |
| FPY-SEQ-021 | The sequencer shall support the directives described in the [Directives](#directives) section.                                                    | Unit Test                       |

## Design

### Component Diagram

![Component Svc.FpySequencer](img/FpySequencer.svg)

Special ports: `timeCaller` (time get), `cmdRegOut` (command registration), `cmdIn` (command receive), `cmdResponseOut` (command response), `logTextOut` (text event), `logOut` (event), `tlmOut` (telemetry), `prmGet` (parameter get), `prmSet` (parameter set).

### Ports

| Name | Kind | Type | Use case |
|---|---|---|---|
| `cmdOut` | output | `Fw.Com` | Send sequence commands for dispatch |
| `cmdResponseIn` | async input (priority 5, assert) | `Fw.CmdResponse` | Receive responses to sequence commands |
| `pingIn` | async input (priority 10, drop) | `Svc.Ping` | Receive health ping |
| `pingOut` | output | `Svc.Ping` | Answer health ping |
| `checkTimers` | sync input | `Svc.Sched` | Trigger wake-up and timeout checks |
| `checkTimersInternal` | internal (priority 4, assert) | n/a | Run the timer check on the component thread |
| `tlmWrite` | sync input | `Svc.Sched` | Trigger a write of all telemetry |
| `tlmWriteInternal` | internal (priority 1, hook) | n/a | Write telemetry on the component thread |
| `seqRunIn` | async input (priority 7, assert) | `Svc.CmdSeqIn` | Request a sequence run from a component |
| `seqCancelIn` | async input (priority 8, assert) | `Svc.CmdSeqCancel` | Request cancel of the current sequence |
| `seqStartOut` | output | `Svc.CmdSeqIn` | Notify that a sequence started |
| `seqDoneOut` | output | `Fw.CmdResponse` | Notify that a sequence finished |
| `getTlmChan` | output | `Fw.TlmGet` | Read a telemetry channel for a directive |
| `getParam` | output | `Fw.PrmGet` | Read a parameter value for a directive |
| `serialOut` | output, array of `Svc.Fpy.SerialPortIndex.MAX_SERIAL_PORTS` | serial | Send serializable data popped from the stack |
| `timeCaller` | time get | `Fw.Time` | Get time for events, telemetry and directives |
| `cmdRegOut` | command reg | `Fw.CmdReg` | Register the sequencer commands |
| `cmdIn` | command recv | `Fw.Cmd` | Receive the sequencer commands |
| `cmdResponseOut` | command resp | `Fw.CmdResponse` | Respond to the sequencer commands |
| `logTextOut` | text event | `Fw.LogText` | Send events as text |
| `logOut` | event | `Fw.Log` | Send the sequencer events |
| `tlmOut` | telemetry | `Fw.Tlm` | Write the sequencer telemetry channels |
| `prmGet` | param get | `Fw.PrmGet` | Load the sequencer parameters |
| `prmSet` | param set | `Fw.PrmSet` | Save the sequencer parameters |
| `directive_waitRel` | internal (priority 6, assert) | n/a | Run the `waitRel` directive on the component thread |
| `directive_waitAbs` | internal (priority 6, assert) | n/a | Run the `waitAbs` directive on the component thread |
| `directive_goto` | internal (priority 6, assert) | n/a | Run the `goto` directive on the component thread |
| `directive_if` | internal (priority 6, assert) | n/a | Run the `if` directive on the component thread |
| `directive_noOp` | internal (priority 6, assert) | n/a | Run the `noOp` directive on the component thread |
| `directive_pushTlmVal` | internal (priority 6, assert) | n/a | Run the `pushTlmVal` directive on the component thread |
| `directive_pushTlmValAndTime` | internal (priority 6, assert) | n/a | Run the `pushTlmValAndTime` directive on the component thread |
| `directive_pushPrm` | internal (priority 6, assert) | n/a | Run the `pushPrm` directive on the component thread |
| `directive_constCmd` | internal (priority 6, assert) | n/a | Run the `constCmd` directive on the component thread |
| `directive_stackOp` | internal (priority 6, assert) | n/a | Run the `stackOp` directive on the component thread |
| `directive_exit` | internal (priority 6, assert) | n/a | Run the `exit` directive on the component thread |
| `directive_allocate` | internal (priority 6, assert) | n/a | Run the `allocate` directive on the component thread |
| `directive_storeRelConstOffset` | internal (priority 6, assert) | n/a | Run the `storeRelConstOffset` directive on the component thread |
| `directive_loadRel` | internal (priority 6, assert) | n/a | Run the `loadRel` directive on the component thread |
| `directive_pushVal` | internal (priority 6, assert) | n/a | Run the `pushVal` directive on the component thread |
| `directive_discard` | internal (priority 6, assert) | n/a | Run the `discard` directive on the component thread |
| `directive_memCmp` | internal (priority 6, assert) | n/a | Run the `memCmp` directive on the component thread |
| `directive_stackCmd` | internal (priority 6, assert) | n/a | Run the `stackCmd` directive on the component thread |
| `directive_pushTime` | internal (priority 6, assert) | n/a | Run the `pushTime` directive on the component thread |
| `directive_setSeed` | internal (priority 6, assert) | n/a | Run the `setSeed` directive on the component thread |
| `directive_pushRand` | internal (priority 6, assert) | n/a | Run the `pushRand` directive on the component thread |
| `directive_getField` | internal (priority 6, assert) | n/a | Run the `getField` directive on the component thread |
| `directive_peek` | internal (priority 6, assert) | n/a | Run the `peek` directive on the component thread |
| `directive_storeRel` | internal (priority 6, assert) | n/a | Run the `storeRel` directive on the component thread |
| `directive_call` | internal (priority 6, assert) | n/a | Run the `call` directive on the component thread |
| `directive_return` | internal (priority 6, assert) | n/a | Run the `return` directive on the component thread |
| `directive_loadAbs` | internal (priority 6, assert) | n/a | Run the `loadAbs` directive on the component thread |
| `directive_storeAbs` | internal (priority 6, assert) | n/a | Run the `storeAbs` directive on the component thread |
| `directive_storeAbsConstOffset` | internal (priority 6, assert) | n/a | Run the `storeAbsConstOffset` directive on the component thread |
| `directive_popEvent` | internal (priority 6, assert) | n/a | Run the `popEvent` directive on the component thread |
| `directive_popSerializable` | internal (priority 6, assert) | n/a | Run the `popSerializable` directive on the component thread |

## States

The following diagram represents the states of the `FpySequencer`.


```mermaid
stateDiagram-v2
  direction LR
  state "IDLE
entry / clearBreakpoint, clearSequenceFile
    ------------------------------------------------------
    cmd_SET_BREAKPOINT / setBreakpoint
    cmd_CLEAR_BREAKPOINT / clearBreakpoint 
  " as IDLE

  state "VALIDATING
    enter / report_seqStarted, validate
    ------------------------------------------------------
    cmd_SET_BREAKPOINT / setBreakpoint
    cmd_CLEAR_BREAKPOINT / clearBreakpoint
  " as VALIDATING

  state VALID <<choice>>

  state "AWAITING_CMD_RUN_VALIDATED
    enter / resp_OK
    ------------------------------------------------------
    cmd_SET_BREAKPOINT / setBreakpoint
    cmd_CLEAR_BREAKPOINT / clearBreakpoint
  " as AWAITING_CMD_RUN_VALIDATED

  state "RUNNING entry / resetRuntime
  " as RUNNING {
    state BREAK_CHECK <<choice>>

    state "DISPATCH_STATEMENT
      enter / dispatch 
    " as DISPATCH_STATEMENT

    state "PAUSED
      entry / clearBreakBeforeNextLine, if breakOnce: clearBreakpoint
      -------------------------------------------------------------
    " as PAUSED

    [*] --> BREAK_CHECK
    BREAK_CHECK --> PAUSED: if break
    BREAK_CHECK --> DISPATCH_STATEMENT: if not break

    PAUSED --> DISPATCH_STATEMENT: cmd_CONTINUE
    PAUSED --> DISPATCH_STATEMENT: cmdSTEP/setBreakBeforeNextLine

    DISPATCH_STATEMENT --> [*]: noMoreStatements/resp_OK
    DISPATCH_STATEMENT --> [*]: failure/resp_EXECUTION_ERROR 
    DISPATCH_STATEMENT --> AWAITING_STATEMENT_RESPONSE: success


    AWAITING_STATEMENT_RESPONSE --> [*]: failure/resp_EXECUTION_ERROR 
    AWAITING_STATEMENT_RESPONSE --> [*]: timeout
    AWAITING_STATEMENT_RESPONSE --> SLEEPING: beginSleep
    AWAITING_STATEMENT_RESPONSE --> BREAK_CHECK: success

    SLEEPING --> [*]: timeout/resp_EXECUTION_ERROR
    SLEEPING --> [*]: error/resp_EXECUTION_ERROR

    SLEEPING --> BREAK_CHECK: shouldWake

  }

  IDLE --> VALIDATING: cmd_VALIDATE/setSequenceFilePath
  IDLE --> VALIDATING: cmd_RUN/setSequenceFilePath

  VALID --> RUNNING: if cmd_RUN
  VALID --> AWAITING_CMD_RUN_VALIDATED: if cmd_VALIDATE

  VALIDATING --> IDLE:  failure/seqFailed,resp_EXECUTION_ERROR
  VALIDATING --> VALID: success
  VALIDATING --> IDLE: cmd_CANCEL/seqCancelled,resp_EXECUTION_ERROR

  AWAITING_CMD_RUN_VALIDATED --> IDLE: cmd_CANCEL/seqCancelled
  AWAITING_CMD_RUN_VALIDATED --> RUNNING: cmd_RUN_VALIDATED

  RUNNING --> IDLE: failure
  RUNNING --> IDLE: noMoreStatements

```


## Commands
| Name | Description |
|-----|-----|
| RUN | Loads, validates and runs a sequence |
| RUN_ARGS | Loads, validates and runs a sequence, passing arguments to it |
| VALIDATE | Loads and validates a sequence. Mutually exclusive with RUN |
| VALIDATE_ARGS | Loads and validates a sequence with arguments. Mutually exclusive with RUN |
| RUN_VALIDATED | Must be called after VALIDATE. Runs the sequence that was validated. |
| CANCEL | Cancels a running or validated sequence. After running CANCEL, the sequencer should return to IDLE |

## Debugging Commands
The FpySequencer has a set of debugging commands which can be used to pause and step through sequences. They should not be necessary for nominal use cases.

| Name | Description |
|-----|-----|
| SET_BREAKPOINT | Sets a breakpoint at the specified statement index. When reached, execution will pause before dispatching that statement. |
| BREAK | Immediately pauses execution before dispatching the next statement. Will break once, then continue normal execution. |
| CONTINUE | Continues automatic execution of the sequence after it has been paused. If a breakpoint is still set, execution may pause again. |
| CLEAR_BREAKPOINT | Clears any set breakpoint, but does not continue executing the sequence. |
| STEP | When paused, executes the next statement then returns to paused state. Not valid during automatic execution. |
| DUMP_STACK_TO_FILE | Writes the contents of the stack to a file. Not valid during automatic execution. |

## File Sandbox
`configureSandbox(directory)` optionally restricts the files the sequencer opens to a directory, in the same way as the `Os::SandboxedFile` sandboxes of the file-handling components. The directory may be absolute or relative to the current working directory. Once configured, a sequence file (`RUN`, `RUN_ARGS`, `VALIDATE`, `VALIDATE_ARGS` and the `seqRunIn` port) or a `DUMP_STACK_TO_FILE` output file whose name resolves outside the directory is rejected with the `FileOutsideSandbox` event before the file is opened. Until `configureSandbox()` is called, any path is allowed, which keeps existing deployments unchanged. Call it from topology setup code. Path checking is textual and does not follow symbolic links.

## Directives
See `directives.md` for documentation on all directives.

## Example Uses

A blocking `RUN` of a sequence whose statement is a command directive:

```mermaid
sequenceDiagram
    participant Ground as Command source
    participant FpySequencer
    participant Dispatcher as Command dispatcher
    participant Client as Sequence client
    Ground->>FpySequencer: RUN(fileName, BLOCK)
    Note over FpySequencer: IDLE to VALIDATING
    FpySequencer->>Client: seqStartOut(filePath, args)
    Note over FpySequencer: validate the sequence file, enter RUNNING
    loop each command statement
        FpySequencer->>FpySequencer: directive_constCmd(directive, sequenceIndex)
        FpySequencer->>Dispatcher: cmdOut(cmdBuf, cmdUid)
        Dispatcher->>FpySequencer: cmdResponseIn(opCode, cmdUid, response)
    end
    Note over FpySequencer: no more statements, event SequenceDone
    FpySequencer->>Client: seqDoneOut(OK)
    FpySequencer->>Ground: command response OK
    Note over FpySequencer: RUNNING to IDLE
```

Component Development Checklist: [checklist.md](checklist.md)
