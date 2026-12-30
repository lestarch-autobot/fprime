# Svc::FaultProtection::MonitorHelper

`MonitorHelper` is a C++ class holding the state every fault monitor needs: the error count, the monitor color,
the local and system error thresholds, and the once-per-excursion latch of the system response. A component that
instantiates the `MonitorMachine` state machine holds one `MonitorHelper` per instance and delegates to it the
guards and actions that are the same for every monitor.

## 1. Requirements

| ID                    | Requirement                                                                                  | Verification |
| --------------------- | -------------------------------------------------------------------------------------------- | ------------ |
| SVC_MONITORHELPER_001 | MonitorHelper shall start GREEN with an error count of zero.                                 | Unit-Test    |
| SVC_MONITORHELPER_002 | MonitorHelper shall increase the error count by one, saturating at the system threshold.     | Unit-Test    |
| SVC_MONITORHELPER_003 | MonitorHelper shall decrease the error count by one, stopping at zero.                       | Unit-Test    |
| SVC_MONITORHELPER_004 | MonitorHelper shall report the system threshold reached when the error count is at least it. | Unit-Test    |
| SVC_MONITORHELPER_005 | MonitorHelper shall report the local threshold reached when the error count is at least it.  | Unit-Test    |
| SVC_MONITORHELPER_006 | MonitorHelper shall hold the color last set and report whether setting it changed the color. | Unit-Test    |
| SVC_MONITORHELPER_007 | MonitorHelper shall permit the system response once until the monitor next turns GREEN.      | Unit-Test    |
| SVC_MONITORHELPER_008 | MonitorHelper shall accept new thresholds at any time, clamping the error count to the system threshold. | Unit-Test    |
| SVC_MONITORHELPER_009 | MonitorHelper shall allocate no memory and call no operating system service.                 | Inspection   |

### External References

| Document | Identifier / Revision | Type | Governs |
| -------- | --------------------- | ---- | ------- |
| None     | —                     | —    | no external interfaces |

## 2. Design

`MonitorHelper` is not a component: it has no ports, queue, or thread, and is used by composition. The color type
`Svc.FaultProtection.MonitorColor` (`BLACK`, `GREEN`, `YELLOW`, `RED`) is modeled in FPP in
`Svc/FaultProtection/Types` so that components can use it in telemetry and events.

| `MonitorMachine` member | Delegated to                         |
| ----------------------- | ------------------------------------ |
| guard `checkSystemThreshold` | `isSystemThresholdReached()`    |
| guard `checkLocalThreshold`  | `isLocalThresholdReached()`     |
| action `doErrorIncrease`     | `increaseErrors()`              |
| action `doErrorDecrease`     | `decreaseErrors()`              |
| actions `doBlack`, `doGreen`, `doYellow`, `doRed` | `setColor(color)`, which returns whether the color changed |
| action `doSystemResponse`    | `latchSystemResponse()` returns true once per excursion; the component then reports its fault |

The component keeps the four members that make a monitor specific: guards `checkPrecondition` and `performTest`,
and the bodies of `doSystemResponse` and `doLocalResponse`. FPP declares all twelve as pure virtual functions of
the component base class, so the component still declares twelve overrides; eight of them delegate to the
helper, adding only the component's own telemetry and events.

Further members: the constructor and `setThresholds(local, system)` take the two thresholds; `getErrorCount()`
and `getColor()` read the state for telemetry and events.

`MonitorHelper` is not thread safe. Every member, `setThresholds` included, is called on the thread that
dispatches the state machine; a component reads its threshold parameters on that thread (the generated parameter
getters are themselves guarded) rather than from the `parameterUpdated` callback, which runs on the commanding
thread.

The system threshold is evaluated before the local threshold by the state machine, so a local threshold above the
system threshold never turns the monitor YELLOW; this is permitted, not an error.

## 3. Unit Tests

| Test                 | Checks                                                                             | Requirements |
| -------------------- | ---------------------------------------------------------------------------------- | ------------ |
| `Initial`            | GREEN, zero errors, neither threshold reached with non-zero thresholds             | 001          |
| `IncreaseSaturates`  | Count rises by one per call and stops at the system threshold                      | 002          |
| `DecreaseFloors`     | Count falls by one per call and stops at zero                                      | 003          |
| `Thresholds`         | Local: one below, at, above. System: one below, at (the count cannot exceed it)    | 004, 005     |
| `ZeroThresholds`     | Thresholds of zero are reached with zero errors; the count stays zero              | 002, 004, 005 |
| `LocalAboveSystem`   | With local above system, system is reached and local is not                        | 004, 005     |
| `Color`              | Each color is held; `setColor` returns true on a change and false otherwise        | 006          |
| `SystemResponseLatch`| First call true, later calls false; GREEN re-arms; BLACK, YELLOW, RED do not       | 007          |
| `SetThresholds`      | Lowering the system threshold clamps the count; raising thresholds keeps the count | 008          |
