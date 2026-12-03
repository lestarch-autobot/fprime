# F´ (F Prime) Component Development Checklist

**Component Name:** FpySequencer  
**Component Owner:** _[Owner Name]_  
**Component Contributors:** _[Contributor Names]_  
**Review Date:** 2026-12-03  
**Checklist Version:** 1.2.0

_Pre-filled by fprime-auto-checklist 0.2.2 for `Svc/FpySequencer` at `4e93f0d3eded`. 🟢 YES 28, 🟠 NO 26, ⚪ N/A 2, 🔵 REVIEW 11, ⚫ UNCHECKED 6._
_Section fingerprints (inputs each section judges): 1=bbcf87bfa0e6 2=8c6447e2b20b 3=3ceacc096751 4=61bebd0a5fea 5=22bd5c4fd290_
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
| 1.1 | Do requirements exist in the component SDD that define the component's expected operational behaviors? | 🔵 REVIEW @4e93f0d3eded | CL-6: Requirement coverage (1.1-1.6): read every requirement in the SDD and decide whether the aspect this item names (behavior, input data, output data, memory, hardware I/O, runtime performance) is constrained by at least one of them, or is explicitly declared not applicable with a rationale. Deciding which aspect a shall-statement constrains is a judgement; no column or keyword convention is imposed on the requirements table. R1-R6 (traceability of ports, commands, events, telemetry and parameters to requirements) and R8 (1.7) remain tool-checked. |
| 1.2 | Do requirements exist in the component SDD that define input data expected to be received and handled by the component? | 🔵 REVIEW @4e93f0d3eded | CL-6: Requirement coverage (1.1-1.6): read every requirement in the SDD and decide whether the aspect this item names (behavior, input data, output data, memory, hardware I/O, runtime performance) is constrained by at least one of them, or is explicitly declared not applicable with a rationale. Deciding which aspect a shall-statement constrains is a judgement; no column or keyword convention is imposed on the requirements table. R1-R6 (traceability of ports, commands, events, telemetry and parameters to requirements) and R8 (1.7) remain tool-checked. |
| 1.3 | Do requirements exist in the component SDD that define output data expected to be produced by the component? | 🔵 REVIEW @4e93f0d3eded | CL-6: Requirement coverage (1.1-1.6): read every requirement in the SDD and decide whether the aspect this item names (behavior, input data, output data, memory, hardware I/O, runtime performance) is constrained by at least one of them, or is explicitly declared not applicable with a rationale. Deciding which aspect a shall-statement constrains is a judgement; no column or keyword convention is imposed on the requirements table. R1-R6 (traceability of ports, commands, events, telemetry and parameters to requirements) and R8 (1.7) remain tool-checked. |
| 1.4 | Do requirements exist in the component SDD for all relevant memory usage constraints for the component? | 🔵 REVIEW @4e93f0d3eded | CL-6: Requirement coverage (1.1-1.6): read every requirement in the SDD and decide whether the aspect this item names (behavior, input data, output data, memory, hardware I/O, runtime performance) is constrained by at least one of them, or is explicitly declared not applicable with a rationale. Deciding which aspect a shall-statement constrains is a judgement; no column or keyword convention is imposed on the requirements table. R1-R6 (traceability of ports, commands, events, telemetry and parameters to requirements) and R8 (1.7) remain tool-checked. |
| 1.5 | Do requirements exist in the component SDD for all relevant hardware I/O usage constraints for the component? | 🔵 REVIEW @4e93f0d3eded | CL-6: Requirement coverage (1.1-1.6): read every requirement in the SDD and decide whether the aspect this item names (behavior, input data, output data, memory, hardware I/O, runtime performance) is constrained by at least one of them, or is explicitly declared not applicable with a rationale. Deciding which aspect a shall-statement constrains is a judgement; no column or keyword convention is imposed on the requirements table. R1-R6 (traceability of ports, commands, events, telemetry and parameters to requirements) and R8 (1.7) remain tool-checked. |
| 1.6 | Do requirements exist in the component SDD for all relevant runtime performance constraints for the component? | 🔵 REVIEW @4e93f0d3eded | CL-6: Requirement coverage (1.1-1.6): read every requirement in the SDD and decide whether the aspect this item names (behavior, input data, output data, memory, hardware I/O, runtime performance) is constrained by at least one of them, or is explicitly declared not applicable with a rationale. Deciding which aspect a shall-statement constrains is a judgement; no column or keyword convention is imposed on the requirements table. R1-R6 (traceability of ports, commands, events, telemetry and parameters to requirements) and R8 (1.7) remain tool-checked. |
| 1.7 | Does every requirement specify a verification method? | 🟢 YES @4e93f0d3eded | R8 pass (20 requirement(s) checked) |
| 1.8 | Are there any relevant external interface or functional requirements documented elsewhere such as ICDs/FDDs? If so, please specify in notes. | 🟢 YES @4e93f0d3eded | D9 pass (no failures concern this item) |

## 2. Design

| # | Item | Status | Notes |
|---|------|--------|-------|
| 2.1 | Is the high level component functionality documented/described in the SDD? | 🟠 NO @4e93f0d3eded | SDD: docs/sdd.md graded bronze; silver or better required (filled intro + sections) |
| 2.2 | Is the component block diagram documented in the SDD and consistent with the FPP model? | 🟠 NO @4e93f0d3eded | D9: no block diagram (add an image, a mermaid graph/flowchart, or an ASCII-art block under a design heading) |
| 2.3 | Is the component port table documented in the SDD and consistent with the FPP model? | 🟠 NO @4e93f0d3eded | D7: no port table in SDD (table with Port and Kind/Type columns) |
| 2.4 | Are the component input port behaviors described in the SDD? | 🟠 NO @4e93f0d3eded | D10: input port 'cmdResponseIn' is not described in SDD prose (only in a table, or absent)<br>D10: input port 'pingIn' is not described in SDD prose (only in a table, or absent)<br>D10: input port 'checkTimers' is not described in SDD prose (only in a table, or absent)<br>D10: input port 'tlmWrite' is not described in SDD prose (only in a table, or absent)<br>D10: input port 'seqCancelIn' is not described in SDD prose (only in a table, or absent) |
| 2.5 | Are the component input port handlers defined? | 🟢 YES @4e93f0d3eded | D1 pass (6 input port(s) checked) |
| 2.6 | Are the component command handlers defined? | 🟢 YES @4e93f0d3eded | D2 pass (12 command(s) checked) |
| 2.7 | Are the component sequence diagrams documented? | 🟠 NO @4e93f0d3eded | D9: no sequence diagram (add a mermaid sequenceDiagram, or state 'Sequence diagrams: N/A' with rationale) |
| 2.8 | Are component state machines and use-cases described in the SDD? | 🟠 NO @4e93f0d3eded | D9: state machine 'SequencerStateMachine' is not described in the SDD<br>D9: no use-case / behavior section heading in the SDD |
| 2.9 | Are the state machine actions defined? | 🟠 NO @4e93f0d3eded | D3: state machine 'SequencerStateMachine' action 'signalEntered' has no 'action_signalEntered' implementation<br>D3: state machine 'SequencerStateMachine' action 'setSequenceFilePath' has no 'action_setSequenceFilePath' implementation<br>D3: state machine 'SequencerStateMachine' action 'setSequenceBlockState' has no 'action_setSequenceBlockState' implementation<br>D3: state machine 'SequencerStateMachine' action 'setSequenceArguments' has no 'action_setSequenceArguments' implementation<br>D3: state machine 'SequencerStateMachine' action 'validate' has no 'action_validate' implementation<br>D3: state machine 'SequencerStateMachine' action 'report_seqSucceeded' has no 'action_report_seqSucceeded' implementation<br>... 21 more |
| 2.10 | Are component commands, telemetry, events and parameters documented in the SDD (and consistent with the FPP model)? | 🟠 NO @4e93f0d3eded | D8: no command table in SDD (12 declared in FPP)<br>D8: no telemetry channel table in SDD (22 declared in FPP)<br>D8: no event table in SDD (48 declared in FPP)<br>D8: no parameter table in SDD (2 declared in FPP) |
| 2.11 | Are component data products documented and consistent with the FPP model? | 🟢 YES @4e93f0d3eded | D8 pass (no failures concern this item) |
| 2.12 | Are all data product containers assigned a default priority? | ⚪ N/A @4e93f0d3eded | D4: no data product containers declared |
| 2.13 | Does each component port in the FPP model have a known/planned use-case? | 🟠 NO @4e93f0d3eded | R6: port 'cmdResponseIn' has no requirement referencing it (add a requirement mentioning 'cmdResponseIn')<br>R6: port 'pingIn' has no requirement referencing it (add a requirement mentioning 'pingIn')<br>R6: port 'checkTimers' has no requirement referencing it (add a requirement mentioning 'checkTimers')<br>R6: port 'tlmWrite' has no requirement referencing it (add a requirement mentioning 'tlmWrite')<br>R6: port 'seqRunIn' has no requirement referencing it (add a requirement mentioning 'seqRunIn')<br>R6: port 'seqCancelIn' has no requirement referencing it (add a requirement mentioning 'seqCancelIn')<br>... 12 more |
| 2.14 | Are port directions and types as expected? | 🟠 NO @4e93f0d3eded | D7: no port table in SDD (table with Port and Kind/Type columns) |
| 2.15 | Is the component type as expected (passive, queued or active)? | 🟠 NO @4e93f0d3eded | D9: SDD does not state that FpySequencer is an active component |
| 2.16 | Are all the component requirements mapped to design description and/or artifacts? | 🟠 NO @4e93f0d3eded | D5: requirement 'FPY-SEQ-005' (Svc/FpySequencer/docs/sdd.md:25) is not mapped to any design artifact (add a Design column entry or reference it in a design section)<br>D5: requirement 'FPY-SEQ-006' (Svc/FpySequencer/docs/sdd.md:26) is not mapped to any design artifact (add a Design column entry or reference it in a design section)<br>D5: requirement 'FPY-SEQ-011' (Svc/FpySequencer/docs/sdd.md:31) is not mapped to any design artifact (add a Design column entry or reference it in a design section)<br>D5: requirement 'FPY-SEQ-012' (Svc/FpySequencer/docs/sdd.md:32) is not mapped to any design artifact (add a Design column entry or reference it in a design section)<br>D5: requirement 'FPY-SEQ-013' (Svc/FpySequencer/docs/sdd.md:33) is not mapped to any design artifact (add a Design column entry or reference it in a design section)<br>D5: requirement 'FPY-SEQ-014' (Svc/FpySequencer/docs/sdd.md:34) is not mapped to any design artifact (add a Design column entry or reference it in a design section)<br>... 1 more |
| 2.17 | Does the component FPP compile and generate auto-code? | 🟢 YES @4e93f0d3eded | D6 pass (8 FPP file(s) checked) |

## 3. Implementation

| # | Item | Status | Notes |
|---|------|--------|-------|
| 3.1 | Are all component source dependencies listed in the CMakeLists.txt file for the component? | 🟠 NO @4e93f0d3eded | I1: dependency 'Fw/Com' (from #include "Fw/Com/ComPacket.hpp") is not declared in CMakeLists.txt (add it to DEPENDS as Fw_Com)<br>I1: dependency 'Fw/Prm' (from #include "Fw/Prm/ParamValid.hpp") is not declared in CMakeLists.txt (add it to DEPENDS as Fw_Prm)<br>I1: dependency 'Fw/Time' (from #include "Fw/Time/Time.hpp") is not declared in CMakeLists.txt (add it to DEPENDS as Fw_Time)<br>I1: dependency 'Os' (from #include "Os/File.hpp") is not declared in CMakeLists.txt (add it to DEPENDS as Os)<br>I1: dependency 'Utils/Hash' (from #include "Utils/Hash/Hash.hpp") is not declared in CMakeLists.txt (add it to DEPENDS as Utils_Hash) |
| 3.2 | Does the component compile without warnings for all required targets? | 🟢 YES @4e93f0d3eded | I2 pass (1 log(s) scanned) |
| 3.3 | Are all loops properly terminated/bounded? | 🟢 YES @4e93f0d3eded | `cpp/fprime/jpl-c/loop-bounds` 0 findings |
| 3.4 | Has gating been provided for any potential cyclic error/status messages (e.g. log messages, events)? | 🟢 YES @4e93f0d3eded | `cpp/fprime/unthrottled-cyclic-event` 0 findings |
| 3.5 | Do all switch statements have a break after each case and terminate with a default case? | 🟠 NO @4e93f0d3eded | `cpp/fprime/switch-default` Svc/FpySequencer/FpySequencerRunState.cpp:66 This switch statement does not have a default case.<br>`cpp/fprime/switch-default` Svc/FpySequencer/FpySequencerRunState.cpp:501 This switch statement does not have a default case.<br>`cpp/fprime/switch-case-fallthrough` 0 findings |
| 3.6 | Verify all non-empty case statements that fall through to the following case statement are explicitly commented as such | 🟢 YES @4e93f0d3eded | `cpp/fprime/switch-case-fallthrough` 0 findings |
| 3.7 | Are all variables locally defined unless global or specific visibility is required? | 🟢 YES @4e93f0d3eded | `cpp/fprime/global-mutable-variable` 0 findings |
| 3.8 | Are all class members defined appropriately using private, public and protected keywords? | 🟠 NO @4e93f0d3eded | `cpp/fprime/public-data-member` Svc/FpySequencer/FpySequencer.hpp:92 Data member bytes of class Stack is public; consider making it private or protected.<br>`cpp/fprime/public-data-member` Svc/FpySequencer/FpySequencer.hpp:94 Data member size of class Stack is public; consider making it private or protected.<br>`cpp/fprime/public-data-member` Svc/FpySequencer/FpySequencer.hpp:97 Data member currentFrameStart of class Stack is public; consider making it private or protected. |
| 3.9 | Verify that no floating point expressions are tested for equality/inequality | 🟠 NO @4e93f0d3eded | `cpp/fprime/float-equality` Svc/FpySequencer/FpySequencerDirectives.cpp:740 Floating-point values are compared with ==; compare against a tolerance instead.<br>`cpp/fprime/float-equality` Svc/FpySequencer/FpySequencerDirectives.cpp:751 Floating-point values are compared with !=; compare against a tolerance instead.<br>`cpp/fprime/float-equality` Svc/FpySequencer/FpySequencerDirectives.cpp:1101 Floating-point values are compared with ==; compare against a tolerance instead. |
| 3.10 | Is the precision of floating point numbers sufficient to ensure accuracy and floating-point equivalence is evaluated with margin (i.e. safe floating-point usage), and is not used in a loop control? | 🟠 NO @4e93f0d3eded | `cpp/fprime/float-narrowing` 0 findings<br>`cpp/fprime/float-loop-control` 0 findings<br>`cpp/fprime/float-equality` Svc/FpySequencer/FpySequencerDirectives.cpp:740 Floating-point values are compared with ==; compare against a tolerance instead.<br>`cpp/fprime/float-equality` Svc/FpySequencer/FpySequencerDirectives.cpp:751 Floating-point values are compared with !=; compare against a tolerance instead.<br>`cpp/fprime/float-equality` Svc/FpySequencer/FpySequencerDirectives.cpp:1101 Floating-point values are compared with ==; compare against a tolerance instead. |
| 3.11 | Are all variables initialized before use? | 🟢 YES @4e93f0d3eded | `cpp/fprime/uninitialized-member` 0 findings<br>`cpp/uninitialized-local` 0 findings |
| 3.12 | Are the priorities of all data products produced by the component configurable via command(s) or parameter(s)? | ⚪ N/A @4e93f0d3eded | I3: no data product containers declared |
| 3.13 | Are all commands acknowledged with success/failure? | 🟠 NO @4e93f0d3eded | `cpp/fprime/command-response` Svc/FpySequencer/FpySequencer.cpp:79 Command handler RUN_ARGS_cmdHandler has a path that neither calls cmdResponse_out nor saves opCode and cmdSeq into member variables read by a deferred cmdResponse_out call.<br>`cpp/fprime/command-response` Svc/FpySequencer/FpySequencer.cpp:120 Command handler VALIDATE_ARGS_cmdHandler has a path that neither calls cmdResponse_out nor saves opCode and cmdSeq into member variables read by a deferred cmdResponse_out call.<br>`cpp/fprime/command-response` Svc/FpySequencer/FpySequencer.cpp:141 Command handler RUN_VALIDATED_cmdHandler has a path that neither calls cmdResponse_out nor saves opCode and cmdSeq into member variables read by a deferred cmdResponse_out call. |
| 3.14 | Do all validation failure cases for port and command handlers include a return statement to avoid unintended code execution beyond validation failures? | 🟢 YES @4e93f0d3eded | `cpp/fprime/validation-failure-return` 0 findings |
| 3.15 | Are all internal port interfaces invoked via the auto-coded internal port invoke() function? | 🟢 YES @4e93f0d3eded | `cpp/fprime/internal-port-invoke` 0 findings |
| 3.16 | All pointer arguments to functions are checked to be not nullptr using FW_ASSERT | 🟢 YES @4e93f0d3eded | `cpp/fprime/checking-parameter-values` 0 findings |
| 3.17 | Assumptions on software state are validated using FW_ASSERT. | 🟠 NO @4e93f0d3eded | `cpp/fprime/jpl-c/use-of-assertions-density` Svc/FpySequencer/FpySequencerStateMachine.cpp:85 All functions of more than 10 lines should have at least one assertion, unless they handle errors by returning a status enum or bool, or by emitting a WARNING/FATAL event. |
| 3.18 | Assertions shall not be used to validate state that could be dependent on hardware or user input. | 🟢 YES @4e93f0d3eded | `cpp/fprime/assert-on-untrusted-input` 0 findings |
| 3.19 | Verify all ISR code is free of floating point operations | 🟢 YES @4e93f0d3eded | `cpp/fprime/no-float-in-isr` 0 findings |
| 3.20 | Has the ISR code been optimized to minimize length/execution time? | 🟢 YES @4e93f0d3eded | `cpp/fprime/isr-complexity` 0 findings |
| 3.21 | Verify any software state that's expected upon receive of an interrupt is configured prior to enabling/setting conditions that would allow the interrupt to trigger. | 🔵 REVIEW @4e93f0d3eded | CL-1: ISR state before enable (3.21): for every ISR-named function (*_isr, *interrupt_handler*, *_irq*) find the code that enables its interrupt; every variable the ISR reads or writes must be assigned on a path that completes before that enable call. |
| 3.22 | Verify there are no blocking operations in ISRs | 🟢 YES @4e93f0d3eded | `cpp/fprime/no-blocking-in-isr` 0 findings |
| 3.23 | Verify any relevant interrupt enables and interrupts are cleared during initialization and re-enabled selectively as needed. | 🔵 REVIEW @4e93f0d3eded | CL-2: Interrupt enables cleared at init (3.23): in the constructor/init/configure/preamble, interrupt-enable bits must be explicitly cleared or masked before peripheral configuration, not assumed clear from reset. |
| 3.24 | Are RateGroup schedule calls non-blocking? | 🟢 YES @4e93f0d3eded | `cpp/fprime/no-blocking-in-sched-handler` 0 findings |
| 3.25 | Verify no synchronous file access is done within a critical region (e.g. SchedIn) | 🟢 YES @4e93f0d3eded | `cpp/fprime/no-file-access-in-critical` 0 findings |
| 3.26 | Verify that all loops and if/else statements are compound statements (i.e. always use brackets {}) | 🟢 YES @4e93f0d3eded | `cpp/fprime/compound-statements` 0 findings |
| 3.27 | Verify that all divisions first check for small numbers (including zero) | 🟠 NO @4e93f0d3eded | `cpp/fprime/division-guard` 0 findings<br>`cpp/fprime/float-division-guard` Svc/FpySequencer/FpySequencerDirectives.cpp:1064 The floating-point divisor rhs is not checked against zero (or a minimum magnitude) before this division. |
| 3.28 | Verify all array accesses are checked to be within array index bounds | 🟠 NO @4e93f0d3eded | `cpp/fprime/unchecked-array-index` Svc/FpySequencer/FpySequencerDirectives.cpp:1836 Index returnValOffset is not checked against the array bounds before this access.<br>`cpp/fprime/unchecked-array-index` Svc/FpySequencer/FpySequencerStack.cpp:143 Index size is not checked against the array bounds before this access.<br>`cpp/fprime/checking-parameter-values` 0 findings |
| 3.29 | Verify there are no function declarations within a function. | 🟢 YES @4e93f0d3eded | `cpp/fprime/no-function-decl-in-function` 0 findings |
| 3.30 | Verify that the three expressions in all for statements only concern flow control | 🟢 YES @4e93f0d3eded | `cpp/fprime/for-header-flow-control` 0 findings |
| 3.31 | Verify that there are no dependencies on signed integer overflow behavior | 🟢 YES @4e93f0d3eded | `cpp/fprime/signed-overflow` 0 findings |
| 3.32 | Verify return values are used or voided otherwise. | 🟢 YES @4e93f0d3eded | `cpp/fprime/jpl-c/checking-return-values` 0 findings |
| 3.33 | Verify units are incorporated into variable name, where applicable | 🔵 REVIEW @4e93f0d3eded | CL-3: Units in names (3.33): every variable, member, parameter, telemetry channel and command argument carrying a physical quantity must encode its unit in the name (timeoutMs, angleRad, sizeBytes) or in an FPP annotation. |
| 3.34 | Verify that all invariant numbers are in enums, static constexpr or #defines. Enums or static constexpr must be used unless #define is only way to specify constant. | 🟠 NO @4e93f0d3eded | `cpp/fprime/magic-numbers` Svc/FpySequencer/FpySequencer.cpp:358 Magic number 0xFFFF0000; consider a named constant (enum, static constexpr, or #define).<br>`cpp/fprime/define-constant` 0 findings |
| 3.35 | Verify no use of printf | 🟢 YES @4e93f0d3eded | `cpp/fprime/no-printf` 0 findings |
| 3.36 | Does the component use platform independent standard data types (e.g. I32, F32 etc.) rather than primitive data types (e.g. int, float etc.)? | 🟢 YES @4e93f0d3eded | `cpp/fprime/jpl-c/basic-int-types` 0 findings |
| 3.37 | Does the component pass static analysis? | 🟠 NO @4e93f0d3eded | I4: Svc/FpySequencer/FpySequencer.cpp:79: [medium] cpp/fprime/command-response: Command handler RUN_ARGS_cmdHandler has a path that neither calls cmdResponse_out nor saves opCode and cmdSeq into member variables read by a deferred cmdResponse_out call.<br>I4: Svc/FpySequencer/FpySequencer.cpp:120: [medium] cpp/fprime/command-response: Command handler VALIDATE_ARGS_cmdHandler has a path that neither calls cmdResponse_out nor saves opCode and cmdSeq into member variables read by a deferred cmdResponse_out call.<br>I4: Svc/FpySequencer/FpySequencer.cpp:141: [medium] cpp/fprime/command-response: Command handler RUN_VALIDATED_cmdHandler has a path that neither calls cmdResponse_out nor saves opCode and cmdSeq into member variables read by a deferred cmdResponse_out call.<br>I4: Svc/FpySequencer/FpySequencerDirectives.cpp:1064: [medium] cpp/fprime/float-division-guard: The floating-point divisor rhs is not checked against zero (or a minimum magnitude) before this division.<br>I4: Svc/FpySequencer/FpySequencerDirectives.cpp:740: [medium] cpp/fprime/float-equality: Floating-point values are compared with ==; compare against a tolerance instead.<br>I4: Svc/FpySequencer/FpySequencerDirectives.cpp:751: [medium] cpp/fprime/float-equality: Floating-point values are compared with !=; compare against a tolerance instead.<br>... 5 more |
| 3.38 | Does the implementation address all component requirements and remains consistent with the documented design? | 🔵 REVIEW @4e93f0d3eded | CL-4: Implementation matches requirements and design (3.38): for each requirement row locate the handler(s) that satisfy it and confirm the behaviour including each error path the SDD describes; report requirements with no implementing code and handler behaviour the SDD does not describe. |

## 4. Unit Testing

| # | Item | Status | Notes |
|---|------|--------|-------|
| 4.1 | Have all test output/results been published? | ⚫ UNCHECKED @4e93f0d3eded | U1 not run: not done yet: no published unit-test artifacts given (--artifacts-dir) |
| 4.2 | Are all component unit test source dependencies listed in the CMakeLists.txt file for the component? | 🟠 NO @4e93f0d3eded | U3: unit-test dependency 'Fw/Com' (from #include "Fw/Com/ComPacket.hpp") is not declared in the module's CMake files (add it to UT_DEPENDS/DEPENDS)<br>U3: unit-test dependency 'Fw/Types' (from #include "Fw/Types/MallocAllocator.hpp") is not declared in the module's CMake files (add it to UT_DEPENDS/DEPENDS)<br>U3: unit-test dependency 'Os' (from #include "Os/FileSystem.hpp") is not declared in the module's CMake files (add it to UT_DEPENDS/DEPENDS) |
| 4.3 | Have input data ranges been tested for boundary conditions? | 🔵 REVIEW @4e93f0d3eded | CL-5: Boundary tests (4.3): for each bounded quantity (array sizes, FW_ASSERT limits, configuration constants, command-argument ranges, queue depths) a unit test must exercise the limit value and one past it. |
| 4.4 | Do the unit tests pass a memory leak check? | ⚫ UNCHECKED @4e93f0d3eded | U4 not run: not done yet: the leak check (unit-test executable under LeakSanitizer/valgrind) has not been run |
| 4.5 | Is there sufficient code coverage? | ⚫ UNCHECKED @4e93f0d3eded | U5 not run: not done yet: no coverage/summary.txt; 'fprime-util check --coverage' has not been run for the module |

## 5. Close-Out

| # | Item | Status | Notes |
|---|------|--------|-------|
| 5.1 | Verify no TBDs, TODOs or printfs in the code (no incomplete code). | 🟠 NO @4e93f0d3eded | `cpp/fprime/incomplete-code` Svc/FpySequencer/FpySequencer.cpp:580 Comment contains the incomplete-code marker TODO.<br>`cpp/fprime/incomplete-code` Svc/FpySequencer/FpySequencerDirectives.cpp:48 Comment contains the incomplete-code marker TODO.<br>`cpp/fprime/incomplete-code` Svc/FpySequencer/FpySequencerValidationState.cpp:225 Comment contains the incomplete-code marker TODO.<br>`cpp/fprime/no-printf` 0 findings |
| 5.2 | Verify that component can be instantiated, connected, and compiled along with the Topology for all applicable targets. | ⚫ UNCHECKED @4e93f0d3eded | C1 not run: not done yet: no topology build performed by this run (pass --deployment with --build, or the process builds the deployment) |
| 5.3 | Verify that the flight deployment with component instantiation/connections runs successfully on a hardware platform. Indicate hardware platform used for checkout in Notes. | ⚫ UNCHECKED @4e93f0d3eded | C3 not run: not done yet: CI status not consulted (needs the repository, the commit and GITHUB_TOKEN)<br>CI passing counts as the hardware run (project policy, --hardware-from-ci). |
| 5.4 | Update the SDD to accurately reflect the final state of the component. Add any additional design detail, including any known idiosyncrasies. | 🟠 NO @4e93f0d3eded | D7: no port table in SDD (table with Port and Kind/Type columns)<br>D8: no command table in SDD (12 declared in FPP)<br>D8: no telemetry channel table in SDD (22 declared in FPP)<br>D8: no event table in SDD (48 declared in FPP)<br>D8: no parameter table in SDD (2 declared in FPP)<br>D9: no block diagram (add an image, a mermaid graph/flowchart, or an ASCII-art block under a design heading)<br>... 6 more |
| 5.5 | Validate that CI passes. | ⚫ UNCHECKED @4e93f0d3eded | C3 not run: not done yet: CI status not consulted (needs the repository, the commit and GITHUB_TOKEN) |

## Hand-off

Review queue for the **closeout** stage (43 row(s)); record each with `fprime-auto-checklist decide`:

- **1.1** (review [CL-6]) — 🔵 REVIEW
- **1.2** (review [CL-6]) — 🔵 REVIEW
- **1.3** (review [CL-6]) — 🔵 REVIEW
- **1.4** (review [CL-6]) — 🔵 REVIEW
- **1.5** (review [CL-6]) — 🔵 REVIEW
- **1.6** (review [CL-6]) — 🔵 REVIEW
- **2.1** (read the tool's finding; override only if it is wrong) — 🟠 NO
- **2.2** (read the tool's finding; override only if it is wrong) — 🟠 NO
- **2.3** (read the tool's finding; override only if it is wrong) — 🟠 NO
- **2.4** (read the tool's finding; override only if it is wrong) — 🟠 NO
- **2.7** (read the tool's finding; override only if it is wrong) — 🟠 NO
- **2.8** (read the tool's finding; override only if it is wrong) — 🟠 NO
- **2.9** (read the tool's finding; override only if it is wrong) — 🟠 NO
- **2.10** (read the tool's finding; override only if it is wrong) — 🟠 NO
- **2.13** (read the tool's finding; override only if it is wrong) — 🟠 NO
- **2.14** (read the tool's finding; override only if it is wrong) — 🟠 NO
- **2.15** (read the tool's finding; override only if it is wrong) — 🟠 NO
- **2.16** (read the tool's finding; override only if it is wrong) — 🟠 NO
- **3.1** (read the tool's finding; override only if it is wrong) — 🟠 NO
- **3.5** (read the tool's finding; override only if it is wrong) — 🟠 NO
- **3.8** (read the tool's finding; override only if it is wrong) — 🟠 NO
- **3.9** (read the tool's finding; override only if it is wrong) — 🟠 NO
- **3.10** (read the tool's finding; override only if it is wrong) — 🟠 NO
- **3.13** (read the tool's finding; override only if it is wrong) — 🟠 NO
- **3.17** (read the tool's finding; override only if it is wrong) — 🟠 NO
- **3.21** (review [CL-1]) — 🔵 REVIEW
- **3.23** (review [CL-2]) — 🔵 REVIEW
- **3.27** (read the tool's finding; override only if it is wrong) — 🟠 NO
- **3.28** (read the tool's finding; override only if it is wrong) — 🟠 NO
- **3.33** (review [CL-3]) — 🔵 REVIEW
- **3.34** (read the tool's finding; override only if it is wrong) — 🟠 NO
- **3.37** (read the tool's finding; override only if it is wrong) — 🟠 NO
- **3.38** (review [CL-4]) — 🔵 REVIEW
- **4.1** (read the tool's finding; override only if it is wrong) — ⚫ UNCHECKED
- **4.2** (read the tool's finding; override only if it is wrong) — 🟠 NO
- **4.3** (review [CL-5]) — 🔵 REVIEW
- **4.4** (read the tool's finding; override only if it is wrong) — ⚫ UNCHECKED
- **4.5** (read the tool's finding; override only if it is wrong) — ⚫ UNCHECKED
- **5.1** (read the tool's finding; override only if it is wrong) — 🟠 NO
- **5.2** (read the tool's finding; override only if it is wrong) — ⚫ UNCHECKED
- **5.3** (read the tool's finding; override only if it is wrong [HW-RUN]) — ⚫ UNCHECKED
- **5.4** (read the tool's finding; override only if it is wrong) — 🟠 NO
- **5.5** (read the tool's finding; override only if it is wrong) — ⚫ UNCHECKED
