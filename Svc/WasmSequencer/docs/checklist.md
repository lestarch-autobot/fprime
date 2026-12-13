# F´ (F Prime) Component Development Checklist

**Component Name:** WasmSequencer  
**Component Owner:** _[Owner Name]_  
**Component Contributors:** _[Contributor Names]_  
**Review Date:** 2026-12-13  
**Checklist Version:** 1.2.0

_Pre-filled by fprime-auto-checklist 0.2.16 for `Svc/WasmSequencer` at `d9a99225831d`. 🟢 YES 53, 🟠 NO 13, ⚪ N/A 5, 🔵 REVIEW 0, ⚫ UNCHECKED 2._
_Section fingerprints (inputs each section judges): 1=1cc94767373e 2=cd49b58f38c5 3=b61e5ad251b1 4=0ab8d3ee1255 5=c62140650faf_
_Stage: **closeout** (close-out); sections due: 1, 2, 3, 4, 5_

## Status Legend

| Status | Meaning |
|--------|---------|
| 🟢 YES | Item satisfied -- verified by a tool (or attested by the checked record). |
| 🟠 NO | Not satisfied -- a tool found a violation; see Notes. |
| ⚪ N/A | Not applicable -- the model declares nothing this item concerns. |
| 🔵 REVIEW | Needs a human or LLM judgement; the rule to apply is in Notes. |
| ⚫ UNCHECKED | The deciding tool did not run (missing input, tool or license ack); see Notes. |

**Note:** Any status other than **🟢 YES** requires an explanation in the **Notes** column. A Status cell reads `<status> @<commit>`: decided by the tool at that commit; `by review` when a reviewer decided a row the tool left open; `overridden by reviewer` when a reviewer replaced the tool's verdict (reason in Notes).

## Definitions

| Term | Definition |
|------|------------|
| SDD | Software Description Document — the design documentation for the component. |
| Block diagram | A diagram illustrating the component's ports (and their directions/types), used to visualize the component's interfaces. |

_clang-tidy: 45 rules run; 0 finding(s) in autocoded files were set aside (autocoder, not component)._

## 1. Requirements

| # | Item | Status | Notes |
|---|------|--------|-------|
| 1.1 | Do requirements exist in the component SDD that define the component's expected operational behaviors? | 🟢 YES @8b0bab515a37 by review | STALE: the SDD changed since 8b0bab515a37; re-review. |
| 1.2 | Do requirements exist in the component SDD that define input data expected to be received and handled by the component? | 🟢 YES @8b0bab515a37 by review | STALE: the SDD changed since 8b0bab515a37; re-review. |
| 1.3 | Do requirements exist in the component SDD that define output data expected to be produced by the component? | 🟢 YES @8b0bab515a37 by review | STALE: the SDD changed since 8b0bab515a37; re-review. |
| 1.4 | Do requirements exist in the component SDD for all relevant memory usage constraints for the component? | 🟢 YES @8b0bab515a37 by review | STALE: the SDD changed since 8b0bab515a37; re-review. |
| 1.5 | Do requirements exist in the component SDD for all relevant hardware I/O usage constraints for the component? | ⚪ N/A @8b0bab515a37 by review | No hardware port or driver in WasmSequencer.fpp; serialIn and serialOut are serial component ports, not device I/O.<br>STALE: the SDD changed since 8b0bab515a37; re-review. |
| 1.6 | Do requirements exist in the component SDD for all relevant runtime performance constraints for the component? | 🟢 YES @8b0bab515a37 by review | STALE: the SDD changed since 8b0bab515a37; re-review. |
| 1.7 | Does every requirement specify a verification method? | 🟠 NO @d9a99225831d | R8: requirement 'WASM-SEQ-005' (Svc/WasmSequencer/docs/sdd.md:21) has no verification method (expected one of Test/Analysis/Inspection/Demonstration, got: 'Not Implemented') |
| 1.8 | Are there any relevant external interface or functional requirements documented elsewhere such as ICDs/FDDs? If so, please specify in notes. | 🟢 YES @d9a99225831d | D9 pass (external references table: Standard -: [WebAssembly](https://webassembly.org/); Software library -: [spacewasm](https://github.com/nasa/spacewasm)) |

## 2. Design

| # | Item | Status | Notes |
|---|------|--------|-------|
| 2.1 | Is the high level component functionality documented/described in the SDD? | 🟢 YES @d9a99225831d | SDD pass (tier platinum) |
| 2.2 | Is the component block diagram documented in the SDD and consistent with the FPP model? | 🟢 YES @d9a99225831d | D9 pass (external references table: Standard -: [WebAssembly](https://webassembly.org/); Software library -: [spacewasm](https://github.com/nasa/spacewasm)) |
| 2.3 | Is the component port table documented in the SDD and consistent with the FPP model? | 🟢 YES @d9a99225831d | D7 pass (12 port(s) checked) |
| 2.4 | Are the component input port behaviors described in the SDD? | 🟢 YES @d9a99225831d | D10 pass (6 input port(s) checked) |
| 2.5 | Are the component input port handlers defined? | 🟢 YES @d9a99225831d | D1 pass (6 input port(s) checked) |
| 2.6 | Are the component command handlers defined? | 🟢 YES @d9a99225831d | D2 pass (12 command(s) checked) |
| 2.7 | Are the component sequence diagrams documented? | 🟢 YES @d9a99225831d | D9 pass (external references table: Standard -: [WebAssembly](https://webassembly.org/); Software library -: [spacewasm](https://github.com/nasa/spacewasm)) |
| 2.8 | Are component state machines and use-cases described in the SDD? | 🟢 YES @d9a99225831d | D9 pass (external references table: Standard -: [WebAssembly](https://webassembly.org/); Software library -: [spacewasm](https://github.com/nasa/spacewasm)) |
| 2.9 | Are the state machine actions defined? | 🟢 YES @d9a99225831d | D3 pass (51 action(s) checked) |
| 2.10 | Are component commands, telemetry, events and parameters documented in the SDD (and consistent with the FPP model)? | 🟢 YES @d9a99225831d | D8 pass (76 dictionary item(s) checked) |
| 2.11 | Are component data products documented and consistent with the FPP model? | 🟢 YES @d9a99225831d | D8 pass (76 dictionary item(s) checked) |
| 2.12 | Are all data product containers assigned a default priority? | ⚪ N/A @d9a99225831d | D4: no data product containers declared |
| 2.13 | Does each component port in the FPP model have a known/planned use-case? | 🟢 YES @d9a99225831d | R6 pass (12 port(s) traced against 27 requirement(s); 12 covered by companion/SDD evidence)<br>D10 pass (6 input port(s) checked) |
| 2.14 | Are port directions and types as expected? | 🟢 YES @d9a99225831d | D7 pass (12 port(s) checked) |
| 2.15 | Is the component type as expected (passive, queued or active)? | 🟢 YES @d9a99225831d | D9 pass (external references table: Standard -: [WebAssembly](https://webassembly.org/); Software library -: [spacewasm](https://github.com/nasa/spacewasm)) |
| 2.16 | Are all the component requirements mapped to design description and/or artifacts? | 🟠 NO @d9a99225831d | D5: requirement 'WASM-SEQ-005' (Svc/WasmSequencer/docs/sdd.md:21) is not mapped to any design artifact (list it in the Requirements column of a design table -- ports, commands, telemetry, events, parameters, data products -- or reference it in a design section) |
| 2.17 | Does the component FPP compile and generate auto-code? | 🟢 YES @d9a99225831d | D6 pass (8 FPP file(s) checked) |

## 3. Implementation

| # | Item | Status | Notes |
|---|------|--------|-------|
| 3.1 | Are all component source dependencies listed in the CMakeLists.txt file for the component? | 🟢 YES @d9a99225831d | I1 pass (0 dependency module(s) checked; 8 provided by FPP/implicit framework dependencies) |
| 3.2 | Does the component compile without warnings for all required targets? | 🟢 YES @d9a99225831d | I2 pass (1 target(s) built) |
| 3.3 | Are all loops properly terminated/bounded? | 🟠 NO @d9a99225831d | `cpp/fprime/jpl-c/loop-bounds` Svc/WasmSequencer/WasmSequencerInterpreter.cpp:709 This loop does not have a fixed bound. |
| 3.4 | Has gating been provided for any potential cyclic error/status messages (e.g. log messages, events)? | 🟢 YES @d9a99225831d | `cpp/fprime/unthrottled-cyclic-event` 0 findings |
| 3.5 | Do all switch statements have a break after each case and terminate with a default case? | 🟢 YES @d9a99225831d | `cpp/fprime/switch-default` 0 findings<br>`cpp/fprime/switch-case-fallthrough` 0 findings |
| 3.6 | Verify all non-empty case statements that fall through to the following case statement are explicitly commented as such | 🟢 YES @d9a99225831d | `cpp/fprime/switch-case-fallthrough` 0 findings |
| 3.7 | Are all variables locally defined unless global or specific visibility is required? | 🟠 NO @d9a99225831d | `cpp/fprime/global-mutable-variable` Svc/WasmSequencer/WasmSequencerHelpers.cpp:481 Function-static variable s_globalAllocatorLock is mutable; declare it local or as a member. |
| 3.8 | Are all class members defined appropriately using private, public and protected keywords? | 🟢 YES @d9a99225831d | `cpp/fprime/public-data-member` 0 findings |
| 3.9 | Verify that no floating point expressions are tested for equality/inequality | 🟢 YES @d9a99225831d | `cpp/fprime/float-equality` 0 findings |
| 3.10 | Is the precision of floating point numbers sufficient to ensure accuracy and floating-point equivalence is evaluated with margin (i.e. safe floating-point usage), and is not used in a loop control? | 🟢 YES @d9a99225831d | `cpp/fprime/float-narrowing` 0 findings<br>`cpp/fprime/float-loop-control` 0 findings<br>`cpp/fprime/float-equality` 0 findings |
| 3.11 | Are all variables initialized before use? | 🟢 YES @d9a99225831d | `cpp/fprime/uninitialized-member` 0 findings<br>`cpp/uninitialized-local` 0 findings |
| 3.12 | Are the priorities of all data products produced by the component configurable via command(s) or parameter(s)? | ⚪ N/A @d9a99225831d | I3: no data product containers declared |
| 3.13 | Are all commands acknowledged with success/failure? | 🟢 YES @d9a99225831d | `cpp/fprime/command-response` 0 findings |
| 3.14 | Do all validation failure cases for port and command handlers include a return statement to avoid unintended code execution beyond validation failures? | 🟢 YES @d9a99225831d | `cpp/fprime/validation-failure-return` 0 findings |
| 3.15 | Are all internal port interfaces invoked via the auto-coded internal port invoke() function? | 🟢 YES @d9a99225831d | `cpp/fprime/internal-port-invoke` 0 findings |
| 3.16 | All pointer arguments to functions are checked to be not nullptr using FW_ASSERT | 🟠 NO @d9a99225831d | `cpp/fprime/checking-parameter-values` Svc/WasmSequencer/WasmSequencerHelpers.cpp:96 Parameter ptr is dereferenced without first being checked (e.g. with FW_ASSERT or a condition). |
| 3.17 | Assumptions on software state are validated using FW_ASSERT. | 🟠 NO @d9a99225831d | `cpp/fprime/jpl-c/use-of-assertions-density` Svc/WasmSequencer/WasmSequencer.cpp:164 All functions of more than 10 lines should have at least one assertion, unless they handle errors by returning a status enum or bool, or by emitting a WARNING/FATAL event.<br>`cpp/fprime/jpl-c/use-of-assertions-density` Svc/WasmSequencer/WasmSequencerController.cpp:292 All functions of more than 10 lines should have at least one assertion, unless they handle errors by returning a status enum or bool, or by emitting a WARNING/FATAL event.<br>`cpp/fprime/jpl-c/use-of-assertions-density` Svc/WasmSequencer/WasmSequencerController.cpp:373 All functions of more than 10 lines should have at least one assertion, unless they handle errors by returning a status enum or bool, or by emitting a WARNING/FATAL event.<br>`cpp/fprime/jpl-c/use-of-assertions-density` Svc/WasmSequencer/WasmSequencerController.cpp:548 All functions of more than 10 lines should have at least one assertion, unless they handle errors by returning a status enum or bool, or by emitting a WARNING/FATAL event.<br>`cpp/fprime/jpl-c/use-of-assertions-density` Svc/WasmSequencer/WasmSequencerHelpers.cpp:66 All functions of more than 10 lines should have at least one assertion, unless they handle errors by returning a status enum or bool, or by emitting a WARNING/FATAL event.<br>`cpp/fprime/jpl-c/use-of-assertions-density` Svc/WasmSequencer/WasmSequencerHelpers.cpp:350 All functions of more than 10 lines should have at least one assertion, unless they handle errors by returning a status enum or bool, or by emitting a WARNING/FATAL event.<br>... 2 more |
| 3.18 | Assertions shall not be used to validate state that could be dependent on hardware or user input. | 🟢 YES @d9a99225831d | `cpp/fprime/assert-on-untrusted-input` 0 findings |
| 3.19 | Verify all ISR code is free of floating point operations | 🟢 YES @d9a99225831d | `cpp/fprime/no-float-in-isr` 0 findings |
| 3.20 | Has the ISR code been optimized to minimize length/execution time? | 🟢 YES @d9a99225831d | `cpp/fprime/isr-complexity` 0 findings |
| 3.21 | Verify any software state that's expected upon receive of an interrupt is configured prior to enabling/setting conditions that would allow the interrupt to trigger. | ⚪ N/A @8b0bab515a37 by review | No ISR-named function and no interrupt enable/mask operation in the WasmSequencer*.cpp sources (grep for isr, interrupt, irq finds none).<br>STALE: the FPP model or implementation sources changed since 8b0bab515a37; re-review. |
| 3.22 | Verify there are no blocking operations in ISRs | 🟢 YES @d9a99225831d | `cpp/fprime/no-blocking-in-isr` 0 findings |
| 3.23 | Verify any relevant interrupt enables and interrupts are cleared during initialization and re-enabled selectively as needed. | ⚪ N/A @8b0bab515a37 by review | No interrupt enable or mask operation in the constructor or configure().<br>STALE: the FPP model or implementation sources changed since 8b0bab515a37; re-review. |
| 3.24 | Are RateGroup schedule calls non-blocking? | 🟢 YES @d9a99225831d | `cpp/fprime/no-blocking-in-sched-handler` 0 findings |
| 3.25 | Verify no synchronous file access is done within a critical region (e.g. SchedIn) | 🟢 YES @d9a99225831d | `cpp/fprime/no-file-access-in-critical` 0 findings |
| 3.26 | Verify that all loops and if/else statements are compound statements (i.e. always use brackets {}) | 🟢 YES @d9a99225831d | `cpp/fprime/compound-statements` 0 findings |
| 3.27 | Verify that all divisions first check for small numbers (including zero) | 🟢 YES @d9a99225831d | `cpp/fprime/division-guard` 0 findings<br>`cpp/fprime/float-division-guard` 0 findings |
| 3.28 | Verify all array accesses are checked to be within array index bounds | 🟠 NO @d9a99225831d | `cpp/fprime/unchecked-array-index` Svc/WasmSequencer/WasmSequencerHelpers.cpp:443 Index n is not checked against the array bounds before this access.<br>`cpp/fprime/checking-parameter-values` Svc/WasmSequencer/WasmSequencerHelpers.cpp:96 Parameter ptr is dereferenced without first being checked (e.g. with FW_ASSERT or a condition). |
| 3.29 | Verify there are no function declarations within a function. | 🟢 YES @d9a99225831d | `cpp/fprime/no-function-decl-in-function` 0 findings |
| 3.30 | Verify that the three expressions in all for statements only concern flow control | 🟢 YES @d9a99225831d | `cpp/fprime/for-header-flow-control` 0 findings |
| 3.31 | Verify that there are no dependencies on signed integer overflow behavior | 🟠 NO @d9a99225831d | `cpp/fprime/signed-overflow` Svc/WasmSequencer/WasmSequencerHelpers.cpp:96 Signed long - may overflow; its operands are not range-checked beforehand. |
| 3.32 | Verify return values are used or voided otherwise. | 🟢 YES @d9a99225831d | `cpp/fprime/jpl-c/checking-return-values` 0 findings |
| 3.33 | Verify units are incorporated into variable name, where applicable | 🟠 NO @8b0bab515a37 by review | Byte sizes lack a unit in the name or annotation: events BufferTooLarge and BufferTooSmall (size, maxSize, valueSize; WasmSequencerEvents.fppi:153,158), SerialInFrameTooLarge (fppi:188), config guestMemorySize (WasmSequencer.hpp:94). Time items are named (HOST_FUNCTION_TIMEOUT_SECS, micros).<br>STALE: the FPP model or implementation sources changed since 8b0bab515a37; re-review. |
| 3.34 | Verify that all invariant numbers are in enums, static constexpr or #defines. Enums or static constexpr must be used unless #define is only way to specify constant. | 🟠 NO @d9a99225831d | `cpp/fprime/magic-numbers` 0 findings<br>`cpp/fprime/define-constant` Svc/WasmSequencer/spacewasm_include/spacewasm.h:31 Numeric constant CustomSection_MAX_NAME_LENGTH is defined with #define; use a typed constant. |
| 3.35 | Verify no use of printf | 🟢 YES @d9a99225831d | `cpp/fprime/no-printf` 0 findings |
| 3.36 | Does the component use platform independent standard data types (e.g. I32, F32 etc.) rather than primitive data types (e.g. int, float etc.)? | 🟠 NO @d9a99225831d | `cpp/fprime/jpl-c/basic-int-types` Svc/WasmSequencer/WasmSequencerInterpreter.cpp:46 fuel uses the basic integral type unsigned long rather than a typedef with size and signedness. |
| 3.37 | Does the component pass static analysis? | 🟠 NO @d9a99225831d | I4: Svc/WasmSequencer/WasmSequencerHelpers.cpp:96: [medium] cpp/fprime/checking-parameter-values: Parameter ptr is dereferenced without first being checked (e.g. with FW_ASSERT or a condition).<br>I4: Svc/WasmSequencer/WasmSequencerHelpers.cpp:481: [medium] cpp/fprime/global-mutable-variable: Function-static variable s_globalAllocatorLock is mutable; declare it local or as a member.<br>I4: Svc/WasmSequencer/WasmSequencerInterpreter.cpp:709: [medium] cpp/fprime/jpl-c/loop-bounds: This loop does not have a fixed bound.<br>I4: Svc/WasmSequencer/WasmSequencerController.cpp:337: [medium] cpp/fprime/jpl-c/no-boolean-side-effects: This Boolean expression is not side-effect free.<br>I4: Svc/WasmSequencer/WasmSequencerController.cpp:375: [medium] cpp/fprime/jpl-c/no-boolean-side-effects: This Boolean expression is not side-effect free.<br>I4: Svc/WasmSequencer/WasmSequencerHelpers.cpp:96: [medium] cpp/fprime/signed-overflow: Signed long - may overflow; its operands are not range-checked beforehand.<br>... 1 more |
| 3.38 | Does the implementation address all component requirements and remains consistent with the documented design? | 🟢 YES @8b0bab515a37 by review | STALE: the FPP model or implementation sources changed since 8b0bab515a37; re-review. |

## 4. Unit Testing

| # | Item | Status | Notes |
|---|------|--------|-------|
| 4.1 | Have all test output/results been published? | ⚫ UNCHECKED @d9a99225831d | U1 not run: not done yet: no published unit-test artifacts given (--artifacts-dir) |
| 4.2 | Are all component unit test source dependencies listed in the CMakeLists.txt file for the component? | 🟢 YES @d9a99225831d | U3 pass (0 dependency module(s) checked) |
| 4.3 | Have input data ranges been tested for boundary conditions? | 🟢 YES @8b0bab515a37 by review | STALE: the FPP model or unit-test sources changed since 8b0bab515a37; re-review. |
| 4.4 | Do the unit tests pass a memory leak check? | 🟢 YES @d9a99225831d | U4 pass (1 unit test executable(s) rebuilt and run directly, clean under LeakSanitizer: Svc_WasmSequencer_ut_exe) |
| 4.5 | Is there sufficient code coverage? | 🟢 YES @d9a99225831d | U5 pass (line coverage 96.63% (threshold 80.00%)) |

## 5. Close-Out

| # | Item | Status | Notes |
|---|------|--------|-------|
| 5.1 | Verify no TBDs, TODOs or printfs in the code (no incomplete code). | 🟢 YES @d9a99225831d | `cpp/fprime/incomplete-code` 0 findings<br>`cpp/fprime/no-printf` 0 findings |
| 5.2 | Verify that component can be instantiated, connected, and compiled along with the Topology for all applicable targets. | 🟢 YES @d9a99225831d | C1 pass (instance Ref.wasmSeq in deployment Ref, built by nasa/fprime workflow ref.yml; 1 deployment(s) built) |
| 5.3 | Verify that the flight deployment with component instantiation/connections runs successfully on a hardware platform. Indicate hardware platform used for checkout in Notes. | 🟠 NO @d9a99225831d | Human: Run the flight deployment that instantiates this component on the target hardware and record platform, deployment, commit, date, result and tester in docs/hardware-run.md (check C2 validates the record).<br>C2: no docs/hardware-run.md: record the hardware run (Platform, Deployment, Commit, Date, Result, Tester) |
| 5.4 | Update the SDD to accurately reflect the final state of the component. Add any additional design detail, including any known idiosyncrasies. | 🟢 YES @d9a99225831d | D7 pass (12 port(s) checked)<br>D8 pass (76 dictionary item(s) checked)<br>D9 pass (external references table: Standard -: [WebAssembly](https://webassembly.org/); Software library -: [spacewasm](https://github.com/nasa/spacewasm))<br>SDD pass (tier platinum) |
| 5.5 | Validate that CI passes. | ⚫ UNCHECKED @d9a99225831d | C3 not run: not done yet: CI status not consulted (needs the repository, the commit and GITHUB_TOKEN) |

## Hand-off

Review queue for the **closeout** stage (25 row(s)); record each with `fprime-auto-checklist decide`:

- **1.1** (re-review (inputs changed) [CL-6]) — 🟢 YES
- **1.2** (re-review (inputs changed) [CL-6]) — 🟢 YES
- **1.3** (re-review (inputs changed) [CL-6]) — 🟢 YES
- **1.4** (re-review (inputs changed) [CL-6]) — 🟢 YES
- **1.5** (re-review (inputs changed) [CL-6]) — ⚪ N/A
- **1.6** (re-review (inputs changed) [CL-6]) — 🟢 YES
- **1.7** (read the tool's finding; override only if it is wrong) — 🟠 NO
- **2.16** (read the tool's finding; override only if it is wrong) — 🟠 NO
- **3.3** (read the tool's finding; override only if it is wrong) — 🟠 NO
- **3.7** (read the tool's finding; override only if it is wrong) — 🟠 NO
- **3.16** (read the tool's finding; override only if it is wrong) — 🟠 NO
- **3.17** (read the tool's finding; override only if it is wrong) — 🟠 NO
- **3.21** (re-review (inputs changed) [CL-1]) — ⚪ N/A
- **3.23** (re-review (inputs changed) [CL-2]) — ⚪ N/A
- **3.28** (read the tool's finding; override only if it is wrong) — 🟠 NO
- **3.31** (read the tool's finding; override only if it is wrong) — 🟠 NO
- **3.33** (re-review (inputs changed) [CL-3]) — 🟠 NO
- **3.34** (read the tool's finding; override only if it is wrong) — 🟠 NO
- **3.36** (read the tool's finding; override only if it is wrong) — 🟠 NO
- **3.37** (read the tool's finding; override only if it is wrong) — 🟠 NO
- **3.38** (re-review (inputs changed) [CL-4]) — 🟢 YES
- **4.1** (read the tool's finding; override only if it is wrong) — ⚫ UNCHECKED
- **4.3** (re-review (inputs changed) [CL-5]) — 🟢 YES
- **5.3** (read the tool's finding; override only if it is wrong [HW-RUN]) — 🟠 NO
- **5.5** (read the tool's finding; override only if it is wrong) — ⚫ UNCHECKED
