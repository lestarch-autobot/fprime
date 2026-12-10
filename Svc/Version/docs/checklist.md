# F´ (F Prime) Component Development Checklist

**Component Name:** Version  
**Component Owner:** _[Owner Name]_  
**Component Contributors:** _[Contributor Names]_  
**Review Date:** 2026-12-10  
**Checklist Version:** 1.2.0

_Pre-filled by fprime-auto-checklist 0.2.6 for `Svc/Version` at `8c6b59f85f2c`. 🟢 YES 48, 🟠 NO 15, ⚪ N/A 8, 🔵 REVIEW 0, ⚫ UNCHECKED 2._
_Section fingerprints (inputs each section judges): 1=963042a4b926 2=ba46fae935a4 3=3fc34edce235 4=c744f874a1f4 5=7d1525f803a4_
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
| 1.1 | Do requirements exist in the component SDD that define the component's expected operational behaviors? | 🟢 YES @c919feb4309f by review |  |
| 1.2 | Do requirements exist in the component SDD that define input data expected to be received and handled by the component? | 🟢 YES @c919feb4309f by review |  |
| 1.3 | Do requirements exist in the component SDD that define output data expected to be produced by the component? | 🟢 YES @c919feb4309f by review |  |
| 1.4 | Do requirements exist in the component SDD for all relevant memory usage constraints for the component? | 🟢 YES @c919feb4309f by review |  |
| 1.5 | Do requirements exist in the component SDD for all relevant hardware I/O usage constraints for the component? | ⚪ N/A @c919feb4309f by review | No hardware port or driver in the FPP model. |
| 1.6 | Do requirements exist in the component SDD for all relevant runtime performance constraints for the component? | ⚪ N/A @c919feb4309f by review | Runtime-performance requirements are not required for this core F Prime component (project direction, 2026-12-10); the timing-heavy components are tracked in lestarch-autobot/fprime#511. |
| 1.7 | Does every requirement specify a verification method? | 🟠 NO @8c6b59f85f2c | R8: requirement 'SVC-VERSION-001' (Svc/Version/docs/sdd.md:9) has no verification method (expected one of Test/Analysis/Inspection/Demonstration, got: 'This is to provide transparency on framework version being used')<br>R8: requirement 'SVC-VERSION-002' (Svc/Version/docs/sdd.md:10) has no verification method (expected one of Test/Analysis/Inspection/Demonstration, got: 'This is to provide transparency on project version being used')<br>R8: requirement 'SVC-VERSION-003' (Svc/Version/docs/sdd.md:11) has no verification method (expected one of Test/Analysis/Inspection/Demonstration, got: 'Transparency on different library versions')<br>R8: requirement 'SVC-VERSION-004' (Svc/Version/docs/sdd.md:12) has no verification method (expected one of Test/Analysis/Inspection/Demonstration, got: 'Verbosity will enable/disable the channel generation but will not effect the event generation')<br>R8: requirement 'SVC-VERSION-005' (Svc/Version/docs/sdd.md:13) has no verification method (expected one of Test/Analysis/Inspection/Demonstration, got: 'Accessibility on demand')<br>R8: requirement 'SVC-VERSION-006' (Svc/Version/docs/sdd.md:14) has no verification method (expected one of Test/Analysis/Inspection/Demonstration, got: 'Accessibility on demand')<br>... 10 more |
| 1.8 | Are there any relevant external interface or functional requirements documented elsewhere such as ICDs/FDDs? If so, please specify in notes. | 🟢 YES @8c6b59f85f2c | D9 pass (no failures concern this item) |

## 2. Design

| # | Item | Status | Notes |
|---|------|--------|-------|
| 2.1 | Is the high level component functionality documented/described in the SDD? | 🟠 NO @8c6b59f85f2c | SDD: docs/sdd.md graded bronze; silver or better required (filled intro + sections) |
| 2.2 | Is the component block diagram documented in the SDD and consistent with the FPP model? | 🟢 YES @8c6b59f85f2c | D9 pass (no failures concern this item) |
| 2.3 | Is the component port table documented in the SDD and consistent with the FPP model? | 🟢 YES @8c6b59f85f2c | D7 pass (3 port(s) checked) |
| 2.4 | Are the component input port behaviors described in the SDD? | 🟠 NO @8c6b59f85f2c | D10: input port 'getVersion' is not described in SDD prose (only in a table, or absent) |
| 2.5 | Are the component input port handlers defined? | 🟢 YES @8c6b59f85f2c | D1 pass (3 input port(s) checked) |
| 2.6 | Are the component command handlers defined? | 🟢 YES @8c6b59f85f2c | D2 pass (2 command(s) checked) |
| 2.7 | Are the component sequence diagrams documented? | 🟢 YES @8c6b59f85f2c | D9 pass (no failures concern this item) |
| 2.8 | Are component state machines and use-cases described in the SDD? | 🟢 YES @8c6b59f85f2c | D9 pass (no failures concern this item) |
| 2.9 | Are the state machine actions defined? | ⚪ N/A @8c6b59f85f2c | D3: no state machines declared |
| 2.10 | Are component commands, telemetry, events and parameters documented in the SDD (and consistent with the FPP model)? | 🟠 NO @8c6b59f85f2c | D8: no command table in SDD (2 declared in FPP)<br>D8: no telemetry channel table in SDD (44 declared in FPP)<br>D8: no event table in SDD (4 declared in FPP) |
| 2.11 | Are component data products documented and consistent with the FPP model? | 🟢 YES @8c6b59f85f2c | D8 pass (no failures concern this item) |
| 2.12 | Are all data product containers assigned a default priority? | ⚪ N/A @8c6b59f85f2c | D4: no data product containers declared |
| 2.13 | Does each component port in the FPP model have a known/planned use-case? | 🟠 NO @8c6b59f85f2c | R6 pass (3 port(s) traced against 16 requirement(s); 3 covered by companion/SDD evidence)<br>D10: input port 'getVersion' is not described in SDD prose (only in a table, or absent) |
| 2.14 | Are port directions and types as expected? | 🟢 YES @8c6b59f85f2c | D7 pass (3 port(s) checked) |
| 2.15 | Is the component type as expected (passive, queued or active)? | 🟠 NO @8c6b59f85f2c | D9: SDD does not state that Version is a passive component |
| 2.16 | Are all the component requirements mapped to design description and/or artifacts? | 🟠 NO @8c6b59f85f2c | D5: requirement 'SVC-VERSION-001' (Svc/Version/docs/sdd.md:9) is not mapped to any design artifact (add a Design column entry or reference it in a design section)<br>D5: requirement 'SVC-VERSION-002' (Svc/Version/docs/sdd.md:10) is not mapped to any design artifact (add a Design column entry or reference it in a design section)<br>D5: requirement 'SVC-VERSION-003' (Svc/Version/docs/sdd.md:11) is not mapped to any design artifact (add a Design column entry or reference it in a design section)<br>D5: requirement 'SVC-VERSION-004' (Svc/Version/docs/sdd.md:12) is not mapped to any design artifact (add a Design column entry or reference it in a design section)<br>D5: requirement 'SVC-VERSION-005' (Svc/Version/docs/sdd.md:13) is not mapped to any design artifact (add a Design column entry or reference it in a design section)<br>D5: requirement 'SVC-VERSION-006' (Svc/Version/docs/sdd.md:14) is not mapped to any design artifact (add a Design column entry or reference it in a design section)<br>... 9 more |
| 2.17 | Does the component FPP compile and generate auto-code? | 🟢 YES @8c6b59f85f2c | D6 pass (1 FPP file(s) checked) |

## 3. Implementation

| # | Item | Status | Notes |
|---|------|--------|-------|
| 3.1 | Are all component source dependencies listed in the CMakeLists.txt file for the component? | 🟠 NO @8c6b59f85f2c | I1: dependency 'Fw' (from #include "Fw/FPrimeBasicTypes.hpp") is not declared in CMakeLists.txt (add it to DEPENDS as Fw) |
| 3.2 | Does the component compile without warnings for all required targets? | 🟢 YES @8c6b59f85f2c | I2 pass (1 target(s) built) |
| 3.3 | Are all loops properly terminated/bounded? | 🟢 YES @8c6b59f85f2c | `cpp/fprime/jpl-c/loop-bounds` 0 findings |
| 3.4 | Has gating been provided for any potential cyclic error/status messages (e.g. log messages, events)? | 🟢 YES @8c6b59f85f2c | `cpp/fprime/unthrottled-cyclic-event` 0 findings |
| 3.5 | Do all switch statements have a break after each case and terminate with a default case? | 🟢 YES @8c6b59f85f2c | `cpp/fprime/switch-default` 0 findings<br>`cpp/fprime/switch-case-fallthrough` 0 findings |
| 3.6 | Verify all non-empty case statements that fall through to the following case statement are explicitly commented as such | 🟢 YES @8c6b59f85f2c | `cpp/fprime/switch-case-fallthrough` 0 findings |
| 3.7 | Are all variables locally defined unless global or specific visibility is required? | 🟢 YES @8c6b59f85f2c | `cpp/fprime/global-mutable-variable` 0 findings |
| 3.8 | Are all class members defined appropriately using private, public and protected keywords? | 🟢 YES @8c6b59f85f2c | `cpp/fprime/public-data-member` 0 findings |
| 3.9 | Verify that no floating point expressions are tested for equality/inequality | 🟢 YES @8c6b59f85f2c | `cpp/fprime/float-equality` 0 findings |
| 3.10 | Is the precision of floating point numbers sufficient to ensure accuracy and floating-point equivalence is evaluated with margin (i.e. safe floating-point usage), and is not used in a loop control? | 🟢 YES @8c6b59f85f2c | `cpp/fprime/float-narrowing` 0 findings<br>`cpp/fprime/float-loop-control` 0 findings<br>`cpp/fprime/float-equality` 0 findings |
| 3.11 | Are all variables initialized before use? | 🟢 YES @8c6b59f85f2c | `cpp/fprime/uninitialized-member` 0 findings<br>`cpp/uninitialized-local` 0 findings |
| 3.12 | Are the priorities of all data products produced by the component configurable via command(s) or parameter(s)? | ⚪ N/A @8c6b59f85f2c | I3: no data product containers declared |
| 3.13 | Are all commands acknowledged with success/failure? | 🟢 YES @8c6b59f85f2c | `cpp/fprime/command-response` 0 findings |
| 3.14 | Do all validation failure cases for port and command handlers include a return statement to avoid unintended code execution beyond validation failures? | 🟢 YES @8c6b59f85f2c | `cpp/fprime/validation-failure-return` 0 findings |
| 3.15 | Are all internal port interfaces invoked via the auto-coded internal port invoke() function? | 🟢 YES @8c6b59f85f2c | `cpp/fprime/internal-port-invoke` 0 findings |
| 3.16 | All pointer arguments to functions are checked to be not nullptr using FW_ASSERT | 🟢 YES @8c6b59f85f2c | `cpp/fprime/checking-parameter-values` 0 findings |
| 3.17 | Assumptions on software state are validated using FW_ASSERT. | 🟢 YES @8c6b59f85f2c | `cpp/fprime/jpl-c/use-of-assertions-density` 0 findings |
| 3.18 | Assertions shall not be used to validate state that could be dependent on hardware or user input. | 🟠 NO @8c6b59f85f2c | `cpp/fprime/assert-on-untrusted-input` Svc/Version/Version.cpp:99 FW_ASSERT checks command argument version_type, which originates from the ground; validate and report instead. |
| 3.19 | Verify all ISR code is free of floating point operations | 🟢 YES @8c6b59f85f2c | `cpp/fprime/no-float-in-isr` 0 findings |
| 3.20 | Has the ISR code been optimized to minimize length/execution time? | 🟢 YES @8c6b59f85f2c | `cpp/fprime/isr-complexity` 0 findings |
| 3.21 | Verify any software state that's expected upon receive of an interrupt is configured prior to enabling/setting conditions that would allow the interrupt to trigger. | ⚪ N/A @c919feb4309f by review | No ISR-named function and no interrupt enable/mask operation exists in the component source. |
| 3.22 | Verify there are no blocking operations in ISRs | 🟢 YES @8c6b59f85f2c | `cpp/fprime/no-blocking-in-isr` 0 findings |
| 3.23 | Verify any relevant interrupt enables and interrupts are cleared during initialization and re-enabled selectively as needed. | ⚪ N/A @c919feb4309f by review | No ISR-named function and no interrupt enable/mask operation exists in the component source. |
| 3.24 | Are RateGroup schedule calls non-blocking? | 🟢 YES @8c6b59f85f2c | `cpp/fprime/no-blocking-in-sched-handler` 0 findings |
| 3.25 | Verify no synchronous file access is done within a critical region (e.g. SchedIn) | 🟢 YES @8c6b59f85f2c | `cpp/fprime/no-file-access-in-critical` 0 findings |
| 3.26 | Verify that all loops and if/else statements are compound statements (i.e. always use brackets {}) | 🟢 YES @8c6b59f85f2c | `cpp/fprime/compound-statements` 0 findings |
| 3.27 | Verify that all divisions first check for small numbers (including zero) | 🟢 YES @8c6b59f85f2c | `cpp/fprime/division-guard` 0 findings<br>`cpp/fprime/float-division-guard` 0 findings |
| 3.28 | Verify all array accesses are checked to be within array index bounds | 🟠 NO @8c6b59f85f2c | `cpp/fprime/unchecked-array-index` Svc/Version/Version.cpp:55 Index version_slot is not checked against the array bounds before this access.<br>`cpp/fprime/unchecked-array-index` Svc/Version/Version.cpp:56 Index version_slot is not checked against the array bounds before this access.<br>`cpp/fprime/checking-parameter-values` 0 findings |
| 3.29 | Verify there are no function declarations within a function. | 🟢 YES @8c6b59f85f2c | `cpp/fprime/no-function-decl-in-function` 0 findings |
| 3.30 | Verify that the three expressions in all for statements only concern flow control | 🟢 YES @8c6b59f85f2c | `cpp/fprime/for-header-flow-control` 0 findings |
| 3.31 | Verify that there are no dependencies on signed integer overflow behavior | 🟢 YES @8c6b59f85f2c | `cpp/fprime/signed-overflow` 0 findings |
| 3.32 | Verify return values are used or voided otherwise. | 🟢 YES @8c6b59f85f2c | `cpp/fprime/jpl-c/checking-return-values` 0 findings |
| 3.33 | Verify units are incorporated into variable name, where applicable | ⚪ N/A @c919feb4309f by review | No variable, port argument, telemetry channel or command argument carries a physical quantity; sizes and counts are named as such. |
| 3.34 | Verify that all invariant numbers are in enums, static constexpr or #defines. Enums or static constexpr must be used unless #define is only way to specify constant. | 🟢 YES @8c6b59f85f2c | `cpp/fprime/magic-numbers` 0 findings<br>`cpp/fprime/define-constant` 0 findings |
| 3.35 | Verify no use of printf | 🟢 YES @8c6b59f85f2c | `cpp/fprime/no-printf` 0 findings |
| 3.36 | Does the component use platform independent standard data types (e.g. I32, F32 etc.) rather than primitive data types (e.g. int, float etc.)? | 🟢 YES @8c6b59f85f2c | `cpp/fprime/jpl-c/basic-int-types` 0 findings |
| 3.37 | Does the component pass static analysis? | 🟠 NO @8c6b59f85f2c | I4: Svc/Version/Version.cpp:99: [error] cpp/fprime/assert-on-untrusted-input: FW_ASSERT checks command argument version_type, which originates from the ground; validate and report instead.<br>I4: Svc/Version/Version.cpp:55: [medium] cpp/fprime/unchecked-array-index: Index version_slot is not checked against the array bounds before this access.<br>I4: Svc/Version/Version.cpp:56: [medium] cpp/fprime/unchecked-array-index: Index version_slot is not checked against the array bounds before this access. |
| 3.38 | Does the implementation address all component requirements and remains consistent with the documented design? | 🟢 YES @c919feb4309f by review |  |

## 4. Unit Testing

| # | Item | Status | Notes |
|---|------|--------|-------|
| 4.1 | Have all test output/results been published? | ⚫ UNCHECKED @8c6b59f85f2c | U1 not run: not done yet: no published unit-test artifacts given (--artifacts-dir) |
| 4.2 | Are all component unit test source dependencies listed in the CMakeLists.txt file for the component? | 🟢 YES @8c6b59f85f2c | U3 pass (3 dependency module(s) checked) |
| 4.3 | Have input data ranges been tested for boundary conditions? | 🟠 NO @c919feb4309f by review | No test exercises the custom-version slot limit or one past it. |
| 4.4 | Do the unit tests pass a memory leak check? | 🟢 YES @8c6b59f85f2c | U4 pass (1 unit-test executable(s) clean under LeakSanitizer) |
| 4.5 | Is there sufficient code coverage? | 🟠 NO @8c6b59f85f2c | U5: line coverage 69.75% is below the required threshold 80.00% |

## 5. Close-Out

| # | Item | Status | Notes |
|---|------|--------|-------|
| 5.1 | Verify no TBDs, TODOs or printfs in the code (no incomplete code). | 🟢 YES @8c6b59f85f2c | `cpp/fprime/incomplete-code` 0 findings<br>`cpp/fprime/no-printf` 0 findings |
| 5.2 | Verify that component can be instantiated, connected, and compiled along with the Topology for all applicable targets. | 🟢 YES @fb070d5c62dd overridden by reviewer | C1: component 'Version' is not instantiated in any topology FPP under TestDeploymentsProject/Ref<br>C1 not run: not done yet: no topology build performed by this run (pass --deployment with --build, or the process builds the deployment)<br>Instantiated through an imported subtopology: RefTopologyAc.hpp includes Svc/Version/Version.hpp; TestDeploymentsProject/Ref native build passed |
| 5.3 | Verify that the flight deployment with component instantiation/connections runs successfully on a hardware platform. Indicate hardware platform used for checkout in Notes. | 🟠 NO @8c6b59f85f2c | Human: Run the flight deployment that instantiates this component on the target hardware and record platform, deployment, commit, date, result and tester in docs/hardware-run.md (check C2 validates the record).<br>C2: no docs/hardware-run.md: record the hardware run (Platform, Deployment, Commit, Date, Result, Tester) |
| 5.4 | Update the SDD to accurately reflect the final state of the component. Add any additional design detail, including any known idiosyncrasies. | 🟠 NO @8c6b59f85f2c | D7 pass (3 port(s) checked)<br>D8: no command table in SDD (2 declared in FPP)<br>D8: no telemetry channel table in SDD (44 declared in FPP)<br>D8: no event table in SDD (4 declared in FPP)<br>D9: SDD does not state that Version is a passive component<br>D9: no External References table (Document \| Identifier \| Type \| Governs; a 'None' row waives), no cited datasheet/ICD/FDD, and no external-interfaces section<br>... 1 more |
| 5.5 | Validate that CI passes. | ⚫ UNCHECKED @8c6b59f85f2c | C3 not run: not done yet: CI status not consulted (needs the repository, the commit and GITHUB_TOKEN) |

## Hand-off

Review queue for the **closeout** stage (16 row(s)); record each with `fprime-auto-checklist decide`:

- **1.7** (read the tool's finding; override only if it is wrong) — 🟠 NO
- **2.1** (read the tool's finding; override only if it is wrong) — 🟠 NO
- **2.4** (read the tool's finding; override only if it is wrong) — 🟠 NO
- **2.10** (read the tool's finding; override only if it is wrong) — 🟠 NO
- **2.13** (read the tool's finding; override only if it is wrong) — 🟠 NO
- **2.15** (read the tool's finding; override only if it is wrong) — 🟠 NO
- **2.16** (read the tool's finding; override only if it is wrong) — 🟠 NO
- **3.1** (read the tool's finding; override only if it is wrong) — 🟠 NO
- **3.18** (read the tool's finding; override only if it is wrong) — 🟠 NO
- **3.28** (read the tool's finding; override only if it is wrong) — 🟠 NO
- **3.37** (read the tool's finding; override only if it is wrong) — 🟠 NO
- **4.1** (read the tool's finding; override only if it is wrong) — ⚫ UNCHECKED
- **4.5** (read the tool's finding; override only if it is wrong) — 🟠 NO
- **5.3** (read the tool's finding; override only if it is wrong [HW-RUN]) — 🟠 NO
- **5.4** (read the tool's finding; override only if it is wrong) — 🟠 NO
- **5.5** (read the tool's finding; override only if it is wrong) — ⚫ UNCHECKED
