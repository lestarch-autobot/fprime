# F´ (F Prime) Component Development Checklist

**Component Name:** CfdpManager  
**Component Owner:** _[Owner Name]_  
**Component Contributors:** _[Contributor Names]_  
**Review Date:** 2026-12-10  
**Checklist Version:** 1.2.0

_Pre-filled by fprime-auto-checklist 0.2.2 for `Svc/Ccsds/CfdpManager` at `c919feb4309f`. 🟢 YES 42, 🟠 NO 22, ⚪ N/A 7, 🔵 REVIEW 0, ⚫ UNCHECKED 2._
_Section fingerprints (inputs each section judges): 1=9f2847814f8f 2=a22ba334e2d5 3=2e2a559ee6ba 4=7cd12e56164c 5=e67e8303d660_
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
| 1.4 | Do requirements exist in the component SDD for all relevant memory usage constraints for the component? | 🟠 NO @c919feb4309f by review | CFDP-005/014 name configurable channels and path size but no requirement bounds transaction, chunk or PDU buffer memory. Tracked in lestarch-autobot/fprime#511. |
| 1.5 | Do requirements exist in the component SDD for all relevant hardware I/O usage constraints for the component? | ⚪ N/A @c919feb4309f by review | No hardware port or driver in the FPP model. |
| 1.6 | Do requirements exist in the component SDD for all relevant runtime performance constraints for the component? | 🟠 NO @c919feb4309f by review | CFDP-015 fixes the 1 Hz timer cycle but no requirement bounds work per cycle or PDU throughput; add one or state N/A in the SDD. Tracked in lestarch-autobot/fprime#511. |
| 1.7 | Does every requirement specify a verification method? | 🟢 YES @c919feb4309f | R8 pass (16 requirement(s) checked) |
| 1.8 | Are there any relevant external interface or functional requirements documented elsewhere such as ICDs/FDDs? If so, please specify in notes. | 🟢 YES @c919feb4309f | D9 pass (no failures concern this item) |

## 2. Design

| # | Item | Status | Notes |
|---|------|--------|-------|
| 2.1 | Is the high level component functionality documented/described in the SDD? | 🟢 YES @c919feb4309f | SDD pass (tier gold) |
| 2.2 | Is the component block diagram documented in the SDD and consistent with the FPP model? | 🟢 YES @c919feb4309f | D9 pass (no failures concern this item) |
| 2.3 | Is the component port table documented in the SDD and consistent with the FPP model? | 🟠 NO @c919feb4309f | D7: port 'bufferAllocate' is documented with type 'output array[N]' but FPP declares Fw.BufferGet<br>D7: port 'bufferDeallocate' is documented with type 'output array[N]' but FPP declares Fw.BufferSend<br>D7: port 'dataIn' is documented with type 'async input array[N]' but FPP declares Fw.BufferSend<br>D7: port 'dataInReturn' is documented with type 'output array[N]' but FPP declares Fw.BufferSend<br>D7: port 'dataOut' is documented with type 'output array[N]' but FPP declares Fw.BufferSend<br>D7: port 'dataReturnIn' is documented with type 'async input array[N]' but FPP declares Fw.BufferSend<br>... 5 more |
| 2.4 | Are the component input port behaviors described in the SDD? | 🟢 YES @c919feb4309f | D10 pass (5 input port(s) checked) |
| 2.5 | Are the component input port handlers defined? | 🟢 YES @c919feb4309f | D1 pass (5 input port(s) checked) |
| 2.6 | Are the component command handlers defined? | 🟢 YES @c919feb4309f | D2 pass (9 command(s) checked) |
| 2.7 | Are the component sequence diagrams documented? | 🟢 YES @c919feb4309f | D9 pass (no failures concern this item) |
| 2.8 | Are component state machines and use-cases described in the SDD? | 🟢 YES @c919feb4309f | D9 pass (no failures concern this item) |
| 2.9 | Are the state machine actions defined? | ⚪ N/A @c919feb4309f | D3: no state machines declared |
| 2.10 | Are component commands, telemetry, events and parameters documented in the SDD (and consistent with the FPP model)? | 🟠 NO @c919feb4309f | D8: no command table in SDD (9 declared in FPP)<br>D8: telemetry channel 'ChannelTelemetry' is missing from the SDD telemetry channel table<br>D8: event 'RxFileDataOutOfBounds' is missing from the SDD event table |
| 2.11 | Are component data products documented and consistent with the FPP model? | 🟢 YES @c919feb4309f | D8 pass (no failures concern this item) |
| 2.12 | Are all data product containers assigned a default priority? | ⚪ N/A @c919feb4309f | D4: no data product containers declared |
| 2.13 | Does each component port in the FPP model have a known/planned use-case? | 🟢 YES @c919feb4309f | R6 pass (11 port(s) traced against 16 requirement(s); 11 covered by companion/SDD evidence)<br>D10 pass (5 input port(s) checked) |
| 2.14 | Are port directions and types as expected? | 🟠 NO @c919feb4309f | D7: port 'bufferAllocate' is documented with type 'output array[N]' but FPP declares Fw.BufferGet<br>D7: port 'bufferDeallocate' is documented with type 'output array[N]' but FPP declares Fw.BufferSend<br>D7: port 'dataIn' is documented with type 'async input array[N]' but FPP declares Fw.BufferSend<br>D7: port 'dataInReturn' is documented with type 'output array[N]' but FPP declares Fw.BufferSend<br>D7: port 'dataOut' is documented with type 'output array[N]' but FPP declares Fw.BufferSend<br>D7: port 'dataReturnIn' is documented with type 'async input array[N]' but FPP declares Fw.BufferSend<br>... 5 more |
| 2.15 | Is the component type as expected (passive, queued or active)? | 🟢 YES @c919feb4309f | D9 pass (no failures concern this item) |
| 2.16 | Are all the component requirements mapped to design description and/or artifacts? | 🟠 NO @c919feb4309f | D5: requirement 'CFDP-001' (Svc/Ccsds/CfdpManager/docs/sdd.md:757) is not mapped to any design artifact (add a Design column entry or reference it in a design section)<br>D5: requirement 'CFDP-003' (Svc/Ccsds/CfdpManager/docs/sdd.md:759) is not mapped to any design artifact (add a Design column entry or reference it in a design section)<br>D5: requirement 'CFDP-004' (Svc/Ccsds/CfdpManager/docs/sdd.md:760) is not mapped to any design artifact (add a Design column entry or reference it in a design section)<br>D5: requirement 'CFDP-006' (Svc/Ccsds/CfdpManager/docs/sdd.md:762) is not mapped to any design artifact (add a Design column entry or reference it in a design section)<br>D5: requirement 'CFDP-014' (Svc/Ccsds/CfdpManager/docs/sdd.md:770) is not mapped to any design artifact (add a Design column entry or reference it in a design section)<br>D5: requirement 'CFDP-016' (Svc/Ccsds/CfdpManager/docs/sdd.md:772) is not mapped to any design artifact (add a Design column entry or reference it in a design section) |
| 2.17 | Does the component FPP compile and generate auto-code? | 🟢 YES @c919feb4309f | D6 pass (6 FPP file(s) checked) |

## 3. Implementation

| # | Item | Status | Notes |
|---|------|--------|-------|
| 3.1 | Are all component source dependencies listed in the CMakeLists.txt file for the component? | 🟠 NO @c919feb4309f | I1: dependency 'Fw' (from #include "Fw/FPrimeBasicTypes.hpp") is not declared in CMakeLists.txt (add it to DEPENDS as Fw)<br>I1: dependency 'Fw/Buffer' (from #include "Fw/Buffer/Buffer.hpp") is not declared in CMakeLists.txt (add it to DEPENDS as Fw_Buffer)<br>I1: dependency 'Fw/Com' (from #include "Fw/Com/ComPacket.hpp") is not declared in CMakeLists.txt (add it to DEPENDS as Fw_Com)<br>I1: dependency 'Fw/Prm' (from #include "Fw/Prm/ParamValid.hpp") is not declared in CMakeLists.txt (add it to DEPENDS as Fw_Prm)<br>I1: dependency 'Os' (from #include "Os/QueueString.hpp") is not declared in CMakeLists.txt (add it to DEPENDS as Os) |
| 3.2 | Does the component compile without warnings for all required targets? | 🟢 YES @c919feb4309f | I2 pass (1 target(s) built) |
| 3.3 | Are all loops properly terminated/bounded? | 🟠 NO @c919feb4309f | `cpp/fprime/jpl-c/loop-bounds` Svc/Ccsds/CfdpManager/Channel.cpp:799 The loop counter num_ts is not always incremented in the loop body.<br>`cpp/fprime/jpl-c/loop-bounds` Svc/Ccsds/CfdpManager/Channel.cpp:911 This loop does not have a fixed bound.<br>`cpp/fprime/jpl-c/loop-bounds` Svc/Ccsds/CfdpManager/Chunk.cpp:199 The loop counter count is not always decremented in the loop body.<br>`cpp/fprime/jpl-c/loop-bounds` Svc/Ccsds/CfdpManager/Engine.cpp:135 This loop does not have a fixed bound.<br>`cpp/fprime/jpl-c/loop-bounds` Svc/Ccsds/CfdpManager/Engine.cpp:506 This loop does not have a fixed bound.<br>`cpp/fprime/jpl-c/loop-bounds` Svc/Ccsds/CfdpManager/Engine.cpp:523 This loop does not have a fixed bound.<br>... 5 more |
| 3.4 | Has gating been provided for any potential cyclic error/status messages (e.g. log messages, events)? | 🟢 YES @c919feb4309f | `cpp/fprime/unthrottled-cyclic-event` 0 findings |
| 3.5 | Do all switch statements have a break after each case and terminate with a default case? | 🟢 YES @c919feb4309f | `cpp/fprime/switch-default` 0 findings<br>`cpp/fprime/switch-case-fallthrough` 0 findings |
| 3.6 | Verify all non-empty case statements that fall through to the following case statement are explicitly commented as such | 🟢 YES @c919feb4309f | `cpp/fprime/switch-case-fallthrough` 0 findings |
| 3.7 | Are all variables locally defined unless global or specific visibility is required? | 🟢 YES @c919feb4309f | `cpp/fprime/global-mutable-variable` 0 findings |
| 3.8 | Are all class members defined appropriately using private, public and protected keywords? | 🟢 YES @c919feb4309f | `cpp/fprime/public-data-member` 0 findings |
| 3.9 | Verify that no floating point expressions are tested for equality/inequality | 🟢 YES @c919feb4309f | `cpp/fprime/float-equality` 0 findings |
| 3.10 | Is the precision of floating point numbers sufficient to ensure accuracy and floating-point equivalence is evaluated with margin (i.e. safe floating-point usage), and is not used in a loop control? | 🟢 YES @c919feb4309f | `cpp/fprime/float-narrowing` 0 findings<br>`cpp/fprime/float-loop-control` 0 findings<br>`cpp/fprime/float-equality` 0 findings |
| 3.11 | Are all variables initialized before use? | 🟢 YES @c919feb4309f | `cpp/fprime/uninitialized-member` 0 findings<br>`cpp/uninitialized-local` 0 findings |
| 3.12 | Are the priorities of all data products produced by the component configurable via command(s) or parameter(s)? | ⚪ N/A @c919feb4309f | I3: no data product containers declared |
| 3.13 | Are all commands acknowledged with success/failure? | 🟢 YES @c919feb4309f | `cpp/fprime/command-response` 0 findings |
| 3.14 | Do all validation failure cases for port and command handlers include a return statement to avoid unintended code execution beyond validation failures? | 🟢 YES @c919feb4309f | `cpp/fprime/validation-failure-return` 0 findings |
| 3.15 | Are all internal port interfaces invoked via the auto-coded internal port invoke() function? | 🟢 YES @c919feb4309f | `cpp/fprime/internal-port-invoke` 0 findings |
| 3.16 | All pointer arguments to functions are checked to be not nullptr using FW_ASSERT | 🟠 NO @c919feb4309f | `cpp/fprime/checking-parameter-values` Svc/Ccsds/CfdpManager/Channel.cpp:527 Parameter history is dereferenced without first being checked (e.g. with FW_ASSERT or a condition).<br>`cpp/fprime/checking-parameter-values` Svc/Ccsds/CfdpManager/Channel.cpp:528 Parameter history is dereferenced without first being checked (e.g. with FW_ASSERT or a condition).<br>`cpp/fprime/checking-parameter-values` Svc/Ccsds/CfdpManager/Channel.cpp:636 Parameter txn is dereferenced without first being checked (e.g. with FW_ASSERT or a condition).<br>`cpp/fprime/checking-parameter-values` Svc/Ccsds/CfdpManager/Channel.cpp:639 Parameter txn is dereferenced without first being checked (e.g. with FW_ASSERT or a condition).<br>`cpp/fprime/checking-parameter-values` Svc/Ccsds/CfdpManager/Channel.cpp:640 Parameter txn is dereferenced without first being checked (e.g. with FW_ASSERT or a condition).<br>`cpp/fprime/checking-parameter-values` Svc/Ccsds/CfdpManager/Channel.cpp:649 Parameter txn is dereferenced without first being checked (e.g. with FW_ASSERT or a condition).<br>... 63 more |
| 3.17 | Assumptions on software state are validated using FW_ASSERT. | 🟠 NO @c919feb4309f | `cpp/fprime/jpl-c/use-of-assertions-density` Svc/Ccsds/CfdpManager/Channel.cpp:206 All functions of more than 10 lines should have at least one assertion, unless they handle errors by returning a status enum or bool, or by emitting a WARNING/FATAL event.<br>`cpp/fprime/jpl-c/use-of-assertions-density` Svc/Ccsds/CfdpManager/Channel.cpp:245 All functions of more than 10 lines should have at least one assertion, unless they handle errors by returning a status enum or bool, or by emitting a WARNING/FATAL event.<br>`cpp/fprime/jpl-c/use-of-assertions-density` Svc/Ccsds/CfdpManager/Channel.cpp:368 All functions of more than 10 lines should have at least one assertion, unless they handle errors by returning a status enum or bool, or by emitting a WARNING/FATAL event.<br>`cpp/fprime/jpl-c/use-of-assertions-density` Svc/Ccsds/CfdpManager/Channel.cpp:385 All functions of more than 10 lines should have at least one assertion, unless they handle errors by returning a status enum or bool, or by emitting a WARNING/FATAL event.<br>`cpp/fprime/jpl-c/use-of-assertions-density` Svc/Ccsds/CfdpManager/Channel.cpp:489 All functions of more than 10 lines should have at least one assertion, unless they handle errors by returning a status enum or bool, or by emitting a WARNING/FATAL event.<br>`cpp/fprime/jpl-c/use-of-assertions-density` Svc/Ccsds/CfdpManager/Channel.cpp:509 All functions of more than 10 lines should have at least one assertion, unless they handle errors by returning a status enum or bool, or by emitting a WARNING/FATAL event.<br>... 23 more |
| 3.18 | Assertions shall not be used to validate state that could be dependent on hardware or user input. | 🟢 YES @c919feb4309f | `cpp/fprime/assert-on-untrusted-input` 0 findings |
| 3.19 | Verify all ISR code is free of floating point operations | 🟢 YES @c919feb4309f | `cpp/fprime/no-float-in-isr` 0 findings |
| 3.20 | Has the ISR code been optimized to minimize length/execution time? | 🟢 YES @c919feb4309f | `cpp/fprime/isr-complexity` 0 findings |
| 3.21 | Verify any software state that's expected upon receive of an interrupt is configured prior to enabling/setting conditions that would allow the interrupt to trigger. | ⚪ N/A @c919feb4309f by review | No ISR-named function and no interrupt enable/mask operation exists in the component source. |
| 3.22 | Verify there are no blocking operations in ISRs | 🟢 YES @c919feb4309f | `cpp/fprime/no-blocking-in-isr` 0 findings |
| 3.23 | Verify any relevant interrupt enables and interrupts are cleared during initialization and re-enabled selectively as needed. | ⚪ N/A @c919feb4309f by review | No ISR-named function and no interrupt enable/mask operation exists in the component source. |
| 3.24 | Are RateGroup schedule calls non-blocking? | 🟢 YES @c919feb4309f | `cpp/fprime/no-blocking-in-sched-handler` 0 findings |
| 3.25 | Verify no synchronous file access is done within a critical region (e.g. SchedIn) | 🟢 YES @c919feb4309f | `cpp/fprime/no-file-access-in-critical` 0 findings |
| 3.26 | Verify that all loops and if/else statements are compound statements (i.e. always use brackets {}) | 🟠 NO @c919feb4309f | `cpp/fprime/compound-statements` Svc/Ccsds/CfdpManager/Utils.cpp:52 The body of this else clause is not a compound statement (missing braces). |
| 3.27 | Verify that all divisions first check for small numbers (including zero) | 🟢 YES @c919feb4309f | `cpp/fprime/division-guard` 0 findings<br>`cpp/fprime/float-division-guard` 0 findings |
| 3.28 | Verify all array accesses are checked to be within array index bounds | 🟠 NO @c919feb4309f | `cpp/fprime/unchecked-array-index` Svc/Ccsds/CfdpManager/Channel.cpp:145 Index m_channelId is not checked against the array bounds before this access.<br>`cpp/fprime/unchecked-array-index` Svc/Ccsds/CfdpManager/Channel.cpp:146 Index m_channelId is not checked against the array bounds before this access.<br>`cpp/fprime/unchecked-array-index` Svc/Ccsds/CfdpManager/Channel.cpp:448 Index q_index is not checked against the array bounds before this access.<br>`cpp/fprime/unchecked-array-index` Svc/Ccsds/CfdpManager/Channel.cpp:537 Index q_index is not checked against the array bounds before this access.<br>`cpp/fprime/unchecked-array-index` Svc/Ccsds/CfdpManager/Channel.cpp:576 Index q_index is not checked against the array bounds before this access.<br>`cpp/fprime/unchecked-array-index` Svc/Ccsds/CfdpManager/TransactionTx.cpp:856 Index sub_state is not checked against the array bounds before this access.<br>... 69 more |
| 3.29 | Verify there are no function declarations within a function. | 🟢 YES @c919feb4309f | `cpp/fprime/no-function-decl-in-function` 0 findings |
| 3.30 | Verify that the three expressions in all for statements only concern flow control | 🟠 NO @c919feb4309f | `cpp/fprime/for-header-flow-control` Svc/Ccsds/CfdpManager/Channel.cpp:182 This for-statement header expression modifies the non-loop-control variable cw. |
| 3.31 | Verify that there are no dependencies on signed integer overflow behavior | 🟢 YES @c919feb4309f | `cpp/fprime/signed-overflow` 0 findings |
| 3.32 | Verify return values are used or voided otherwise. | 🟠 NO @c919feb4309f | `cpp/fprime/jpl-c/checking-return-values` Svc/Ccsds/CfdpManager/Chunk.cpp:60 The return value of non-void function memset is not checked.<br>`cpp/fprime/jpl-c/checking-return-values` Svc/Ccsds/CfdpManager/Chunk.cpp:167 The return value of non-void function memmove is not checked.<br>`cpp/fprime/jpl-c/checking-return-values` Svc/Ccsds/CfdpManager/Chunk.cpp:169 The return value of non-void function memcpy is not checked.<br>`cpp/fprime/jpl-c/checking-return-values` Svc/Ccsds/CfdpManager/Chunk.cpp:179 The return value of non-void function memmove is not checked.<br>`cpp/fprime/jpl-c/checking-return-values` Svc/Ccsds/CfdpManager/Chunk.cpp:188 The return value of non-void function memmove is not checked.<br>`cpp/fprime/jpl-c/checking-return-values` Svc/Ccsds/CfdpManager/Engine.cpp:256 The return value of non-void function appendTlv is not checked.<br>... 34 more |
| 3.33 | Verify units are incorporated into variable name, where applicable | ⚪ N/A @c919feb4309f by review | No variable, port argument, telemetry channel or command argument carries a physical quantity; sizes and counts are named as such. |
| 3.34 | Verify that all invariant numbers are in enums, static constexpr or #defines. Enums or static constexpr must be used unless #define is only way to specify constant. | 🟠 NO @c919feb4309f | `cpp/fprime/magic-numbers` Svc/Ccsds/CfdpManager/Types/MetadataPdu.cpp:124 Magic number 6; consider a named constant (enum, static constexpr, or #define).<br>`cpp/fprime/magic-numbers` Svc/Ccsds/CfdpManager/Types/MetadataPdu.cpp:181 Magic number 6; consider a named constant (enum, static constexpr, or #define).<br>`cpp/fprime/magic-numbers` Svc/Ccsds/CfdpManager/Types/PduHeader.cpp:125 Magic number 5; consider a named constant (enum, static constexpr, or #define).<br>`cpp/fprime/magic-numbers` Svc/Ccsds/CfdpManager/Types/PduHeader.cpp:188 Magic number 5; consider a named constant (enum, static constexpr, or #define).<br>`cpp/fprime/define-constant` 0 findings |
| 3.35 | Verify no use of printf | 🟢 YES @c919feb4309f | `cpp/fprime/no-printf` 0 findings |
| 3.36 | Does the component use platform independent standard data types (e.g. I32, F32 etc.) rather than primitive data types (e.g. int, float etc.)? | 🟢 YES @c919feb4309f | `cpp/fprime/jpl-c/basic-int-types` 0 findings |
| 3.37 | Does the component pass static analysis? | 🟠 NO @c919feb4309f | I4: Svc/Ccsds/CfdpManager/Channel.cpp:527: [medium] cpp/fprime/checking-parameter-values: Parameter history is dereferenced without first being checked (e.g. with FW_ASSERT or a condition).<br>I4: Svc/Ccsds/CfdpManager/Channel.cpp:528: [medium] cpp/fprime/checking-parameter-values: Parameter history is dereferenced without first being checked (e.g. with FW_ASSERT or a condition).<br>I4: Svc/Ccsds/CfdpManager/Channel.cpp:636: [medium] cpp/fprime/checking-parameter-values: Parameter txn is dereferenced without first being checked (e.g. with FW_ASSERT or a condition).<br>I4: Svc/Ccsds/CfdpManager/Channel.cpp:639: [medium] cpp/fprime/checking-parameter-values: Parameter txn is dereferenced without first being checked (e.g. with FW_ASSERT or a condition).<br>I4: Svc/Ccsds/CfdpManager/Channel.cpp:640: [medium] cpp/fprime/checking-parameter-values: Parameter txn is dereferenced without first being checked (e.g. with FW_ASSERT or a condition).<br>I4: Svc/Ccsds/CfdpManager/Channel.cpp:649: [medium] cpp/fprime/checking-parameter-values: Parameter txn is dereferenced without first being checked (e.g. with FW_ASSERT or a condition).<br>... 156 more |
| 3.38 | Does the implementation address all component requirements and remains consistent with the documented design? | 🟢 YES @c919feb4309f by review |  |

## 4. Unit Testing

| # | Item | Status | Notes |
|---|------|--------|-------|
| 4.1 | Have all test output/results been published? | ⚫ UNCHECKED @c919feb4309f | U1 not run: not done yet: no published unit-test artifacts given (--artifacts-dir) |
| 4.2 | Are all component unit test source dependencies listed in the CMakeLists.txt file for the component? | 🟠 NO @c919feb4309f | U3: unit-test dependency 'Fw/Com' (from #include "Fw/Com/ComPacket.hpp") is not declared in the module's CMake files (add it to UT_DEPENDS/DEPENDS)<br>U3: unit-test dependency 'Fw/Types' (from #include "Fw/Types/StringUtils.hpp") is not declared in the module's CMake files (add it to UT_DEPENDS/DEPENDS)<br>U3: unit-test dependency 'Os' (from #include "Os/File.hpp") is not declared in the module's CMake files (add it to UT_DEPENDS/DEPENDS)<br>U3: unit-test dependency 'TestUtils' (from #include "TestUtils/RuleBasedTesting.hpp") is not declared in the module's CMake files (add it to UT_DEPENDS/DEPENDS) |
| 4.3 | Have input data ranges been tested for boundary conditions? | 🟢 YES @c919feb4309f by review |  |
| 4.4 | Do the unit tests pass a memory leak check? | 🟠 NO @c919feb4309f | U4: Svc_Ccsds_CfdpManager_ut_exe failed under the leak checker (exit -6):  [  FAILED  ] Transaction.Class2TxPortBasedNack (12 ms) [ RUN      ] Transaction.Class2RxZeroLengthFile  *************************************** (RQ)       CFDP-002 *************************************** Svc/Ccsds/CfdpManager/test/ut/CfdpManagerTester.cpp:1210: Failure Value of: TxnStatusIsError(setup.txn->m_history->txn_stat)   Actual: true Expected: false Zero-length transfer should not fault [  FAILED  ] Transaction.Class2RxZeroLengthFile (12 ms) [ RUN      ] Transaction.Class2RxFileDataOffsetOverflow  *************************************** (RQ)       CFDP-013 *************************************** [       OK ] Transaction.Class2RxFileDataOffsetOverflow (12 ms) [ RUN      ] Transaction.Class2RxDataBeforeMdPastDeclaredSize  *************************************** (RQ)       CFDP-013 *************************************** [       OK ] Transaction.Class2RxDataBeforeMdPastDeclaredSize (14 ms) [ RUN      ] Transaction.Class2RxDataBeforeMdAtDeclaredSize Svc/Ccsds/CfdpManager/test/ut/CfdpManagerTester.cpp:1320: Failure Value of: TxnStatusIsError(txn->m_history->txn_stat)   Actual: true Expected: false Svc/Ccsds/CfdpManager/test/ut/CfdpManagerTester.cpp:1321: Failure Value of: txn->m_flags.rx.md_recv   Actual: false Expected: true Svc/Ccsds/CfdpManager/test/ut/CfdpManagerTester.cpp:1322: Failure Value of: Os::FileSystem::exists(dstFile)   Actual: false Expected: true In-bounds temp file must be moved to the destination [  FAILED  ] Transaction.Class2RxDataBeforeMdAtDeclaredSize (15 ms) [ RUN      ] Transaction.Class1TxSourceTruncated Svc/Ccsds/CfdpManager/test/ut/CfdpManagerTester.cpp:143: Failure Expected equality of these values:   Os::File::OP_OK     Which is: 0   fileStatus     Which is: 1 Should create test file Svc/Ccsds/CfdpManager/test/ut/CfdpManagerTester.cpp:1344: Failure Expected: (setup.txn->m_foffs) > (0U), actual: 0 vs 0 [  FAILED  ] Transaction.Class1TxSourceTruncated (12 ms) [ RUN      ] Transaction.Class2TxSourceTruncated Svc/Ccsds/CfdpManager/test/ut/CfdpManagerTester.cpp:143: Failure Expected equality of these values:   Os::File::OP_OK     Which is: 0   fileStatus     Which is: 1 Should create test file Svc/Ccsds/CfdpManager/test/ut/CfdpManagerTester.cpp:1344: Failure Expected: (setup.txn->m_foffs) > (0U), actual: 0 vs 0 [  FAILED  ] Transaction.Class2TxSourceTruncated (12 ms) [ RUN      ] Transaction.Class2RxTruncatedFileDataCrcSpin  *************************************** (RQ)       CFDP-013 *************************************** build-fprime-automatic-native-ut/F-Prime/Svc/Ccsds/CfdpManager/CfdpManagerGTestBase.cpp:1115: Failure Expected equality of these values:   size     Which is: 1   this->eventHistory_FailFileDataPduDeserialization->size()     Which is: 0  Svc/Ccsds/CfdpManager/test/ut/CfdpManagerTester.cpp:1417   Value:    Size of history for event FailFileDataPduDeserialization   Expected: 1   Actual:   0  build-fprime-automatic-native-ut/F-Prime/Svc/Ccsds/CfdpManager/CfdpManagerGTestBase.cpp:4226: Failure Expected equality of these values:   size     Which is: 1   this->eventHistory_RxFileTransferFailed->size()     Which is: 0  Svc/Ccsds/CfdpManager/test/ut/CfdpManagerTester.cpp:1418   Value:    Size of history for event RxFileTransferFailed   Expected: 1   Actual:   0  Assert: "build-fprime-automatic-native-ut/F-Prime/Svc/Ccsds/CfdpManager/CfdpManagerTesterBase.hpp:85" Svc_Ccsds_CfdpManager_ut_exe: Fw/Types/fputs_assert_hook.cpp:18: void Fw::terminateOnAssert(): Assertion `false' failed. |
| 4.5 | Is there sufficient code coverage? | 🟢 YES @c919feb4309f | U5 pass (line coverage 93.16% (threshold 80.00%)) |

## 5. Close-Out

| # | Item | Status | Notes |
|---|------|--------|-------|
| 5.1 | Verify no TBDs, TODOs or printfs in the code (no incomplete code). | 🟠 NO @c919feb4309f | `cpp/fprime/incomplete-code` Svc/Ccsds/CfdpManager/TransactionRx.cpp:601 Comment contains the incomplete-code marker TODO.<br>`cpp/fprime/no-printf` 0 findings |
| 5.2 | Verify that component can be instantiated, connected, and compiled along with the Topology for all applicable targets. | 🟠 NO @c919feb4309f | C1: component 'CfdpManager' is not instantiated in any topology FPP under TestDeploymentsProject/Ref |
| 5.3 | Verify that the flight deployment with component instantiation/connections runs successfully on a hardware platform. Indicate hardware platform used for checkout in Notes. | 🟠 NO @c919feb4309f | Human: Run the flight deployment that instantiates this component on the target hardware and record platform, deployment, commit, date, result and tester in docs/hardware-run.md (check C2 validates the record).<br>C2: no docs/hardware-run.md: record the hardware run (Platform, Deployment, Commit, Date, Result, Tester) |
| 5.4 | Update the SDD to accurately reflect the final state of the component. Add any additional design detail, including any known idiosyncrasies. | 🟠 NO @c919feb4309f | D7: port 'bufferAllocate' is documented with type 'output array[N]' but FPP declares Fw.BufferGet<br>D7: port 'bufferDeallocate' is documented with type 'output array[N]' but FPP declares Fw.BufferSend<br>D7: port 'dataIn' is documented with type 'async input array[N]' but FPP declares Fw.BufferSend<br>D7: port 'dataInReturn' is documented with type 'output array[N]' but FPP declares Fw.BufferSend<br>D7: port 'dataOut' is documented with type 'output array[N]' but FPP declares Fw.BufferSend<br>D7: port 'dataReturnIn' is documented with type 'async input array[N]' but FPP declares Fw.BufferSend<br>... 10 more |
| 5.5 | Validate that CI passes. | ⚫ UNCHECKED @c919feb4309f | C3 not run: not done yet: CI status not consulted (needs the repository, the commit and GITHUB_TOKEN) |

## Hand-off

Review queue for the **closeout** stage (22 row(s)); record each with `fprime-auto-checklist decide`:

- **2.3** (read the tool's finding; override only if it is wrong) — 🟠 NO
- **2.10** (read the tool's finding; override only if it is wrong) — 🟠 NO
- **2.14** (read the tool's finding; override only if it is wrong) — 🟠 NO
- **2.16** (read the tool's finding; override only if it is wrong) — 🟠 NO
- **3.1** (read the tool's finding; override only if it is wrong) — 🟠 NO
- **3.3** (read the tool's finding; override only if it is wrong) — 🟠 NO
- **3.16** (read the tool's finding; override only if it is wrong) — 🟠 NO
- **3.17** (read the tool's finding; override only if it is wrong) — 🟠 NO
- **3.26** (read the tool's finding; override only if it is wrong) — 🟠 NO
- **3.28** (read the tool's finding; override only if it is wrong) — 🟠 NO
- **3.30** (read the tool's finding; override only if it is wrong) — 🟠 NO
- **3.32** (read the tool's finding; override only if it is wrong) — 🟠 NO
- **3.34** (read the tool's finding; override only if it is wrong) — 🟠 NO
- **3.37** (read the tool's finding; override only if it is wrong) — 🟠 NO
- **4.1** (read the tool's finding; override only if it is wrong) — ⚫ UNCHECKED
- **4.2** (read the tool's finding; override only if it is wrong) — 🟠 NO
- **4.4** (read the tool's finding; override only if it is wrong) — 🟠 NO
- **5.1** (read the tool's finding; override only if it is wrong) — 🟠 NO
- **5.2** (read the tool's finding; override only if it is wrong) — 🟠 NO
- **5.3** (read the tool's finding; override only if it is wrong [HW-RUN]) — 🟠 NO
- **5.4** (read the tool's finding; override only if it is wrong) — 🟠 NO
- **5.5** (read the tool's finding; override only if it is wrong) — ⚫ UNCHECKED
