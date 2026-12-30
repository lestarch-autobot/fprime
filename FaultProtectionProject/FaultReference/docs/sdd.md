# FaultReference Deployment

## 1. Description

`FaultReference` is the reference deployment of [`Svc/FaultProtection`](../../../Svc/FaultProtection). It
demonstrates a monitor that detects a fault, a multi-step response that corrects it by dispatching command
sequences, and the handling of FATAL events as a fault whose response reboots the software. See the
[README](../README.md) for how to build, run, and test it.

Deployment component:

| Component | Description | Link |
| --- | --- | --- |
| MonitoredCounter | Counts rate group cycles, monitors the count, and reports the `COUNTER_HIGH` fault | [SDD](../MonitoredCounter/docs/sdd.md) |

Fault protection components, instantiated by the `Svc.FaultProtection` subtopology:

| Component | Description | Link |
| --- | --- | --- |
| FaultManager | Latches faults and runs their responses step by step | [SDD](../../../Svc/FaultProtection/FaultManager/docs/sdd.md) |
| SequenceResponder | Performs a response step by running a command sequence | [SDD](../../../Svc/FaultProtection/SequenceResponder/docs/sdd.md) |
| RebootResponder | Performs the `REBOOT` step; in this deployment it ends the process | [SDD](../../../Svc/FaultProtection/RebootResponder/docs/sdd.md) |
| FatalToFault | Replaces the CdhCore FATAL handler and reports `FATAL_OCCURRED` | [SDD](../../../Svc/FaultProtection/FatalToFault/docs/sdd.md) |
| Subtopology | Instances and connections of the four components above | [SDD](../../../Svc/FaultProtection/Subtopology/docs/sdd.md) |
| MonitorHelper | Error count, color, and thresholds of a monitor; used by `MonitoredCounter` | [SDD](../../../Svc/FaultProtection/MonitorHelper/docs/sdd.md) |
| Interfaces | Reporter and responder interfaces and the `MonitorMachine` state machine | [SDD](../../../Svc/FaultProtection/Interfaces/docs/sdd.md) |

Service components:

| Component | Description | Link |
| --- | --- | --- |
| CmdSequencer | `fpSeq`, a sequencer dedicated to fault response sequences | [SDD](../../../Svc/CmdSequencer/docs/sdd.md) |
| ActiveRateGroup | Three rate groups at 1 Hz, 1/2 Hz and 1/4 Hz | [SDD](../../../Svc/ActiveRateGroup/docs/sdd.md) |
| RateGroupDriver | Divides the `linuxTimer` cycle into the rate groups | [SDD](../../../Svc/RateGroupDriver/docs/sdd.md) |

Command and data handling, communication, and file handling come from the `CdhCore`, `ComCcsds` and `FileHandling`
subtopologies.

## 2. Topology

The fault protection connections are the `FaultProtection` graph of [`Top/topology.fpp`](../Top/topology.fpp):

```mermaid
flowchart LR
    counter[monitoredCounter] -- faultOut --> manager[FaultManager]
    fatal[CdhCore.fatalHandler<br/>FatalToFault] -- faultOut --> manager
    manager -- step dispatch / cancel --> seqResp[SequenceResponder]
    manager -- step dispatch --> reboot[RebootResponder]
    seqResp -- step complete --> manager
    seqResp -- seqRunOut / seqCancelOut --> fpSeq
    fpSeq -- seqDone --> seqResp
    fpSeq -- comCmdOut --> cmdDisp[CdhCore.cmdDisp]
    cmdDisp -- RESET_COUNT --> counter
```

| Rate group | Fault protection members |
| --- | --- |
| 1 Hz | `monitoredCounter.run`, `FaultManager` tick |
| 1/2 Hz | `fpSeq.schedIn`, `RebootResponder` tick |

## 3. Configuration

The project overrides framework configuration in [`../../Config`](../../Config):

| File | Sets |
| --- | --- |
| `FaultConfig.fpp` | Faults `COUNTER_HIGH`, `FATAL_OCCURRED`, `FAULT_RESPONSE_FAILURE`; responses `RESET_COUNTER_RESPONSE` and `REBOOT_RESPONSE`; their steps and tables |
| `CdhCoreFatalHandlerConfig.fpp` | `Svc.FaultProtection.FatalToFault` as the CdhCore FATAL handler |
| `CdhCoreConfig.fpp` | Event queue depth of 50 |

`Top/FaultReferenceTopology.cpp` configures the `SequenceResponder` to read `fault-seq/<step name>.seq`, relative to
the working directory, and the `FatalToFault` fallback delay.

## 4. Tests

| Test | Covers |
| --- | --- |
| `MonitoredCounter/test/ut` | The monitor: counting, YELLOW and RED, recovery, disabled monitoring, parameters |
| `test/int/test_fault_protection.py` | Fault to recovery by sequence, disabled fault and response, parameter persistence, missing and failing sequences, cancellation, busy sequencer |
| `test/int/test_fault_protection_fatal.py` | FATAL to reboot, preemption of a running response, and the `FatalToFault` fallback |
| `test/int/stress.sh` | Repeats both integration suites on fresh launches |
