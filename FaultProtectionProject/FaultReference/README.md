# FaultReference: fault protection reference deployment

`FaultReference` is a minimal deployment showing basic use of [`Svc/FaultProtection`](../../Svc/FaultProtection): a monitored
component detects a fault, the `FaultManager` dispatches command sequences that correct it, and FATAL events are
handled as a fault whose response reboots the software. It lives in its own project because it overrides framework
configuration (`FaultConfig.fpp`, the CdhCore FATAL handler, and the CdhCore queue sizes).

## What it contains

| Item | Role |
| --- | --- |
| `../Config/FaultConfig.fpp` | Faults, responses, steps and tables: `COUNTER_HIGH` → `RESET_COUNTER_RESPONSE`; `FATAL_OCCURRED` and `FAULT_RESPONSE_FAILURE` → `REBOOT_RESPONSE` |
| `../Config/CdhCoreFatalHandlerConfig.fpp` | Replaces `Svc.FatalHandler` with `Svc.FaultProtection.FatalToFault` |
| `../Config/CdhCoreConfig.fpp` | Raises the event queue to 50: a completing response bursts about two dozen events in one tick |
| `MonitoredCounter/` | Demonstration reporter: counts 1 Hz cycles, turns YELLOW then RED above its threshold and reports `COUNTER_HIGH`; `INJECT_FATAL` raises a FATAL |
| `sequences/` | `RESET_COUNT_SEQUENCE.seq` (commands `RESET_COUNT`) and `ACKNOWLEDGE_SEQUENCE.seq`, one per response step |
| `Top/` | Topology: CdhCore, ComCcsds, FileHandling and FaultProtection subtopologies, `monitoredCounter`, and `fpSeq`, a `Svc.CmdSequencer` dedicated to fault responses |

## Fault to recovery

1. `monitoredCounter` counts once per second. With monitoring enabled and the count above `COUNT_THRESHOLD` (10) for
   `SYSTEM_ERROR_THRESHOLD` (4) cycles, it reports `COUNTER_HIGH`.
2. After `RESPONSE_COUNTDOWN_TICKS` (2) ticks the `FaultManager` starts `RESET_COUNTER_RESPONSE`.
3. Step `RESET_COUNT_SEQUENCE`: the `SequenceResponder` runs `fault-seq/RESET_COUNT_SEQUENCE.seq` on `fpSeq`, which
   commands `FaultReference.monitoredCounter.RESET_COUNT`. The monitor returns to GREEN.
4. Step `ACKNOWLEDGE_SEQUENCE`: a second sequence announces completion; the response completes.

A FATAL event (`FaultReference.monitoredCounter.INJECT_FATAL`) is reported as `FATAL_OCCURRED`. It outranks and preempts a
running counter response, cancels its sequence, and runs `REBOOT_RESPONSE`: the `RebootResponder` announces the reboot
and ends the process. If no response ends the software within 20 s, `FatalToFault` aborts it.

## Running

```bash
cd FaultProtectionProject
fprime-util generate && fprime-util build
cd FaultReference && fprime-gds
```

The build compiles `sequences/` with `fprime-seqgen` against the deployment dictionary into
`build-artifacts/<platform>/FaultReference/bin/fault-seq/`. The deployment reads `fault-seq/<step name>.seq` relative to its
working directory, so it is run from its `bin` directory, as `fprime-gds` does. The path is kept short because
`Svc.CmdSequencer` bounds a sequence file name to 40 characters.

Send `FaultReference.monitoredCounter.SET_MONITORING ENABLED` and watch the events of `FaultReference.monitoredCounter`,
`Svc.FaultProtection.faultManager`, `Svc.FaultProtection.sequenceResponder` and `FaultReference.fpSeq`. Monitoring starts
disabled so that a deployment started without its sequences does not fault on its own.

`fpSeq` is reserved for fault responses but, like any component with commands, it is commandable from the ground.
Running or cancelling a sequence on it by hand during a response fails that response's step.

## Tests

With the GDS running (`fprime-gds --gui none` from `FaultReference/`):

```bash
pytest test/int/test_fault_protection.py --deployment-config $PWD/test/int/int_config.json
```

`test/int/test_fault_protection_fatal.py` holds the scenarios that end the process (`reboot`, `preempt`,
`fallback`); each needs a fresh GDS launch and is selected with `FP_FATAL_SCENARIO`. `test/int/stress.sh` runs the
whole set repeatedly.

The deployment design is described in [docs/sdd.md](docs/sdd.md).
