# F´ (F Prime) Component Development Checklist

**Component Name:** DpDemo  
**Component Owner:** _[Owner Name]_  
**Component Contributors:** _[Contributor Names]_  
**Review Date:** 2026-12-10  
**Checklist Version:** 1.2.0

_Pre-filled by fprime-auto-checklist 0.2.2 for `Ref/DpDemo` at `c919feb4309f`. 🟢 YES 37, 🟠 NO 26, ⚪ N/A 8, 🔵 REVIEW 0, ⚫ UNCHECKED 2._
_Section fingerprints (inputs each section judges): 1=e8367bdcba86 2=0d344add3f46 3=a7d374996d09 4=e3b0c44298fc 5=6638ed157633_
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

_clang-tidy: 44 rules run; 0 finding(s) in autocoded files were set aside (autocoder, not component)._

## 1. Requirements

| # | Item | Status | Notes |
|---|------|--------|-------|
| 1.1 | Do requirements exist in the component SDD that define the component's expected operational behaviors? | 🟠 NO @c919feb4309f by review | No docs/sdd.md exists; the component has no requirements. |
| 1.2 | Do requirements exist in the component SDD that define input data expected to be received and handled by the component? | 🟠 NO @c919feb4309f by review | No docs/sdd.md exists; the component has no requirements. |
| 1.3 | Do requirements exist in the component SDD that define output data expected to be produced by the component? | 🟠 NO @c919feb4309f by review | No docs/sdd.md exists; the component has no requirements. |
| 1.4 | Do requirements exist in the component SDD for all relevant memory usage constraints for the component? | ⚪ N/A @c919feb4309f by review | Memory-usage requirements are not required for this core F Prime component (project direction, 2026-12-10); the RAM-heavy components are tracked in lestarch-autobot/fprime#511. |
| 1.5 | Do requirements exist in the component SDD for all relevant hardware I/O usage constraints for the component? | ⚪ N/A @c919feb4309f by review | No hardware port or driver in the FPP model. |
| 1.6 | Do requirements exist in the component SDD for all relevant runtime performance constraints for the component? | ⚪ N/A @c919feb4309f by review | Runtime-performance requirements are not required for this core F Prime component (project direction, 2026-12-10); the timing-heavy components are tracked in lestarch-autobot/fprime#511. |
| 1.7 | Does every requirement specify a verification method? | 🟠 NO @c919feb4309f | R8: no requirements found |
| 1.8 | Are there any relevant external interface or functional requirements documented elsewhere such as ICDs/FDDs? If so, please specify in notes. | 🟢 YES @c919feb4309f | D9 pass (no failures concern this item) |

## 2. Design

| # | Item | Status | Notes |
|---|------|--------|-------|
| 2.1 | Is the high level component functionality documented/described in the SDD? | 🟠 NO @c919feb4309f | SDD: docs/sdd.md graded bronze; silver or better required (filled intro + sections) |
| 2.2 | Is the component block diagram documented in the SDD and consistent with the FPP model? | 🟠 NO @c919feb4309f | D9: no block diagram (add an image, a mermaid graph/flowchart, or an ASCII-art block under a design heading) |
| 2.3 | Is the component port table documented in the SDD and consistent with the FPP model? | 🟠 NO @c919feb4309f | D7: no port table in SDD (table with Port and Kind/Type columns) |
| 2.4 | Are the component input port behaviors described in the SDD? | 🟢 YES @c919feb4309f | D10 pass (1 input port(s) checked) |
| 2.5 | Are the component input port handlers defined? | 🟢 YES @c919feb4309f | D1 pass (1 input port(s) checked) |
| 2.6 | Are the component command handlers defined? | 🟢 YES @c919feb4309f | D2 pass (2 command(s) checked) |
| 2.7 | Are the component sequence diagrams documented? | 🟠 NO @c919feb4309f | D9: no sequence diagram (add a mermaid sequenceDiagram, or state 'Sequence diagrams: N/A' with rationale) |
| 2.8 | Are component state machines and use-cases described in the SDD? | 🟢 YES @c919feb4309f | D9 pass (no failures concern this item) |
| 2.9 | Are the state machine actions defined? | ⚪ N/A @c919feb4309f | D3: no state machines declared |
| 2.10 | Are component commands, telemetry, events and parameters documented in the SDD (and consistent with the FPP model)? | 🟠 NO @c919feb4309f | D8: no command table in SDD (2 declared in FPP)<br>D8: no event table in SDD (8 declared in FPP) |
| 2.11 | Are component data products documented and consistent with the FPP model? | 🟠 NO @c919feb4309f | D8: no data product table in SDD (17 declared in FPP) |
| 2.12 | Are all data product containers assigned a default priority? | 🟢 YES @c919feb4309f | D4 pass (1 container(s) checked) |
| 2.13 | Does each component port in the FPP model have a known/planned use-case? | 🟠 NO @c919feb4309f | R6: no requirements found (searched: Ref/DpDemo/docs/checklist.md); cannot trace 1 port(s)<br>D10 pass (1 input port(s) checked) |
| 2.14 | Are port directions and types as expected? | 🟠 NO @c919feb4309f | D7: no port table in SDD (table with Port and Kind/Type columns) |
| 2.15 | Is the component type as expected (passive, queued or active)? | 🟠 NO @c919feb4309f | D9: SDD does not state that DpDemo is an active component |
| 2.16 | Are all the component requirements mapped to design description and/or artifacts? | 🟠 NO @c919feb4309f | D5: no requirements found |
| 2.17 | Does the component FPP compile and generate auto-code? | 🟢 YES @c919feb4309f | D6 pass (1 FPP file(s) checked) |

## 3. Implementation

| # | Item | Status | Notes |
|---|------|--------|-------|
| 3.1 | Are all component source dependencies listed in the CMakeLists.txt file for the component? | 🟢 YES @c919feb4309f | I1 pass (0 dependency module(s) checked; 1 provided by FPP/implicit framework dependencies) |
| 3.2 | Does the component compile without warnings for all required targets? | 🟢 YES @c919feb4309f | I2 pass (1 target(s) built) |
| 3.3 | Are all loops properly terminated/bounded? | 🟢 YES @c919feb4309f | `cpp/fprime/jpl-c/loop-bounds` 0 findings |
| 3.4 | Has gating been provided for any potential cyclic error/status messages (e.g. log messages, events)? | 🟢 YES @c919feb4309f | `cpp/fprime/unthrottled-cyclic-event` 0 findings |
| 3.5 | Do all switch statements have a break after each case and terminate with a default case? | 🟢 YES @c919feb4309f | `cpp/fprime/switch-default` 0 findings<br>`cpp/fprime/switch-case-fallthrough` 0 findings |
| 3.6 | Verify all non-empty case statements that fall through to the following case statement are explicitly commented as such | 🟢 YES @c919feb4309f | `cpp/fprime/switch-case-fallthrough` 0 findings |
| 3.7 | Are all variables locally defined unless global or specific visibility is required? | 🟢 YES @c919feb4309f | `cpp/fprime/global-mutable-variable` 0 findings |
| 3.8 | Are all class members defined appropriately using private, public and protected keywords? | 🟢 YES @c919feb4309f | `cpp/fprime/public-data-member` 0 findings |
| 3.9 | Verify that no floating point expressions are tested for equality/inequality | 🟢 YES @c919feb4309f | `cpp/fprime/float-equality` 0 findings |
| 3.10 | Is the precision of floating point numbers sufficient to ensure accuracy and floating-point equivalence is evaluated with margin (i.e. safe floating-point usage), and is not used in a loop control? | 🟢 YES @c919feb4309f | `cpp/fprime/float-narrowing` 0 findings<br>`cpp/fprime/float-loop-control` 0 findings<br>`cpp/fprime/float-equality` 0 findings |
| 3.11 | Are all variables initialized before use? | 🟢 YES @c919feb4309f | `cpp/fprime/uninitialized-member` 0 findings<br>`cpp/uninitialized-local` 0 findings |
| 3.12 | Are the priorities of all data products produced by the component configurable via command(s) or parameter(s)? | 🟠 NO @c919feb4309f | I3: container 'DpDemoContainer' priority is not configurable: no command or parameter mentioning 'priority' found |
| 3.13 | Are all commands acknowledged with success/failure? | 🟠 NO @c919feb4309f | `cpp/fprime/command-response` Ref/DpDemo/DpDemo.cpp:106 Command handler Dp_cmdHandler has a path that neither calls cmdResponse_out nor saves opCode and cmdSeq into member variables read by a deferred cmdResponse_out call. |
| 3.14 | Do all validation failure cases for port and command handlers include a return statement to avoid unintended code execution beyond validation failures? | 🟢 YES @c919feb4309f | `cpp/fprime/validation-failure-return` 0 findings |
| 3.15 | Are all internal port interfaces invoked via the auto-coded internal port invoke() function? | 🟢 YES @c919feb4309f | `cpp/fprime/internal-port-invoke` 0 findings |
| 3.16 | All pointer arguments to functions are checked to be not nullptr using FW_ASSERT | 🟢 YES @c919feb4309f | `cpp/fprime/checking-parameter-values` 0 findings |
| 3.17 | Assumptions on software state are validated using FW_ASSERT. | 🟠 NO @c919feb4309f | `cpp/fprime/jpl-c/use-of-assertions-density` Ref/DpDemo/DpDemo.cpp:28 All functions of more than 10 lines should have at least one assertion, unless they handle errors by returning a status enum or bool, or by emitting a WARNING/FATAL event. |
| 3.18 | Assertions shall not be used to validate state that could be dependent on hardware or user input. | 🟢 YES @c919feb4309f | `cpp/fprime/assert-on-untrusted-input` 0 findings |
| 3.19 | Verify all ISR code is free of floating point operations | 🟢 YES @c919feb4309f | `cpp/fprime/no-float-in-isr` 0 findings |
| 3.20 | Has the ISR code been optimized to minimize length/execution time? | 🟢 YES @c919feb4309f | `cpp/fprime/isr-complexity` 0 findings |
| 3.21 | Verify any software state that's expected upon receive of an interrupt is configured prior to enabling/setting conditions that would allow the interrupt to trigger. | ⚪ N/A @c919feb4309f by review | No ISR-named function and no interrupt enable/mask operation exists in the component source. |
| 3.22 | Verify there are no blocking operations in ISRs | 🟢 YES @c919feb4309f | `cpp/fprime/no-blocking-in-isr` 0 findings |
| 3.23 | Verify any relevant interrupt enables and interrupts are cleared during initialization and re-enabled selectively as needed. | ⚪ N/A @c919feb4309f by review | No ISR-named function and no interrupt enable/mask operation exists in the component source. |
| 3.24 | Are RateGroup schedule calls non-blocking? | 🟢 YES @c919feb4309f | `cpp/fprime/no-blocking-in-sched-handler` 0 findings |
| 3.25 | Verify no synchronous file access is done within a critical region (e.g. SchedIn) | 🟢 YES @c919feb4309f | `cpp/fprime/no-file-access-in-critical` 0 findings |
| 3.26 | Verify that all loops and if/else statements are compound statements (i.e. always use brackets {}) | 🟢 YES @c919feb4309f | `cpp/fprime/compound-statements` 0 findings |
| 3.27 | Verify that all divisions first check for small numbers (including zero) | 🟢 YES @c919feb4309f | `cpp/fprime/division-guard` 0 findings<br>`cpp/fprime/float-division-guard` 0 findings |
| 3.28 | Verify all array accesses are checked to be within array index bounds | 🟢 YES @c919feb4309f | `cpp/fprime/unchecked-array-index` 0 findings<br>`cpp/fprime/checking-parameter-values` 0 findings |
| 3.29 | Verify there are no function declarations within a function. | 🟢 YES @c919feb4309f | `cpp/fprime/no-function-decl-in-function` 0 findings |
| 3.30 | Verify that the three expressions in all for statements only concern flow control | 🟢 YES @c919feb4309f | `cpp/fprime/for-header-flow-control` 0 findings |
| 3.31 | Verify that there are no dependencies on signed integer overflow behavior | 🟢 YES @c919feb4309f | `cpp/fprime/signed-overflow` 0 findings |
| 3.32 | Verify return values are used or voided otherwise. | 🟠 NO @c919feb4309f | `cpp/fprime/jpl-c/checking-return-values` Ref/DpDemo/DpDemo.cpp:31 The return value of non-void function serializeRecord_StringRecord is not checked.<br>`cpp/fprime/jpl-c/checking-return-values` Ref/DpDemo/DpDemo.cpp:32 The return value of non-void function serializeRecord_BooleanRecord is not checked.<br>`cpp/fprime/jpl-c/checking-return-values` Ref/DpDemo/DpDemo.cpp:33 The return value of non-void function serializeRecord_I32Record is not checked.<br>`cpp/fprime/jpl-c/checking-return-values` Ref/DpDemo/DpDemo.cpp:34 The return value of non-void function serializeRecord_F64Record is not checked.<br>`cpp/fprime/jpl-c/checking-return-values` Ref/DpDemo/DpDemo.cpp:35 The return value of non-void function serializeRecord_U32ArrayRecord is not checked.<br>`cpp/fprime/jpl-c/checking-return-values` Ref/DpDemo/DpDemo.cpp:36 The return value of non-void function serializeRecord_F32ArrayRecord is not checked.<br>... 8 more |
| 3.33 | Verify units are incorporated into variable name, where applicable | ⚪ N/A @c919feb4309f by review | Demonstration types only; no member, argument or channel carries a physical quantity beyond byte/record counts, which are named as such. |
| 3.34 | Verify that all invariant numbers are in enums, static constexpr or #defines. Enums or static constexpr must be used unless #define is only way to specify constant. | 🟠 NO @c919feb4309f | `cpp/fprime/magic-numbers` Ref/DpDemo/DpDemo.cpp:34 Magic number 1.25; consider a named constant (enum, static constexpr, or #define).<br>`cpp/fprime/magic-numbers` Ref/DpDemo/DpDemo.cpp:35 Magic number 5; consider a named constant (enum, static constexpr, or #define).<br>`cpp/fprime/magic-numbers` Ref/DpDemo/DpDemo.cpp:36 Magic number 1.1f; consider a named constant (enum, static constexpr, or #define).<br>`cpp/fprime/magic-numbers` Ref/DpDemo/DpDemo.cpp:36 Magic number 2.2f; consider a named constant (enum, static constexpr, or #define).<br>`cpp/fprime/magic-numbers` Ref/DpDemo/DpDemo.cpp:36 Magic number 3.3f; consider a named constant (enum, static constexpr, or #define).<br>`cpp/fprime/magic-numbers` Ref/DpDemo/DpDemo.cpp:76 Magic number 2.5; consider a named constant (enum, static constexpr, or #define).<br>... 10 more |
| 3.35 | Verify no use of printf | 🟢 YES @c919feb4309f | `cpp/fprime/no-printf` 0 findings |
| 3.36 | Does the component use platform independent standard data types (e.g. I32, F32 etc.) rather than primitive data types (e.g. int, float etc.)? | 🟢 YES @c919feb4309f | `cpp/fprime/jpl-c/basic-int-types` 0 findings |
| 3.37 | Does the component pass static analysis? | 🟠 NO @c919feb4309f | I4: Ref/DpDemo/DpDemo.cpp:106: [medium] cpp/fprime/command-response: Command handler Dp_cmdHandler has a path that neither calls cmdResponse_out nor saves opCode and cmdSeq into member variables read by a deferred cmdResponse_out call.<br>I4: Ref/DpDemo/DpDemo.cpp:31: [medium] cpp/fprime/jpl-c/checking-return-values: The return value of non-void function serializeRecord_StringRecord is not checked.<br>I4: Ref/DpDemo/DpDemo.cpp:32: [medium] cpp/fprime/jpl-c/checking-return-values: The return value of non-void function serializeRecord_BooleanRecord is not checked.<br>I4: Ref/DpDemo/DpDemo.cpp:33: [medium] cpp/fprime/jpl-c/checking-return-values: The return value of non-void function serializeRecord_I32Record is not checked.<br>I4: Ref/DpDemo/DpDemo.cpp:34: [medium] cpp/fprime/jpl-c/checking-return-values: The return value of non-void function serializeRecord_F64Record is not checked.<br>I4: Ref/DpDemo/DpDemo.cpp:35: [medium] cpp/fprime/jpl-c/checking-return-values: The return value of non-void function serializeRecord_U32ArrayRecord is not checked.<br>... 9 more |
| 3.38 | Does the implementation address all component requirements and remains consistent with the documented design? | 🟠 NO @c919feb4309f by review | No requirements or SDD exist to trace the implementation against. |

## 4. Unit Testing

| # | Item | Status | Notes |
|---|------|--------|-------|
| 4.1 | Have all test output/results been published? | ⚫ UNCHECKED @c919feb4309f | U1 not run: not done yet: no published unit-test artifacts given (--artifacts-dir) |
| 4.2 | Are all component unit test source dependencies listed in the CMakeLists.txt file for the component? | ⚪ N/A @c919feb4309f | U3: no unit-test sources found |
| 4.3 | Have input data ranges been tested for boundary conditions? | 🟠 NO @c919feb4309f by review | No unit tests exist (test/ut absent). |
| 4.4 | Do the unit tests pass a memory leak check? | 🟠 NO @c919feb4309f | U4: unit-test executable not found after 'fprime-util build --ut' |
| 4.5 | Is there sufficient code coverage? | 🟠 NO @c919feb4309f | U5: 'fprime-util check --coverage' failed: ninja: no work to do. ninja: no work to do. [ERROR] NoTargetFoundException: No tests were found in the given context. Did you mean to use `fprime-util check --recursive`, `--project`, or `--all` ? |

## 5. Close-Out

| # | Item | Status | Notes |
|---|------|--------|-------|
| 5.1 | Verify no TBDs, TODOs or printfs in the code (no incomplete code). | 🟢 YES @c919feb4309f | `cpp/fprime/incomplete-code` 0 findings<br>`cpp/fprime/no-printf` 0 findings |
| 5.2 | Verify that component can be instantiated, connected, and compiled along with the Topology for all applicable targets. | 🟢 YES @c919feb4309f | C1 pass (1 deployment(s) checked for 'DpDemo') |
| 5.3 | Verify that the flight deployment with component instantiation/connections runs successfully on a hardware platform. Indicate hardware platform used for checkout in Notes. | 🟠 NO @c919feb4309f | Human: Run the flight deployment that instantiates this component on the target hardware and record platform, deployment, commit, date, result and tester in docs/hardware-run.md (check C2 validates the record).<br>C2: no docs/hardware-run.md: record the hardware run (Platform, Deployment, Commit, Date, Result, Tester) |
| 5.4 | Update the SDD to accurately reflect the final state of the component. Add any additional design detail, including any known idiosyncrasies. | 🟠 NO @c919feb4309f | D7: no port table in SDD (table with Port and Kind/Type columns)<br>D8: no command table in SDD (2 declared in FPP)<br>D8: no event table in SDD (8 declared in FPP)<br>D8: no data product table in SDD (17 declared in FPP)<br>D9: no block diagram (add an image, a mermaid graph/flowchart, or an ASCII-art block under a design heading)<br>D9: no sequence diagram (add a mermaid sequenceDiagram, or state 'Sequence diagrams: N/A' with rationale)<br>... 3 more |
| 5.5 | Validate that CI passes. | ⚫ UNCHECKED @c919feb4309f | C3 not run: not done yet: CI status not consulted (needs the repository, the commit and GITHUB_TOKEN) |

## Hand-off

Review queue for the **closeout** stage (23 row(s)); record each with `fprime-auto-checklist decide`:

- **1.7** (read the tool's finding; override only if it is wrong) — 🟠 NO
- **2.1** (read the tool's finding; override only if it is wrong) — 🟠 NO
- **2.2** (read the tool's finding; override only if it is wrong) — 🟠 NO
- **2.3** (read the tool's finding; override only if it is wrong) — 🟠 NO
- **2.7** (read the tool's finding; override only if it is wrong) — 🟠 NO
- **2.10** (read the tool's finding; override only if it is wrong) — 🟠 NO
- **2.11** (read the tool's finding; override only if it is wrong) — 🟠 NO
- **2.13** (read the tool's finding; override only if it is wrong) — 🟠 NO
- **2.14** (read the tool's finding; override only if it is wrong) — 🟠 NO
- **2.15** (read the tool's finding; override only if it is wrong) — 🟠 NO
- **2.16** (read the tool's finding; override only if it is wrong) — 🟠 NO
- **3.12** (read the tool's finding; override only if it is wrong) — 🟠 NO
- **3.13** (read the tool's finding; override only if it is wrong) — 🟠 NO
- **3.17** (read the tool's finding; override only if it is wrong) — 🟠 NO
- **3.32** (read the tool's finding; override only if it is wrong) — 🟠 NO
- **3.34** (read the tool's finding; override only if it is wrong) — 🟠 NO
- **3.37** (read the tool's finding; override only if it is wrong) — 🟠 NO
- **4.1** (read the tool's finding; override only if it is wrong) — ⚫ UNCHECKED
- **4.4** (read the tool's finding; override only if it is wrong) — 🟠 NO
- **4.5** (read the tool's finding; override only if it is wrong) — 🟠 NO
- **5.3** (read the tool's finding; override only if it is wrong [HW-RUN]) — 🟠 NO
- **5.4** (read the tool's finding; override only if it is wrong) — 🟠 NO
- **5.5** (read the tool's finding; override only if it is wrong) — ⚫ UNCHECKED
