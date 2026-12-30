# Svc::FaultProtection::Interfaces

Shared FPP interfaces for fault protection: `Reporter` (`faultOut`, reports a fault to `FaultManager`),
`AsyncResponder` and `SyncResponder` (`faultResponseDispatch`, `faultResponseCancel`, `faultResponseComplete`),
and the `MonitorMachine` state machine a reporter instantiates to track a monitored condition. One `cycle` of
`MonitorMachine`:

```mermaid
flowchart TD
    TICK([cycle]) --> DECIDE_PRE{precondition}
    DECIDE_PRE -- false --> SET_BLACK[set BLACK] --> END1([end])
    DECIDE_PRE -- true --> PERFORM_TEST{test}
    PERFORM_TEST -- false --> REDUCE_ERR[decrease error] --> SET_GREEN[GREEN] --> END2([end])
    PERFORM_TEST -- true --> INCREMENT_ERR[increase error] --> SYS_THRESH{system threshold}
    SYS_THRESH -- true --> SET_RED[RED] --> SYS_RESP[system response] --> END3([end])
    SYS_THRESH -- false --> LOC_THRESH{local threshold}
    LOC_THRESH -- true --> SET_YELLOW[YELLOW] --> LOC_RESP[local response] --> END4([end])
    LOC_THRESH -- false --> END5([end])
```

The error count, color, thresholds, and once-per-excursion system response latch that a host component needs are
provided by [`MonitorHelper`](../../MonitorHelper/docs/sdd.md).

## Unit Tests

`MonitorMachine` is tested through `MonitorMachineHarness` (`test/MonitorMachineHarness`), a test-only `queued`
component that hosts one instance, returns guard results set by the test, and records every guard evaluated and
action performed in order. It is built only with the unit tests.

| Test                          | Checks                                                                       |
| ----------------------------- | ---------------------------------------------------------------------------- |
| `Initial`                     | The machine starts in `WAIT_CYCLE` and calls nothing before the first cycle  |
| `PreconditionFalse`           | BLACK only; test and thresholds not evaluated                                |
| `TestFalse`                   | Error decrease then GREEN; thresholds not evaluated                          |
| `BelowThresholds`             | Error increase only                                                          |
| `LocalThreshold`              | YELLOW then local response                                                   |
| `SystemThreshold`             | RED then system response; local threshold not evaluated                      |
| `SystemThresholdWithoutLocal` | System threshold takes effect with the local threshold guard false           |
| `EveryCycleReevaluates`       | A sequence of cycles escalates, repeats responses, recovers, and is suspended |
