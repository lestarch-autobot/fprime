# Ref::ApidSequenceTester

`Ref::ApidSequenceTester` is a passive test harness component of the `Ref` deployment. On command it calls the
sequence count ports of [`Svc::Ccsds::ApidSequenceValidator`](../../../../Svc/Ccsds/ApidSequenceValidator/docs/sdd.md)
and [`Svc::Ccsds::ApidSequenceGenerator`](../../../../Svc/Ccsds/ApidSequenceGenerator/docs/sdd.md) as a second
caller beside the deframer and the framer, and reports in an event what the ports returned. It is used by the
system tests in [`test/int/apid_sequence_validator`](../../test/int/apid_sequence_validator/plan.md) and
[`test/int/apid_sequence_generator`](../../test/int/apid_sequence_generator/plan.md).

The component is test code. It is not part of the two components under test, holds no state between
commands, and is not meant for a flight deployment.

## 1. Requirements

| Requirement | Description | Verification |
|---|---|---|
| REQ-ApidSequenceTester-001 | On `VALIDATE(apid, first, length)` the component shall call the validation port `length` times with `apid` and the counts `first`, `first + 1`, ..., computed in 16 bits. | Unit test |
| REQ-ApidSequenceTester-002 | On `VALIDATE_STEP(apid, first, step, length)` the component shall call the validation port `length` times inside the one command with `apid` and the counts `first`, `first + step`, ..., computed in 16 bits. | Unit test |
| REQ-ApidSequenceTester-003 | After the calls of `VALIDATE` or `VALIDATE_STEP` the component shall emit `ValidateDone` with the APID, the first count, the length and the value the port returned for the last call. | Unit test |
| REQ-ApidSequenceTester-004 | On `REQUEST(apid, length)` the component shall call the generation port `length` times with `apid`. | Unit test |
| REQ-ApidSequenceTester-005 | After the calls of `REQUEST` the component shall emit `RequestDone` with the APID, the length, the first and the last count returned, and the number of returned counts that are not the count before them plus one modulo 16384. | Unit test |
| REQ-ApidSequenceTester-006 | The component shall answer a command whose `length` is 0 with a validation error and the event `LengthInvalid`, and make no port call. | Unit test |

## 2. Design

### 2.1 Ports

| Kind | Name | Type | Description |
|---|---|---|---|
| output | `validateOut` | `Svc.Ccsds.ApidSequenceCount` | Calls the validation port of the validator |
| output | `requestOut` | `Svc.Ccsds.ApidSequenceCount` | Calls the generation port of the generator |

The component also has the standard command, event and time ports.

### 2.2 Commands

| Command | Arguments | Description |
|---|---|---|
| `VALIDATE` | `apid: ComCfg.Apid`, `first: U16`, `length: U16` | Validate `length` counts `first`, `first + 1`, ... on one APID |
| `VALIDATE_STEP` | `apid: ComCfg.Apid`, `first: U16`, `step: U16`, `length: U16` | Validate `length` counts `first`, `first + step`, ... on one APID inside one command |
| `REQUEST` | `apid: ComCfg.Apid`, `length: U16` | Request `length` counts for one APID |

All three are synchronous: the calls are made in the thread of the command dispatcher, and the command
response follows the event.

### 2.3 Events

| Event | Severity | Arguments | Description |
|---|---|---|---|
| `ValidateDone` | activity high | `apid`, `first`, `length`, `lastReturned` | A `VALIDATE` or `VALIDATE_STEP` command made all its calls |
| `RequestDone` | activity high | `apid`, `length`, `first`, `last`, `breaks` | A `REQUEST` command made all its calls |
| `LengthInvalid` | warning low | `opCode` | A command was rejected because its `length` is 0 |

Every command emits one event (approver's ruling of 2026-12-09).

### 2.4 Behavior

- The counts sent to the validator are raw 16 bit values and wrap at 65536. The component does not reduce
  them to 14 bits: a count above 16383 is a test input of the validator.
- `breaks` is computed with the literal `(previous + 1) & 0x3FFF`. The component does not include
  `Svc/Ccsds/Utils/SequenceCount.hpp`, so the generator's own arithmetic does not judge its own output.
- A command makes at most 65535 calls. `REQUEST(apid, 16383)` is the longest command of the test plans.
- The component has no telemetry, no parameters and no state.

### 2.5 Topology

`Ref` instantiates the component as `Ref.apidSequenceTester` at base id `0x10008000` and connects, in the
connection group `ApidSequenceTest`:

```
apidSequenceTester.validateOut -> ComCcsds.apidSequenceValidator.validateApidSeqCountIn
apidSequenceTester.requestOut  -> ComCcsds.apidSequenceGenerator.getApidSeqCountIn
```

Both input ports are guarded, so calls from the command dispatcher thread and from the communication stack
do not interleave inside either component.

## 3. Unit tests

| Test | Requirements | Description |
|---|---|---|
| `ValidateSequence` | 001, 003 | The counts of `VALIDATE` reach the port in order; the event carries the last return value |
| `ValidateRawWrap` | 001 | The counts wrap at 65536 |
| `ValidateStep` | 002, 003 | The counts of `VALIDATE_STEP` are `step` apart and are sent inside one command |
| `ValidateZeroLength` | 006 | `VALIDATE` and `VALIDATE_STEP` with length 0 |
| `RequestConsecutive` | 004, 005 | Consecutive counts give `breaks` 0 |
| `RequestWrap` | 005 | 16383 followed by 0 is not a break |
| `RequestBreaks` | 005 | Each count that is not the count before it plus one is counted |
| `RequestZeroLength` | 006 | `REQUEST` with length 0 |
