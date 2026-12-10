# APIDGEN — Svc.Ccsds.ApidSequenceGenerator on Ref (TestDeploymentsProject/Ref) — L0: desk-checked; bench confirmation pending

## 0 Scope
- UUT: `Svc.Ccsds.ApidSequenceGenerator`, SHA recorded in the manifest at stage 2. This plan is one of two; `ApidSequenceValidator` has its own plan and QL package (`../apid_sequence_validator/`), and each plan runs alone.
- Test configuration — approved by the human at gate 1 on 2026-12-09: `lestarch-autobot/fprime@apid-sequence-split`, `TestDeploymentsProject/Ref`, native Linux on the VM, fprime-gds over the default TCP link (framing `space-packet-space-data-link`), no hardware. Since the first bench dry run the bench capture on that link paces the downlink at 700 KiB/s; this change to the configuration is put to the approver in the last decision-log entry.
- Deployment dependency: `Svc/Subtopologies/ComCcsds` rewired from `apidManager` to `apidSequenceGenerator` and `apidSequenceValidator` (campaign proposal P7, approved by the human at gate 1 on 2026-12-09; not owned by this plan's author). Until it exists no test of this plan can run.
- Harness component (to be built in the DEVELOPMENT lane, not part of the UUT): `apidSequenceTester: Ref.ApidSequenceTester`, a passive component with two output ports of type `Ccsds.ApidSequenceCount`, wired as a second caller of `apidSequenceValidator.validateApidSeqCountIn` and of `apidSequenceGenerator.getApidSeqCountIn`. Commands: `VALIDATE(apid: ComCfg.Apid, first: U16, length: U16)` calls the validation port `length` times with the raw values `first`, `first+1`, … (U16 arithmetic, not masked) and emits `ValidateDone(apid, first, length, lastReturned)`, `lastReturned` being the value the port returned for the last call; `REQUEST(apid: ComCfg.Apid, length: U16)` calls the generation port `length` times and emits `RequestDone(apid, length, first, last, breaks)` where `first`/`last` are the first and last counts returned and `breaks` is the number of returned counts that are not the previous one plus one modulo 16384. The helper computes `breaks` with its own literal `(prev + 1) & 0x3FFF`; it does not include `Svc/Ccsds/Utils/SequenceCount.hpp`, so the unit's arithmetic does not judge itself (a stated exception to the shared-helper rule, for the approver at gate 1).
- Bench recorder (harness, to be built): a capture of the TCP link between Ref and fprime-gds that relays the uplink as it comes and passes the downlink on at no more than 700 KiB/s. Bench action `link_counts` decodes the Space Packet primary headers of both directions from the capture (TM/TC frame headers stripped per CCSDS 132.0-B / 232.0-B, Space Packet header per CCSDS 133.0-B-2 §4.1.3) and writes one EVIDENCE row per packet: direction, APID, sequence count, capture time. It is the evidence outside the UUT's own reporting path.
- Shared test code: `TestDeploymentsProject/Ref/test/int/apid_sequence_common/` is the one home of what both plans use. `names.py` holds the command, event and channel names, the command-name matcher and the one spelling of the consecutive-count check name; `link_counts.py` holds the link-capture decoder, the checks over its rows and the `bracket` and link-row steps. Both `planted_faults.py` and both test modules import it; neither plan directory keeps a copy. Each plan names the directory in `shared_stimulus`, so each plan's manifest pins every Python file of it under `stimulus.files` as `../apid_sequence_common/<file>`, and each package still runs and seals alone.
- The UUT has no events and no telemetry (SDD §4): every UUT fact is read from the helper's `RequestDone` event or from the packet headers on the link. `comQueue.comQueueDepth` is used only as the liveness sample of the window.
- Ground system: fprime-gds through the `fth` pytest plugin; dictionary from the manifest build. Commands are sent by their full dictionary names (`Ref.apidSequenceTester.X`, `ComCcsds.apidSequenceValidator.X`, `CdhCore.cmdDisp.X`); events and channels in checks are named `instance.Name`, the last two parts of the dictionary name, which is how `fth` names record rows.
- Out of scope: sequence-count validation (`ApidSequenceValidator`, own plan), `ApidManager` (deprecated, unchanged), the ground system's own sequence checking.

## 1 Entry gates
- Stage-1 close: `fprime-util check` on `Svc/Ccsds/ApidSequenceGenerator` and on `Ref/ApidSequenceTester` passes with every row of the SDD unit-test list implemented.
- `Svc/Subtopologies/ComCcsds` rewired from `apidManager` to `apidSequenceGenerator` and `apidSequenceValidator` (campaign proposal P7, approved by the human at gate 1 on 2026-12-09; not owned by this plan's author) is approved and present in the manifest build.
- Shared test code: this plan's `shared_stimulus` names `../apid_sequence_common`, and every Python file of it is an entry `../apid_sequence_common/<file>` under `stimulus.files` of this plan's manifest; no copy of its functions exists in this plan's directory.
- Image: Ref built from the manifest SHAs; `version.VERSION ALL` payloads are the manifest's describe strings (L0-1).
- Marker round-trip: `CdhCore.cmdDisp.CMD_NO_OP_STRING("<id>")` echoed as `NoOpStringReceived` once per marker (L0-2); desk-checked from the Ref dictionary and the seq-scheduler campaign's use of the same marker on the same deployment.
- Downlink budget: no window adds more than 10 events; L5-1/L5-2 add one 16 MiB file downlink each, about 45 s at the 700 KiB/s of the bench link; FileDownlink does not pace it.
- Bench recipe: `bench.json` names the Ref binary and run directory, the GDS start command, the link capture (which passes the downlink on at no more than 700 KiB/s), the `link_counts` action, a `reset` template that restarts the Ref process while the GDS keeps running (L3-1), and writes `apidseq_16m.bin` (16 MiB).
- Fresh start: Ref and the GDS are both started for the run; no command is sent before L0-1.
- The helper APIDs (`FW_PACKET_HAND`, `FW_PACKET_PARAM`, `FW_PACKET_COMMAND`, `FW_PACKET_IDLE`, `FW_PACKET_UNKNOWN`, `SPP_IDLE_PACKET`, `INVALID_UNINITIALIZED`) are not downlinked by Ref: shown by an idle link capture before the run.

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
Procedure: MARK(10); CdhCore.version.VERSION(ALL); wait 2 s; MARK(11).
Window:    Marker(id=10) … Marker(id=11)
Pass rule: named checks declared in the integration test (test_L0_1).
Evidence:  EVRs FrameworkVersion / ProjectVersion beside manifest.json repos[].describe.
Planted faults:none

ID:        L0-2
Title:     Marker round-trip and downlink baseline
Purpose:   Proves the marker round-trips and every downlinked APID carries consecutive counts on an idle link.
Covers:    REQ-ApidSequenceGenerator-002, REQ-ApidSequenceGenerator-003
Setup:     Directly after L0-1.
Procedure: MARK(12); wait 5 s; bracket (2 link samples); MARK(13).
Window:    Marker(id=12) … Marker(id=13)
Pass rule: named checks declared in the integration test (test_L0_2).
Evidence:  Per-APID count lists of the link capture (events, telemetry): each consecutive.
Planted faults:none

ID:        L2-1
Title:     First count and increment
Purpose:   Proves an APID's first count after startup is 0 and later counts are consecutive.
Covers:    REQ-ApidSequenceGenerator-001, REQ-ApidSequenceGenerator-002
Setup:     FW_PACKET_HAND not requested since start (it is not downlinked by Ref — confirmed at stage 2).
Procedure: MARK(20); apidSequenceTester.REQUEST(FW_PACKET_HAND, 1); apidSequenceTester.REQUEST(FW_PACKET_HAND, 4); bracket (2 link samples); MARK(21).
Window:    Marker(id=20) … Marker(id=21)
Pass rule: named checks declared in the integration test (test_L2_1).
Evidence:  RequestDone(HAND, 1, 0, 0, 0) then RequestDone(HAND, 4, 1, 4, 0).
Planted faults:request_other_apid

ID:        L2-2
Title:     APID independence
Purpose:   Proves requests on one APID leave the count of another APID unchanged.
Covers:    REQ-ApidSequenceGenerator-003, REQ-ApidSequenceGenerator-004
Setup:     FW_PACKET_PARAM and FW_PACKET_COMMAND not requested since start and used by no other test (neither is downlinked by Ref — confirmed at stage 2).
Procedure: MARK(22); apidSequenceTester.REQUEST(FW_PACKET_PARAM, 3); apidSequenceTester.REQUEST(FW_PACKET_COMMAND, 2); apidSequenceTester.REQUEST(FW_PACKET_PARAM, 2); apidSequenceTester.REQUEST(FW_PACKET_COMMAND, 1); bracket (2 link samples); MARK(23).
Window:    Marker(id=22) … Marker(id=23)
Pass rule: named checks declared in the integration test (test_L2_2).
Evidence:  Four RequestDone EVRs: PARAM 0..2, COMMAND 0..1, PARAM 3..4, COMMAND 2; downlink counts of the link capture undisturbed.
Planted faults:extra_request

ID:        L2-3
Title:     Reserved APIDs are counted
Purpose:   Proves SPP_IDLE_PACKET and INVALID_UNINITIALIZED each hold their own count like any other member.
Covers:    REQ-ApidSequenceGenerator-004
Setup:     Neither APID requested since start.
Procedure: MARK(24); apidSequenceTester.REQUEST(SPP_IDLE_PACKET, 2); apidSequenceTester.REQUEST(INVALID_UNINITIALIZED, 3); apidSequenceTester.REQUEST(SPP_IDLE_PACKET, 1); bracket (2 link samples); MARK(25).
Window:    Marker(id=24) … Marker(id=25)
Pass rule: named checks declared in the integration test (test_L2_3).
Evidence:  Three RequestDone EVRs: SPP_IDLE_PACKET 0..1, INVALID_UNINITIALIZED 0..2, SPP_IDLE_PACKET 2.
Planted faults:none

ID:        L2-4
Title:     Wrap from 16383 to 0
Purpose:   Proves counts run 0 to 16383 without a break and the next count is 0.
Covers:    REQ-ApidSequenceGenerator-002, REQ-ApidSequenceGenerator-008
Setup:     FW_PACKET_IDLE not requested since start and used by no other test (not downlinked by Ref — confirmed at stage 2).
Procedure: MARK(26); apidSequenceTester.REQUEST(FW_PACKET_IDLE, 16383); apidSequenceTester.REQUEST(FW_PACKET_IDLE, 3); bracket (2 link samples); MARK(27).
Window:    Marker(id=26) … Marker(id=27)
Pass rule: named checks declared in the integration test (test_L2_4). metrics: t(event apidSequenceTester.RequestDone(apid=FW_PACKET_IDLE, length=16383)) - t(apidSequenceTester.REQUEST sent) <= 5 s (16383 guarded port calls in the command dispatcher's thread; 5 s bounds the time the dispatcher is held — measured at stage 2, the threshold is not relaxed).
Evidence:  RequestDone(IDLE, 16383, 0, 16382, 0) then RequestDone(IDLE, 3, 16383, 1, 0).
Planted faults:short_wrap

ID:        L3-1
Title:     Counts restart at 0
Purpose:   Proves the first count issued on every APID after a restart is 0.
Covers:    REQ-ApidSequenceGenerator-001
Setup:     FW_PACKET_HAND at 5 before the restart (L2-1). GDS keeps running across the restart.
Procedure: MARK(30); apidSequenceTester.REQUEST(FW_PACKET_HAND, 1); bracket (2 link samples); MARK(31); action: restart the Ref process; bracket (2 link samples); MARK(32); apidSequenceTester.REQUEST(FW_PACKET_HAND, 2); bracket (2 link samples); MARK(33).
Window:    W1 = Marker(id=30) … Marker(id=31); R = Marker(id=31) … Marker(id=32); W2 = Marker(id=32) … Marker(id=33)
Pass rule: named checks declared in the integration test (test_L3_1).
Evidence:  After the restart: RequestDone(HAND, 2, 0, 1, 0); link capture shows each APID's first packet with count 0.
Planted faults:none

ID:        L5-1
Title:     Downlink counts while the same APID is uplinked
Purpose:   Proves downlinked file packets carry consecutive counts while counts arrive on the file APID.
Covers:    REQ-ApidSequenceGenerator-002, REQ-ApidSequenceGenerator-007
Setup:     Depends on `Svc/Subtopologies/ComCcsds` rewired from `apidManager` to `apidSequenceGenerator` and `apidSequenceValidator` (campaign proposal P7, approved by the human at gate 1 on 2026-12-09; not owned by this plan's author). File `apidseq_16m.bin` (16 MiB, written by the bench recipe) present in Ref's run directory.
Procedure: MARK(50); FileHandling.fileDownlink.SendFile("apidseq_16m.bin", "apidseq_g51.bin"); apidSequenceTester.VALIDATE(FW_PACKET_FILE, 3000, 200); wait 40 s; bracket (2 link samples); MARK(51).
Window:    Marker(id=50) … Marker(id=51)
Pass rule: named checks declared in the integration test (test_L5_1).
Evidence:  FileSent EVR; the FW_PACKET_FILE count list of the link capture is consecutive across the ValidateDone EVR.
Planted faults:steal_file_count

ID:        L5-2
Title:     Downlink counts while the uplink has gaps
Purpose:   Proves gaps in counts received on the file APID do not disturb its downlinked counts.
Covers:    REQ-ApidSequenceGenerator-003, REQ-ApidSequenceGenerator-007, REQ-ApidSequenceGenerator-008
Setup:     Depends on `Svc/Subtopologies/ComCcsds` rewired from `apidManager` to `apidSequenceGenerator` and `apidSequenceValidator` (campaign proposal P7, approved by the human at gate 1 on 2026-12-09; not owned by this plan's author).
Procedure: MARK(52); FileHandling.fileDownlink.SendFile("apidseq_16m.bin", "apidseq_g52.bin"); apidSequenceTester.VALIDATE(FW_PACKET_FILE, 100, 5); apidSequenceTester.VALIDATE(FW_PACKET_FILE, 16383, 2); CdhCore.cmdDisp.CMD_NO_OP(); CdhCore.cmdDisp.CMD_NO_OP(); CdhCore.cmdDisp.CMD_NO_OP(); CdhCore.cmdDisp.CMD_NO_OP(); CdhCore.cmdDisp.CMD_NO_OP(); wait 40 s; bracket (2 link samples); MARK(53).
Window:    Marker(id=52) … Marker(id=53)
Pass rule: named checks declared in the integration test (test_L5_2).
Evidence:  FileSent EVR; every downlinked APID's count list in the link capture is consecutive although the uplink side saw jumps.
Planted faults:none

ID:        L6-1
Title:     Validation traffic issues no count
Purpose:   Proves counts received for validation on an APID do not advance its issued count.
Covers:    REQ-ApidSequenceGenerator-002, REQ-ApidSequenceGenerator-003
Setup:     FW_PACKET_UNKNOWN is requested by no other test (not downlinked by Ref — confirmed at stage 2).
Procedure: MARK(60); apidSequenceTester.REQUEST(FW_PACKET_UNKNOWN, 2); apidSequenceTester.VALIDATE(FW_PACKET_UNKNOWN, 700, 10); apidSequenceTester.REQUEST(FW_PACKET_UNKNOWN, 2); bracket (2 link samples); MARK(61).
Window:    Marker(id=60) … Marker(id=61)
Pass rule: named checks declared in the integration test (test_L6_1).
Evidence:  Two RequestDone EVRs on FW_PACKET_UNKNOWN whose counts join without a gap around ten validated counts.
Planted faults:none

ID:        L7-1
Title:     Final state
Purpose:   Leaves next counts the auditor recomputes from the command record and the link capture alone.
Covers:    REQ-ApidSequenceGenerator-002, REQ-ApidSequenceGenerator-003, REQ-ApidSequenceGenerator-004
Setup:     End of run.
Procedure: MARK(80); apidSequenceTester.REQUEST(FW_PACKET_HAND, 1); apidSequenceTester.REQUEST(FW_PACKET_PARAM, 1); apidSequenceTester.REQUEST(FW_PACKET_COMMAND, 1); apidSequenceTester.REQUEST(FW_PACKET_IDLE, 1); apidSequenceTester.REQUEST(FW_PACKET_UNKNOWN, 1); apidSequenceTester.REQUEST(SPP_IDLE_PACKET, 1); apidSequenceTester.REQUEST(INVALID_UNINITIALIZED, 1); bracket (2 link samples); MARK(81).
Window:    Marker(id=80) … Marker(id=81)
Pass rule: named checks declared in the integration test (test_L7_1).
Evidence:  Seven RequestDone EVRs beside the per-APID sums of REQUEST lengths in commands.jsonl since the restart.
Planted faults:none

## 4 Traceability
| REQ | Tests | Note |
|---|---|---|
| REQ-ApidSequenceGenerator-001 | UT + L2-1, L3-1 |  |
| REQ-ApidSequenceGenerator-002 | UT + L0-2, L2-1, L2-4, L5-1, L6-1, L7-1 |  |
| REQ-ApidSequenceGenerator-003 | UT + L0-2, L2-2, L5-2, L6-1, L7-1 |  |
| REQ-ApidSequenceGenerator-004 | UT + L2-2, L2-3, L7-1 |  |
| REQ-ApidSequenceGenerator-005 | waived: UT only | a `ComCfg.Apid` command argument cannot carry a non-member value, and Ref's com packet descriptors are all members: not reachable in the deployment |
| REQ-ApidSequenceGenerator-006 | waived: UT only | thread interleaving cannot be forced or observed from the ground; L5-2 has two calling threads without proving concurrency |
| REQ-ApidSequenceGenerator-007 | L5-1, L5-2 | Integration Test row; uplink side driven through the helper, not through GDS file uplink (not-covered item 2) |
| REQ-ApidSequenceGenerator-008 | UT + L2-4, L5-2 |  |

## 5 Metrics
- L2-4: t(event apidSequenceTester.RequestDone(apid=FW_PACKET_IDLE, length=16383)) - t(apidSequenceTester.REQUEST sent) <= 5 s

## 6 Fault menu
Generated from `planted_faults.py` planted fault declarations (`fth planted-faults-menu`): extra_request (uut-state; L2-2); request_other_apid (stimulus; L2-1); short_wrap (stimulus; L2-4); steal_file_count (uut-state; L5-1).

## 7 Not covered
1. The `ComCcsds` rewiring itself (`Svc/Subtopologies/ComCcsds` rewired from `apidManager` to `apidSequenceGenerator` and `apidSequenceValidator` (campaign proposal P7, approved by the human at gate 1 on 2026-12-09; not owned by this plan's author)): the plan assumes it and tests the Generator inside it; whether `ComCcsds` is rewired, and the correctness of that topology change, is not proven here.
2. **GDS file uplink** as the uplink traffic of REQ-007 (the literal scenario of nasa/fprime#6134): fprime-gds 4.4.0 shares one count per APID between framing and deframing, so it would also log false downlink warnings of its own; the uplink side of L5-1/L5-2 is driven through the helper. The ground system's warning log is not evidence in this plan.
3. REQ-005 (assert on a non-member APID) and REQ-006 (concurrent requests): unit test only; reasons in the traceability notes.
4. A count issued for a packet that is then not sent (SDD §6): caller behaviour, not the UUT's.
5. Endurance over more than one wrap of a downlinked APID (16384 real packets): L2-4 wraps a helper APID instead.
6. L0 is desk-checked; marker round-trip, which APIDs Ref downlinks, the event text patterns and the link capture are confirmed on the bench at the stage-2 refresh.

## 8 Decision log
1. 2026-12-09 designer — configuration proposed by the orchestrator (Ref on native Linux, fprime-gds over TCP, no hardware); approved by the human at gate 1 on 2026-12-09.
2. 2026-12-09 designer — the plan assumes proposal P7 (ComCcsds rewired), approved by the human at gate 1 on 2026-12-09; its presence in the build is an entry gate and its correctness is not-covered item 1.
3. 2026-12-09 designer — marker = `CdhCore.cmdDisp.CMD_NO_OP_STRING(<id>)`, as in the seq-scheduler campaign on the same deployment.
4. 2026-12-09 designer — the UUT has no ground interface, so counts are read through helper `Ref.ApidSequenceTester` (a second caller of the generation port, on APIDs Ref does not downlink) and from the link. One helper serves both plans (proposal T1).
5. 2026-12-09 designer — evidence outside the UUT and outside the helper = Space Packet headers decoded from a capture of the TCP link (bench action `link_counts`, proposal T2).
6. 2026-12-09 designer — each helper APID belongs to one test before the final state (HAND: L2-1, L3-1; PARAM/COMMAND: L2-2; SPP_IDLE_PACKET/INVALID_UNINITIALIZED: L2-3; IDLE: L2-4; UNKNOWN: L6-1 and the target of `request_other_apid`); checks that follow a faultable test judge joins or recomputed values, so no planted fault ripples.
7. 2026-12-09 designer — L3-1 restart = restart of the Ref process with the GDS left running; window R is `reset: false` (wall-clock FSW time).
8. 2026-12-09 designer — max_count = 2; four planted faults over four tests (≥ 2 × max_count); two are `uut-state` (`extra_request`, `steal_file_count`).
9. 2026-12-09 designer — GDS file uplink is not used as stimulus (not-covered item 2, proposal T3).
10. 2026-12-09 designer — final state = next count per helper APID recomputed by the auditor from `commands.jsonl`, plus the downlink count lists of the link capture.
11. 2026-12-09 designer — REQ-005/-006 are unit test only.
12. 2026-12-09 designer — code used by both plans lives once in `apid_sequence_common/` (human rule: a helper used in both components is shared).
13. 2026-12-09 designer — the helper computes `breaks` with its own literal arithmetic and does not include `SequenceCount.hpp`: an independent oracle, a stated exception to the shared-helper rule for the approver at gate 1.
14. 2026-12-09 designer — L5-1/L5-2 require file packets after the last ValidateDone, so a count taken during the downlink is always followed by a judged packet (review round 1).
15. 2026-12-09 approver (gate 1) — the test configuration, proposal P7, the shared `Svc/Ccsds/Utils` helper, `Ref.ApidSequenceTester` and proposals T1 to T8 are approved; this plan and the Generator are approved unchanged. The two changes the approver required are to the Validator only.
16. 2026-12-09 approver — after the harness build showed the 512 KiB file downlinked in 1.0 s, unpaced: the file is 16 MiB (`apidseq_16m.bin`, about 32 s) and L5-1/L5-2 wait 40 s; no check changed.
17. 2026-12-09 approver — "Fix fth. Don't copy shared code.": the test tool of this campaign is `fprime-testing-harness` v0.1.33, commit `49555a614b6c15865e543dba01b8105f9ae40d54` of `lestarch-autobot/fprime-testing-harness` (replaces v0.1.29), pinned in the manifest by `fth manifest --tool`; the plan key `shared_stimulus` pins `../apid_sequence_common`, and the per-plan copies and their identity test are removed. The bench script and the known-answer tests moved to `apid_sequence_bench/`, outside the pinned package: the tool refuses file access and `importlib` in pinned test code.
18. 2026-12-09 designer (harness review round 1) — L3-1 window R held only a required predicate, which the test tool reads as UNVERIFIED, so L3-1 could not pass. R now waits two link samples after the restart, requires them, and carries the first-count-is-0 check, which W2 keeps; W1 waits two link samples so its completion rule does not depend on pacing. For the approver.
19. 2026-12-09 designer (first bench dry run) — the first dry run stopped at the run-start markers: `bench.json` named deployment `Ref`, the test tool put `Ref.` before every command, and `CdhCore.cmdDisp.CMD_NO_OP_STRING` has no such prefix. `bench.json` now has an empty deployment and the tests send full command names. The next run sent every command but judged no window: the test tool names an event or channel row by the last two parts of its name, so `markers.event`, `event_patterns`, `packets` and every event or channel named in a check now use that form (`cmdDisp.NoOpStringReceived`, not the three-part dictionary name). No count, argument, window or threshold changed. For the approver.
20. 2026-12-09 designer (test-design delta, for the approver) — the dry run showed the 16 MiB file downlinked in about 2 s and only the first VALIDATE of L5-1/L5-2 inside it. The link capture now passes the downlink on at no more than 700 KiB/s (about 45 s for the file; entry 16 assumed about 32 s); L5-1 sends one VALIDATE of 200 counts in place of four of 50, and the Generator L5-2 two in place of three (the 9000 run is dropped), because a ground command returns about 21 s after it is sent while a file is downlinked; the overlap is a required predicate read from packet positions in the link capture, replacing the timestamp checks, so a window without the overlap is UNVERIFIED. The predicate judges every VALIDATE and REQUEST on the file APID, so a command that misses the downlink, a planted one included, makes the window UNVERIFIED; the two L5-1 planted faults insert their command before the 3000 command, not after it. File size and the 40 s wait are unchanged; the ValidateDone count checks follow the number of commands, every other check on the unit is unchanged. L3-1 window R reads only link rows from its own opening marker on.
