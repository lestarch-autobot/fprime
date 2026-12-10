# APIDVAL — Svc.Ccsds.ApidSequenceValidator on Ref (TestDeploymentsProject/Ref) — L0: desk-checked; bench confirmation pending

## 0 Scope
- UUT: `Svc.Ccsds.ApidSequenceValidator`, SHA recorded in the manifest at stage 2. This plan is one of two; `ApidSequenceGenerator` has its own plan and QL package (`../apid_sequence_generator/`), and each plan runs alone.
- Test configuration — approved by the human at gate 1 on 2026-12-09: `lestarch-autobot/fprime@apid-sequence-split`, `TestDeploymentsProject/Ref`, native Linux on the VM, fprime-gds over the default TCP link (framing `space-packet-space-data-link`), no hardware. Since the first bench dry run the bench capture on that link paces the downlink at 700 KiB/s; this change to the configuration is put to the approver in the last decision-log entry.
- Deployment dependency: `Svc/Subtopologies/ComCcsds` rewired from `apidManager` to `apidSequenceGenerator` and `apidSequenceValidator` (campaign proposal P7, approved by the human at gate 1 on 2026-12-09; not owned by this plan's author), plus `apidSequenceValidator.MismatchCount` and `ReportingEnabled` added to a Ref telemetry packet (`Top/RefPackets.fppi`). Until both exist no test of this plan can run.
- Harness component (to be built in the DEVELOPMENT lane, not part of the UUT): `apidSequenceTester: Ref.ApidSequenceTester`, a passive component with two output ports of type `Ccsds.ApidSequenceCount`, wired as a second caller of `apidSequenceValidator.validateApidSeqCountIn` and of `apidSequenceGenerator.getApidSeqCountIn`. Commands: `VALIDATE(apid: ComCfg.Apid, first: U16, length: U16)` calls the validation port `length` times with the raw values `first`, `first+1`, … (U16 arithmetic, not masked) and emits `ValidateDone(apid, first, length, lastReturned)`, `lastReturned` being the value the port returned for the last call; `REQUEST(apid: ComCfg.Apid, length: U16)` calls the generation port `length` times and emits `RequestDone(apid, length, first, last, breaks)` where `first`/`last` are the first and last counts returned and `breaks` is the number of returned counts that are not the previous one plus one modulo 16384. The helper computes `breaks` with its own literal `(prev + 1) & 0x3FFF`; it does not include `Svc/Ccsds/Utils/SequenceCount.hpp`, so the unit's arithmetic does not judge itself (a stated exception to the shared-helper rule, for the approver at gate 1).
- Helper command used by this plan only: `VALIDATE_STEP(apid: ComCfg.Apid, first: U16, step: U16, length: U16)` calls the validation port `length` times with `first`, `first+step`, … inside one command handler and emits `ValidateDone(apid, first, length, lastReturned)`; with `step` other than 1 every call after the first is a mismatch and no uplinked command falls between them (L4-1).
- Bench recorder (harness, to be built): a capture of the TCP link between Ref and fprime-gds that relays the uplink as it comes and passes the downlink on at no more than 700 KiB/s. Bench action `link_counts` decodes the Space Packet primary headers of both directions from the capture (TM/TC frame headers stripped per CCSDS 132.0-B / 232.0-B, Space Packet header per CCSDS 133.0-B-2 §4.1.3) and writes one EVIDENCE row per packet: direction, APID, sequence count, capture time. It is the evidence outside the UUT's own reporting path.
- Shared test code: `TestDeploymentsProject/Ref/test/int/apid_sequence_common/` is the one home of what both plans use. `names.py` holds the command, event and channel names, the command-name matcher and the one spelling of the consecutive-count check name; `link_counts.py` holds the link-capture decoder, the checks over its rows and the `bracket` and link-row steps. Both `planted_faults.py` and both test modules import it; neither plan directory keeps a copy. Each plan names the directory in `shared_stimulus`, so each plan's manifest pins every Python file of it under `stimulus.files` as `../apid_sequence_common/<file>`, and each package still runs and seals alone.
- Ground system: fprime-gds through the `fth` pytest plugin; dictionary from the manifest build. Commands are sent by their full dictionary names (`Ref.apidSequenceTester.X`, `ComCcsds.apidSequenceValidator.X`, `CdhCore.cmdDisp.X`); events and channels in checks are named `instance.Name`, the last two parts of the dictionary name, which is how `fth` names record rows.
- Out of scope: sequence-count generation (`ApidSequenceGenerator`, own plan), `ApidManager` (deprecated, unchanged), the ground system's own sequence counting.

## 1 Entry gates
- Stage-1 close: `fprime-util check` on `Svc/Ccsds/ApidSequenceValidator` and on `Ref/ApidSequenceTester` passes with every row of the SDD unit-test list implemented.
- `Svc/Subtopologies/ComCcsds` rewired from `apidManager` to `apidSequenceGenerator` and `apidSequenceValidator` (campaign proposal P7, approved by the human at gate 1 on 2026-12-09; not owned by this plan's author) is approved and present in the manifest build.
- Shared test code: this plan's `shared_stimulus` names `../apid_sequence_common`, and every Python file of it is an entry `../apid_sequence_common/<file>` under `stimulus.files` of this plan's manifest; no copy of its functions exists in this plan's directory.
- Image: Ref built from the manifest SHAs; `version.VERSION ALL` payloads are the manifest's describe strings (L0-1).
- Marker round-trip: `CdhCore.cmdDisp.CMD_NO_OP_STRING("<id>")` echoed as `NoOpStringReceived` once per marker (L0-2); desk-checked from the Ref dictionary and the seq-scheduler campaign's use of the same marker on the same deployment.
- Telemetry: Ref sends telemetry through `Svc.TlmChan` once a second, and only channels whose value was sent to it since the last cycle. `MismatchCount` and `ReportingEnabled` are `update on change` (kept by the approver's ruling of 2026-12-09), so a sample of either exists only after its value changed, or after its first write since a start (bench smoke of 2026-12-09: 4 `MismatchCount` samples in about 50 s). `comQueue.comQueueDepth` (packet `link`) is written every second whatever the unit does and is the telemetry-path completeness channel.
- Evidence with on-change telemetry (approver's ruling of 2026-12-09: restructure the tests, keep `update on change`). (a) Sentinel: `apidSequenceTester.VALIDATE(FW_PACKET_LOG, 0, 1)`. FW_PACKET_LOG is used for nothing else; its first count after a start (L0-2, L3-1 W2) is accepted and leaves the expected count 1, and every later sentinel is then one mismatch of 0 against 1, which leaves the expected count 1 again. Each sentinel raises `MismatchCount` by exactly 1, so the unit must send a sample. (b) Every window that judges `MismatchCount` opens with a sentinel and closes with one, each followed by `bracket (3 link samples)`: three more `comQueueDepth` samples on the ground mean at least two more telemetry cycles ran, so the sentinel's sample was sent, and the test's own changes are sent after the opening sample. The bracket waits on a channel that does not depend on the unit. (c) Count evidence: the check `MismatchCount rises by N+1 …` is last sample minus first sample of the window: the first is the opening sentinel's, the last the closing sentinel's, so the rise is the test's N mismatches plus 1. A no-mismatch claim is therefore a rise of exactly 1 between two samples that must both exist, never an unchanged channel being re-sent; a mismatch the unit did not count, or counted twice, gives another number. (d) Event evidence: both sentinels emit `SequenceCountMismatch(apid=FW_PACKET_LOG, received=0, expected=1)` while reporting is enabled; the checks count them and the total, so a no-event claim reads `count == 2` in all. (e) UNVERIFIED against FAIL: each window's required (completeness) predicates are STD (markers, every command dispatched, `link samples >= 2`) and, where the window has sentinels, `event apidSequenceTester.ValidateDone(apid=FW_PACKET_LOG, first=0, length=1) count == k`, k being the sentinels the window sends (2; 3 in L0-2 and L3-1 W2); they show that the uplink, the telemetry path and the helper worked. A required predicate that does not hold makes the window UNVERIFIED and nothing else is judged. With all of them holding the window is complete: a missing `MismatchCount` sample, a wrong rise or a wrong event count is a failure of the unit. The check functions have no unjudged branch. (f) `ReportingEnabled` is judged only in windows whose SET_REPORTING changes it (its last sample of the window is judged; `ReportingSet` in the window shows the command ran) and in L3-1 R (first write after a start, given its own telemetry cycles before MARK(32)).
- Downlink budget: the densest window (L4-1 W2) emits 9 validator events and 9 helper events; far below the 700 KiB/s of the bench link; L5-1/L5-2 add one 16 MiB file downlink each, about 45 s at that rate.
- Bench recipe: `bench.json` names the Ref binary and run directory, the GDS start command, the link capture (which passes the downlink on at no more than 700 KiB/s), the `link_counts` action, a `reset` template that restarts the Ref process while the GDS keeps running (L3-1), and writes `apidseq_16m.bin` (16 MiB).
- Fresh start: Ref and the GDS are both started for the run; no command is sent before L0-1.

## 2 Test levels
L0 provenance/feasibility · L2 functional · L3 persistence/reset · L4 endurance/performance · L5 fault paths · L6 negative controls · L7 final state for independent verification.

## 3 Test entries

Window rule: rows from the **last** `cmdDisp.NoOpStringReceived(id=START)` row that precedes the first `cmdDisp.NoOpStringReceived(id=END)` row following it, through that END row plus the END `CdhCore.cmdDisp.CMD_NO_OP_STRING` command's own `cmdDisp` rows (at most two), inclusive; ordering key `t = epoch·1e6 + fsw`, archive index on ties. Channel rows are those with `t` between the first and last window event. `commands_sent` = commands from the matching START sending (its last sending if re-sent) through the END sending, inclusive.

Standard `complete` block (STD): both markers present; commands_sent == count(event cmdDisp.OpCodeDispatched); link samples >= 2.
Standard absence block (ABS): event cmdDisp.OpCodeError count == 0.
Shared stimulus (`shared_stimulus`: packages outside the tests directory, relative to the plan file, pinned and replayed with the tests): `../apid_sequence_common`.
Packets (named channel sets for `<packet> samples >= n`): link = comQueue.comQueueDepth.

ID:        L0-1
Title:     Image identity
Purpose:   Confirms the running Ref image is the manifest's build, from its Svc.Version payloads.
Covers:    —
Setup:     Ref started fresh from the manifest build; GDS attached; dictionary from the same build.
Procedure: MARK(10); CdhCore.version.VERSION(ALL); bracket (3 link samples); MARK(11).
Window:    Marker(id=10) … Marker(id=11)
Pass rule: named checks declared in the integration test (test_L0_1).
Evidence:  EVRs FrameworkVersion / ProjectVersion beside manifest.json repos[].describe.
Planted faults:none

ID:        L0-2
Title:     Marker round-trip and quiet validator
Purpose:   Proves the marker round-trips and a fresh validator counts from zero with reporting enabled.
Covers:    REQ-ApidSequenceValidator-003, REQ-ApidSequenceValidator-014, REQ-ApidSequenceValidator-017
Setup:     Directly after L0-1; no mismatch has been stimulated since start; FW_PACKET_LOG not yet validated.
Procedure: MARK(12); apidSequenceTester.VALIDATE(FW_PACKET_LOG, 0, 1); apidSequenceTester.VALIDATE(FW_PACKET_LOG, 0, 1); bracket (3 link samples); apidSequenceTester.VALIDATE(FW_PACKET_LOG, 0, 1); bracket (3 link samples); MARK(13).
Window:    Marker(id=12) … Marker(id=13)
Pass rule: named checks declared in the integration test (test_L0_2).
Evidence:  Two sentinel SequenceCountMismatch EVRs with no SET_REPORTING sent; MismatchCount samples 1 then 2; uplink counts of the link capture.
Planted faults:none

ID:        L2-1
Title:     In-order commands through the uplink path
Purpose:   Proves ten in-order commands through the real uplink path produce no mismatch.
Covers:    REQ-ApidSequenceValidator-003, REQ-ApidSequenceValidator-004
Setup:     L0-2 passed.
Procedure: MARK(20); apidSequenceTester.VALIDATE(FW_PACKET_LOG, 0, 1); bracket (3 link samples); CdhCore.cmdDisp.CMD_NO_OP(); CdhCore.cmdDisp.CMD_NO_OP(); CdhCore.cmdDisp.CMD_NO_OP(); CdhCore.cmdDisp.CMD_NO_OP(); CdhCore.cmdDisp.CMD_NO_OP(); CdhCore.cmdDisp.CMD_TEST_CMD_1(1, 2.0, 3); CdhCore.cmdDisp.CMD_NO_OP(); CdhCore.cmdDisp.CMD_NO_OP(); CdhCore.cmdDisp.CMD_NO_OP(); CdhCore.cmdDisp.CMD_NO_OP(); apidSequenceTester.VALIDATE(FW_PACKET_LOG, 0, 1); bracket (3 link samples); MARK(21).
Window:    Marker(id=20) … Marker(id=21)
Pass rule: named checks declared in the integration test (test_L2_1).
Evidence:  Nine NoOpReceived EVRs and one TestCmd1Args; only the two sentinel SequenceCountMismatch EVRs; MismatchCount +1 (the closing sentinel) between its two samples; the link capture shows the uplink counts were consecutive.
Planted faults:disturb_expected

ID:        L2-2
Title:     Gap detection and resynchronisation
Purpose:   Proves a skipped count raises one mismatch event; validation continues from the received count.
Covers:    REQ-ApidSequenceValidator-002, REQ-ApidSequenceValidator-004, REQ-ApidSequenceValidator-005, REQ-ApidSequenceValidator-014, REQ-ApidSequenceValidator-017
Setup:     FW_PACKET_HAND not yet validated since start.
Procedure: MARK(22); apidSequenceTester.VALIDATE(FW_PACKET_LOG, 0, 1); bracket (3 link samples); apidSequenceTester.VALIDATE(FW_PACKET_HAND, 100, 3); apidSequenceTester.VALIDATE(FW_PACKET_HAND, 105, 2); apidSequenceTester.VALIDATE(FW_PACKET_HAND, 107, 1); apidSequenceTester.VALIDATE(FW_PACKET_LOG, 0, 1); bracket (3 link samples); MARK(23).
Window:    Marker(id=22) … Marker(id=23)
Pass rule: named checks declared in the integration test (test_L2_2).
Evidence:  One SequenceCountMismatch(FW_PACKET_HAND, 105, 103) besides the two sentinel EVRs; MismatchCount +2 between its first and last sample (the gap and the closing sentinel).
Planted faults:no_gap

ID:        L2-3
Title:     Mismatch through the uplink path
Purpose:   Proves an out-of-order count is reported for commands arriving through SpacePacketDeframer.
Covers:    REQ-ApidSequenceValidator-004, REQ-ApidSequenceValidator-005, REQ-ApidSequenceValidator-014
Setup:     None.
Procedure: MARK(24); apidSequenceTester.VALIDATE(FW_PACKET_LOG, 0, 1); bracket (3 link samples); CdhCore.cmdDisp.CMD_NO_OP(); apidSequenceTester.VALIDATE(FW_PACKET_COMMAND, 9000, 1); CdhCore.cmdDisp.CMD_NO_OP(); CdhCore.cmdDisp.CMD_NO_OP(); CdhCore.cmdDisp.CMD_NO_OP(); apidSequenceTester.VALIDATE(FW_PACKET_LOG, 0, 1); bracket (3 link samples); MARK(25).
Window:    Marker(id=24) … Marker(id=25)
Pass rule: named checks declared in the integration test (test_L2_3).
Evidence:  Two SequenceCountMismatch EVRs on FW_PACKET_COMMAND: the injected 9000, then the next real command against expected 9001; none for the commands after it except the two sentinels; MismatchCount +3 between its first and last sample.
Planted faults:none

ID:        L2-4
Title:     APID independence
Purpose:   Proves a gap on one APID is reported for it alone, leaving another APID undisturbed.
Covers:    REQ-ApidSequenceValidator-001, REQ-ApidSequenceValidator-002, REQ-ApidSequenceValidator-007
Setup:     FW_PACKET_PARAM and FW_PACKET_UNKNOWN used by no other test.
Procedure: MARK(26); apidSequenceTester.VALIDATE(FW_PACKET_LOG, 0, 1); bracket (3 link samples); apidSequenceTester.VALIDATE(FW_PACKET_PARAM, 10, 2); apidSequenceTester.VALIDATE(FW_PACKET_UNKNOWN, 500, 2); apidSequenceTester.VALIDATE(FW_PACKET_PARAM, 20, 1); apidSequenceTester.VALIDATE(FW_PACKET_UNKNOWN, 502, 2); apidSequenceTester.VALIDATE(FW_PACKET_PARAM, 21, 1); apidSequenceTester.VALIDATE(FW_PACKET_LOG, 0, 1); bracket (3 link samples); MARK(27).
Window:    Marker(id=26) … Marker(id=27)
Pass rule: named checks declared in the integration test (test_L2_4).
Evidence:  One SequenceCountMismatch(FW_PACKET_PARAM, 20, 12) besides the two sentinel EVRs; FW_PACKET_UNKNOWN continues 500..503 with no EVR; MismatchCount +2 between its first and last sample.
Planted faults:cross_apid

ID:        L2-5
Title:     Fourteen-bit comparison and wrap
Purpose:   Proves only the low 14 bits are compared and the expected count wraps to 0.
Covers:    REQ-ApidSequenceValidator-004, REQ-ApidSequenceValidator-005, REQ-ApidSequenceValidator-008
Setup:     FW_PACKET_DP not validated by another test.
Procedure: MARK(28); apidSequenceTester.VALIDATE(FW_PACKET_LOG, 0, 1); bracket (3 link samples); apidSequenceTester.VALIDATE(FW_PACKET_DP, 16382, 3); apidSequenceTester.VALIDATE(FW_PACKET_DP, 32769, 1); apidSequenceTester.VALIDATE(FW_PACKET_DP, 16389, 1); apidSequenceTester.VALIDATE(FW_PACKET_LOG, 0, 1); bracket (3 link samples); MARK(29).
Window:    Marker(id=28) … Marker(id=29)
Pass rule: named checks declared in the integration test (test_L2_5).
Evidence:  No EVR for raw 16382, 16383, 16384 (low bits 16382, 16383, 0) nor for 32769 (low bits 1); one SequenceCountMismatch(FW_PACKET_DP, 5, 2) for raw 16389, besides the two sentinel EVRs; MismatchCount +2 between its first and last sample.
Planted faults:wrap_break

ID:        L4-1
Title:     Event throttle and its clearing
Purpose:   Proves seven mismatches with no match between give five events; a match clears the throttle.
Covers:    REQ-ApidSequenceValidator-006, REQ-ApidSequenceValidator-014
Setup:     FW_PACKET_IDLE used by no other test.
Procedure: MARK(40); apidSequenceTester.VALIDATE(FW_PACKET_LOG, 0, 1); bracket (3 link samples); apidSequenceTester.VALIDATE(FW_PACKET_IDLE, 0, 1); apidSequenceTester.VALIDATE_STEP(FW_PACKET_IDLE, 10, 10, 7); apidSequenceTester.VALIDATE(FW_PACKET_LOG, 0, 1); bracket (3 link samples); MARK(41); apidSequenceTester.VALIDATE(FW_PACKET_LOG, 0, 1); bracket (3 link samples); apidSequenceTester.VALIDATE(FW_PACKET_IDLE, 100, 1); apidSequenceTester.VALIDATE(FW_PACKET_IDLE, 110, 1); apidSequenceTester.VALIDATE(FW_PACKET_IDLE, 120, 1); apidSequenceTester.VALIDATE(FW_PACKET_IDLE, 130, 1); apidSequenceTester.VALIDATE(FW_PACKET_IDLE, 140, 1); apidSequenceTester.VALIDATE(FW_PACKET_IDLE, 150, 1); apidSequenceTester.VALIDATE(FW_PACKET_IDLE, 160, 1); apidSequenceTester.VALIDATE(FW_PACKET_LOG, 0, 1); bracket (3 link samples); MARK(42).
Window:    W1 = Marker(id=40) … Marker(id=41); W2 = Marker(id=41) … Marker(id=42)
Pass rule: named checks declared in the integration test (test_L4_1).
Evidence:  W1: five FW_PACKET_IDLE SequenceCountMismatch EVRs (10, 20, 30, 40, 50), none for 60 and 70, the two sentinel EVRs, MismatchCount +8 between its first and last sample. W2: seven FW_PACKET_IDLE EVRs (100 to 160), two sentinel EVRs, MismatchCount +8.
Planted faults:none

ID:        L4-2
Title:     Reporting disabled by command
Purpose:   Proves a disabled validator emits no mismatch event, yet still counts mismatches and tracks expected counts.
Covers:    REQ-ApidSequenceValidator-014, REQ-ApidSequenceValidator-015, REQ-ApidSequenceValidator-016, REQ-ApidSequenceValidator-018, REQ-ApidSequenceValidator-019
Setup:     FW_PACKET_TELEM used by no other test. Reporting enabled.
Procedure: MARK(44); apidSequenceTester.VALIDATE(FW_PACKET_LOG, 0, 1); bracket (3 link samples); apidSequenceTester.VALIDATE(FW_PACKET_TELEM, 200, 1); ComCcsds.apidSequenceValidator.SET_REPORTING(DISABLED); apidSequenceTester.VALIDATE(FW_PACKET_TELEM, 210, 2); apidSequenceTester.VALIDATE(FW_PACKET_TELEM, 300, 1); apidSequenceTester.VALIDATE(FW_PACKET_LOG, 0, 1); bracket (3 link samples); MARK(45); apidSequenceTester.VALIDATE(FW_PACKET_LOG, 0, 1); bracket (3 link samples); ComCcsds.apidSequenceValidator.SET_REPORTING(ENABLED); apidSequenceTester.VALIDATE(FW_PACKET_TELEM, 301, 1); apidSequenceTester.VALIDATE(FW_PACKET_TELEM, 400, 1); apidSequenceTester.VALIDATE(FW_PACKET_LOG, 0, 1); bracket (3 link samples); MARK(46).
Window:    W1 = Marker(id=44) … Marker(id=45); W2 = Marker(id=45) … Marker(id=46)
Pass rule: named checks declared in the integration test (test_L4_2).
Evidence:  W1: ReportingSet(DISABLED); one sentinel EVR (the opening one, sent while enabled), none for 210, 300 or the closing sentinel; MismatchCount +3 between its first and last sample; ReportingEnabled sample DISABLED. W2: ReportingSet(ENABLED); no EVR for the opening sentinel (still disabled) nor for 301, one EVR (400 against 302) and the closing sentinel's; MismatchCount +2; ReportingEnabled sample ENABLED.
Planted faults:none

ID:        L3-1
Title:     First count after a flight software restart
Purpose:   Proves a restart accepts the first count, zeroes the mismatch count and re-enables reporting that was disabled before it.
Covers:    REQ-ApidSequenceValidator-002, REQ-ApidSequenceValidator-003, REQ-ApidSequenceValidator-014, REQ-ApidSequenceValidator-017, REQ-ApidSequenceValidator-018, REQ-ApidSequenceValidator-019
Setup:     At least 30 commands uplinked since the GDS started, so its command count is not 0. GDS keeps running across the restart.
Procedure: MARK(30); apidSequenceTester.VALIDATE(FW_PACKET_LOG, 0, 1); bracket (3 link samples); CdhCore.cmdDisp.CMD_NO_OP(); ComCcsds.apidSequenceValidator.SET_REPORTING(DISABLED); apidSequenceTester.VALIDATE(FW_PACKET_LOG, 0, 1); bracket (3 link samples); MARK(31); action: restart the Ref process; CdhCore.cmdDisp.CMD_NO_OP(); bracket (3 link samples); MARK(32); CdhCore.cmdDisp.CMD_NO_OP(); CdhCore.cmdDisp.CMD_NO_OP(); CdhCore.cmdDisp.CMD_NO_OP(); CdhCore.cmdDisp.CMD_NO_OP(); CdhCore.cmdDisp.CMD_NO_OP(); apidSequenceTester.VALIDATE(FW_PACKET_LOG, 0, 1); apidSequenceTester.VALIDATE(FW_PACKET_LOG, 0, 1); bracket (3 link samples); apidSequenceTester.VALIDATE(FW_PACKET_HAND, 500, 2); apidSequenceTester.VALIDATE(FW_PACKET_LOG, 0, 1); bracket (3 link samples); MARK(33).
Window:    W1 = Marker(id=30) … Marker(id=31); R = Marker(id=31) … Marker(id=32); W2 = Marker(id=32) … Marker(id=33)
Pass rule: named checks declared in the integration test (test_L3_1).
Evidence:  Before the restart: ReportingSet(DISABLED) and a ReportingEnabled sample DISABLED. Window R: the samples written by the first count validated after the restart, MismatchCount 0 and ReportingEnabled ENABLED. After it: both sentinel EVRs with no SET_REPORTING sent, no other SequenceCountMismatch, first MismatchCount sample 1, while the link capture shows the first command count was far from 0.
Planted faults:none

ID:        L5-1
Title:     In-order uplink while the same APID is downlinked
Purpose:   Proves in-order counts on the file APID raise no mismatch during a file downlink.
Covers:    REQ-ApidSequenceValidator-012
Setup:     Depends on `Svc/Subtopologies/ComCcsds` rewired from `apidManager` to `apidSequenceGenerator` and `apidSequenceValidator` (campaign proposal P7, approved by the human at gate 1 on 2026-12-09; not owned by this plan's author). File `apidseq_16m.bin` (16 MiB, written by the bench recipe) present in Ref's run directory. FW_PACKET_FILE not validated since the restart.
Procedure: MARK(50); apidSequenceTester.VALIDATE(FW_PACKET_LOG, 0, 1); bracket (3 link samples); FileHandling.fileDownlink.SendFile("apidseq_16m.bin", "apidseq_l51.bin"); apidSequenceTester.VALIDATE(FW_PACKET_FILE, 3000, 200); wait 40 s; apidSequenceTester.VALIDATE(FW_PACKET_LOG, 0, 1); bracket (3 link samples); MARK(51).
Window:    Marker(id=50) … Marker(id=51)
Pass rule: named checks declared in the integration test (test_L5_1).
Evidence:  FileSent EVR, one ValidateDone EVR on FW_PACKET_FILE, only the two sentinel SequenceCountMismatch EVRs, MismatchCount +1 (the closing sentinel); in the link capture the VALIDATE command lies between file packets.
Planted faults:disturb_file_expected

ID:        L5-2
Title:     Uplink gap while the same APID is downlinked
Purpose:   Proves a real gap on the file APID is still reported during a file downlink.
Covers:    REQ-ApidSequenceValidator-005, REQ-ApidSequenceValidator-007, REQ-ApidSequenceValidator-012
Setup:     Depends on `Svc/Subtopologies/ComCcsds` rewired from `apidManager` to `apidSequenceGenerator` and `apidSequenceValidator` (campaign proposal P7, approved by the human at gate 1 on 2026-12-09; not owned by this plan's author). L5-1 left FW_PACKET_FILE expecting 3200.
Procedure: MARK(52); apidSequenceTester.VALIDATE(FW_PACKET_LOG, 0, 1); bracket (3 link samples); FileHandling.fileDownlink.SendFile("apidseq_16m.bin", "apidseq_l52.bin"); apidSequenceTester.VALIDATE(FW_PACKET_FILE, 4000, 10); apidSequenceTester.VALIDATE(FW_PACKET_FILE, 4020, 10); wait 40 s; apidSequenceTester.VALIDATE(FW_PACKET_LOG, 0, 1); bracket (3 link samples); MARK(53).
Window:    Marker(id=52) … Marker(id=53)
Pass rule: named checks declared in the integration test (test_L5_2).
Evidence:  Two SequenceCountMismatch EVRs on FW_PACKET_FILE (4000 against the expected count left by L5-1, then 4020 against 4010), none on FW_PACKET_COMMAND, the two sentinel EVRs, during the downlink; MismatchCount +3.
Planted faults:none

ID:        L6-1
Title:     Ignored APIDs
Purpose:   Proves counts for SPP_IDLE_PACKET and INVALID_UNINITIALIZED are ignored: no event and no counted mismatch.
Covers:    REQ-ApidSequenceValidator-009
Setup:     None.
Procedure: MARK(60); apidSequenceTester.VALIDATE(FW_PACKET_LOG, 0, 1); bracket (3 link samples); apidSequenceTester.VALIDATE(SPP_IDLE_PACKET, 0, 1); apidSequenceTester.VALIDATE(SPP_IDLE_PACKET, 0, 1); apidSequenceTester.VALIDATE(SPP_IDLE_PACKET, 16391, 1); apidSequenceTester.VALIDATE(INVALID_UNINITIALIZED, 7, 1); apidSequenceTester.VALIDATE(INVALID_UNINITIALIZED, 3, 1); apidSequenceTester.VALIDATE(FW_PACKET_LOG, 0, 1); bracket (3 link samples); MARK(61).
Window:    Marker(id=60) … Marker(id=61)
Pass rule: named checks declared in the integration test (test_L6_1).
Evidence:  Seven ValidateDone EVRs, only the two sentinel SequenceCountMismatch EVRs, MismatchCount +1 (the closing sentinel); raw 16391 on an ignored APID returns 7.
Planted faults:none

ID:        L7-1
Title:     Final state
Purpose:   Leaves a mismatch count and per-APID expected counts the auditor recomputes independently.
Covers:    REQ-ApidSequenceValidator-001, REQ-ApidSequenceValidator-004, REQ-ApidSequenceValidator-008, REQ-ApidSequenceValidator-014, REQ-ApidSequenceValidator-017
Setup:     End of run. Since the restart: FW_PACKET_HAND expects 502 (L3-1), FW_PACKET_FILE expects 4030 (L5-2), FW_PACKET_PARAM not validated.
Procedure: MARK(80); apidSequenceTester.VALIDATE(FW_PACKET_LOG, 0, 1); bracket (3 link samples); apidSequenceTester.VALIDATE(FW_PACKET_HAND, 23384, 1); apidSequenceTester.VALIDATE(FW_PACKET_HAND, 23385, 1); apidSequenceTester.VALIDATE(FW_PACKET_FILE, 5000, 1); apidSequenceTester.VALIDATE(FW_PACKET_PARAM, 600, 1); apidSequenceTester.VALIDATE(FW_PACKET_PARAM, 700, 1); apidSequenceTester.VALIDATE(FW_PACKET_LOG, 0, 1); bracket (3 link samples); MARK(81).
Window:    Marker(id=80) … Marker(id=81)
Pass rule: named checks declared in the integration test (test_L7_1).
Evidence:  Three SequenceCountMismatch EVRs, one per APID, each with its own expected count, and the two sentinel EVRs; final MismatchCount beside the count recomputed from commands.jsonl and the uplink counts of the link capture.
Planted faults:none

## 4 Traceability
| REQ | Tests | Note |
|---|---|---|
| REQ-ApidSequenceValidator-001 | UT + L2-4, L7-1 |  |
| REQ-ApidSequenceValidator-002 | UT + L2-2, L2-4, L3-1 |  |
| REQ-ApidSequenceValidator-003 | UT + L0-2, L2-1, L3-1 |  |
| REQ-ApidSequenceValidator-004 | UT + L2-1, L2-2, L2-3, L2-5, L7-1 |  |
| REQ-ApidSequenceValidator-005 | UT + L2-2, L2-3, L2-5, L5-2 |  |
| REQ-ApidSequenceValidator-006 | UT + L4-1 | one system test, which carries no planted fault, so no draw can remove it; the unit tests add the cross-APID cases and are the second verification |
| REQ-ApidSequenceValidator-007 | UT + L2-4, L5-2 |  |
| REQ-ApidSequenceValidator-008 | UT + L2-5, L7-1 |  |
| REQ-ApidSequenceValidator-009 | UT + L6-1 | one system test, which carries no planted fault, so no draw can remove it; the unit test is the second verification |
| REQ-ApidSequenceValidator-010 | waived: UT only | a `ComCfg.Apid` command argument cannot carry a non-member value and SpacePacketDeframer maps unknown APIDs to INVALID_UNINITIALIZED: not reachable in the deployment |
| REQ-ApidSequenceValidator-011 | waived: UT only | thread interleaving cannot be forced or observed from the ground; L2-3 mixes two calling threads without proving concurrency |
| REQ-ApidSequenceValidator-012 | L5-1, L5-2 | Integration Test row; stimulus through the helper, not through GDS file uplink (not-covered item 2) |
| REQ-ApidSequenceValidator-013 | waived: UT only | a Packet Name is indistinguishable from a count on the wire; the behaviour is the absence of a mode, shown by the unit test |
| REQ-ApidSequenceValidator-014 | UT + L0-2, L2-2, L2-3, L3-1, L4-1, L4-2, L7-1 |  |
| REQ-ApidSequenceValidator-015 | UT + L4-2 | one system test, which carries no planted fault, so no draw can remove it; the unit tests are the second verification |
| REQ-ApidSequenceValidator-016 | UT + L4-2 | one system test, which carries no planted fault, so no draw can remove it; the unit tests are the second verification |
| REQ-ApidSequenceValidator-017 | UT + L0-2, L2-2, L3-1, L7-1 | L0-2 and L3-1 W2 get sentinel events with no SET_REPORTING sent since the start; L3-1 disables reporting before the restart; L7-1 gets events with no SET_REPORTING(ENABLED) sent since it |
| REQ-ApidSequenceValidator-018 | UT + L3-1, L4-2 | the channel is sent on change, so it is judged where SET_REPORTING or a restart changes it; L0-2 no longer reads it |
| REQ-ApidSequenceValidator-019 | UT + L3-1, L4-2 | carries the approver's ruling of 2026-12-09: every command emits an event |

## 5 Metrics
- (none)

## 6 Fault menu
Generated from `planted_faults.py` planted fault declarations (`fth planted-faults-menu`): cross_apid (stimulus; L2-4); disturb_expected (uut-state; L2-1); disturb_file_expected (uut-state; L5-1); no_gap (stimulus; L2-2); wrap_break (stimulus; L2-5).

## 7 Not covered
1. The `ComCcsds` rewiring itself (`Svc/Subtopologies/ComCcsds` rewired from `apidManager` to `apidSequenceGenerator` and `apidSequenceValidator` (campaign proposal P7, approved by the human at gate 1 on 2026-12-09; not owned by this plan's author)): the plan assumes it and tests the Validator inside it; whether `ComCcsds` is rewired, and the correctness of that topology change, is not proven here.
2. In-order **GDS file uplink** during a file downlink (the literal scenario of nasa/fprime#6134): fprime-gds 4.4.0 keeps one count per APID for both the packets it frames and the packets it deframes (`fprime_gds/common/communication/ccsds/space_packet.py`, `get_sequence_count` called from `frame` and `deframe`), so its uplink counts on `FW_PACKET_FILE` are not in order once files flow both ways. L5-1 and L5-2 drive in-order counts through the helper instead. A run with GDS file uplink would report true mismatches caused by the ground.
3. REQ-010 (assert on a non-member APID), REQ-011 (concurrent calls), REQ-013 (Packet Name): unit test only; reasons in the traceability notes.
4. `MismatchCount` holding at 4294967295: not reachable on the bench; unit test.
5. The throttle left uncleared by an APID's first count, and a throttle cleared by a match arriving on another thread between two mismatches: not controllable from the ground; unit test.
6. Mismatches from a lossy physical link: the TCP link does not drop packets; gaps are injected through the helper.
7. L0 is desk-checked; marker round-trip, the telemetry packet carrying `MismatchCount`, the event text patterns and the link capture are confirmed on the bench at the stage-2 refresh.
8. `ReportingEnabled` = ENABLED as a telemetry sample before any command changes it: the channel is sent on change and its only sample of a start is written by the first validated count, before any window that could hold it except L3-1 R. At first start the state is shown by behaviour (L0-2: events with no SET_REPORTING sent); the sample is judged after the restart (L3-1 R).

## 8 Decision log
1. 2026-12-09 designer — configuration proposed by the orchestrator (Ref on native Linux, fprime-gds over TCP, no hardware); approved by the human at gate 1 on 2026-12-09.
2. 2026-12-09 designer — the plan assumes proposal P7 (ComCcsds rewired), approved by the human at gate 1 on 2026-12-09; its presence in the build is an entry gate and its correctness is not-covered item 1.
3. 2026-12-09 designer — marker = `CdhCore.cmdDisp.CMD_NO_OP_STRING(<id>)`, as in the seq-scheduler campaign on the same deployment.
4. 2026-12-09 designer — stimulus = helper `Ref.ApidSequenceTester` as a second caller of the validation port; markers and `CMD_NO_OP` are the real uplink path on `FW_PACKET_COMMAND` (L2-1, L2-3, L3-1). One helper serves both plans (proposal T1).
5. 2026-12-09 designer — evidence outside the UUT = Space Packet headers decoded from a capture of the TCP link (bench action `link_counts`, proposal T2).
6. 2026-12-09 designer — no test waits for the throttle: every marker and every helper command is an uplinked command whose matching count on FW_PACKET_COMMAND clears it (SDD §3.5.1), so a planted fault's extra events cannot throttle the next test. Only L4-1 W1 reaches the throttle, with one `VALIDATE_STEP` command.
7. 2026-12-09 designer — each helper APID belongs to one test (LOG: the sentinel of every window, see entry 15; HAND: L2-2 then, after the restart, L3-1 and L7-1; PARAM/UNKNOWN: L2-4; DP: L2-5; IDLE: L4-1; TELEM: L4-2; FILE: L5-1/L5-2), and no planted fault changes the last count a test sends on an APID, so the expected count a later test relies on is unchanged by a fault (the validator always resynchronises to the last received count).
8. 2026-12-09 designer — L3-1 restart = restart of the Ref process with the GDS left running; window R is `reset: false` (wall-clock FSW time).
9. 2026-12-09 designer — max_count = 2; five planted faults over five tests (≥ 2 × max_count), each test also covered by a fault-free test or holding no sole-covered requirement, so every fault can be drawn; two are `uut-state` (`disturb_expected`, `disturb_file_expected`). L4-1 and L4-2 carry no planted fault.
10. 2026-12-09 designer — GDS file uplink is not used as stimulus (not-covered item 2, proposal T3).
11. 2026-12-09 designer — final state = `MismatchCount` recomputed by the auditor from `commands.jsonl` and the link capture with the 14-bit model of SDD §3.5.1.
12. 2026-12-09 designer — REQ-001 and REQ-008 gain L7-1 as a second, fault-free system test; REQ-006, -009, -015 and -016 keep one fault-free system test each plus unit tests; REQ-010/-011/-013 are unit test only (waivers: no test named).
13. 2026-12-09 designer — code used by both plans lives once in `apid_sequence_common/` (human rule: a helper used in both components is shared); the helper's own `breaks` arithmetic is the stated exception.
14. 2026-12-09 approver (gate 1) — approved on two Validator changes, both made here: a command that disables mismatch reporting while mismatches are still tracked (`SET_REPORTING`, REQ-015 to -018, L4-2), and a plain throttle of five cleared on a successful receive in place of the 60 s window (REQ-006, L4-1).
15. 2026-12-09 approver — rulings after the harness build: every command emits an event (`ReportingSet`, REQ-019, checked in L3-1 and L4-2); `update on change` stays and the tests are restructured (sentinel brackets, entry gate 'Evidence with on-change telemetry'; packet `apidval` replaced by `link`; `delta(MismatchCount)` replaced by the rise check; `last(ReportingEnabled)` replaced by the last-sample check of a window with `ReportingSet`); the 16 MiB file and `wait 40 s` are approved (L5-1, L5-2).
16. 2026-12-09 designer — consequences of entry 15: every window gains two sentinel commands, so its event and ValidateDone totals rise by the sentinels' share; L0-2 no longer reads `ReportingEnabled` (REQ-018 moves to L3-1 and L4-2, not-covered item 8); L3-1 gains REQ-014 (count zeroed by the restart); the file-overlap check counts only ValidateDone on FW_PACKET_FILE, because the sentinels' ValidateDone would otherwise span the whole window, and L5-2 gains it.
17. 2026-12-09 designer — the planted faults are unchanged in mechanism; their `fails` lists name the restructured checks. A fault's inserted or moved mismatch changes the rise and the event total exactly as it changed the delta and the total before.
18. 2026-12-09 designer (ruling-delta review round 1) — the sentinel ValidateDone count is a required predicate of each window, so a helper failure reads UNVERIFIED and the check functions lost their unjudged branch; L3-1 R sends CMD_NO_OP and a bracket before MARK(32) and requires `link samples >= 2`, so the first write after the restart has its own telemetry cycles and a missing sample is a FAIL; the ReportingEnabled check is named for what it judges (the last sample).
19. 2026-12-09 approver — "Fix fth. Don't copy shared code.": the test tool of this campaign is `fprime-testing-harness` v0.1.33, commit `49555a614b6c15865e543dba01b8105f9ae40d54` of `lestarch-autobot/fprime-testing-harness` (replaces v0.1.29), pinned in the manifest by `fth manifest --tool`; the plan key `shared_stimulus` pins `../apid_sequence_common`, and the per-plan copies and their identity test are removed. The bench script and the known-answer tests moved to `apid_sequence_bench/`, outside the pinned package: the tool refuses file access and `importlib` in pinned test code.
20. 2026-12-09 designer (harness review round 1) — L2-1 sends `CMD_TEST_CMD_1(1, 2.0, 3)` where it sent `CMD_NO_OP_STRING("APIDVAL")`, and checks `TestCmd1Args` where it checked `NoOpStringReceived(message=APIDVAL)`: `CMD_NO_OP_STRING` is the marker command, which the test tool never hands to a planted fault, so `disturb_expected` could not fire. The fault is keyed on the new command; its mechanism and `fails` are unchanged. For the approver.
21. 2026-12-09 designer (first bench dry run) — the first dry run stopped at the run-start markers: `bench.json` named deployment `Ref`, the test tool put `Ref.` before every command, and `CdhCore.cmdDisp.CMD_NO_OP_STRING` has no such prefix. `bench.json` now has an empty deployment and the tests send full command names. The next run sent every command but judged no window: the test tool names an event or channel row by the last two parts of its name, so `markers.event`, `event_patterns`, `packets` and every event or channel named in a check now use that form (`cmdDisp.NoOpStringReceived`, not the three-part dictionary name). No count, argument, window or threshold changed. For the approver.
22. 2026-12-09 designer (test-design delta, for the approver) — the dry run showed the 16 MiB file downlinked in about 2 s and only the first VALIDATE of L5-1/L5-2 inside it. The link capture now passes the downlink on at no more than 700 KiB/s (about 45 s for the file; entry 16 assumed about 32 s); L5-1 sends one VALIDATE of 200 counts in place of four of 50, and the Generator L5-2 two in place of three (the 9000 run is dropped), because a ground command returns about 21 s after it is sent while a file is downlinked; the overlap is a required predicate read from packet positions in the link capture, replacing the timestamp checks, so a window without the overlap is UNVERIFIED. The predicate judges every VALIDATE and REQUEST on the file APID, so a command that misses the downlink, a planted one included, makes the window UNVERIFIED; the two L5-1 planted faults insert their command before the 3000 command, not after it. File size and the 40 s wait are unchanged; the ValidateDone count checks follow the number of commands, every other check on the unit is unchanged.
