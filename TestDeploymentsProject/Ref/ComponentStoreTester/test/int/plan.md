# QUAL-FCS — Svc.FileComponentStore on Ref (Linux)

## 0 Scope
- UUT: `Svc.FileComponentStore` and the `Svc.ComponentStore` interface, SHA in the manifest.
- Decision needed at gate 1: system tests run in Ref on a Linux host with `fileComponentStore` (record directory `./store`, `ON_SCHEDULE`, `schedIn` on the 1 Hz rate group) and the harness-only `storeTester` (two `Svc.ComponentStoreClient` port sets, client indices 0 and 1) added to Ref's topology; no hardware; power loss = SIGKILL (the page cache survives, media behaviour is not tested). Forcing constraint: the component has no mission deployment. `ON_REQUEST` mode has no system test. [I] designer's assumption; the human was asked (question 12) and has not answered.
- Ground system: fprime-gds from the manifest.
- Out of scope: other store implementations, a dump command in the UUT, clients other than the tester.

## 1 Entry gates
- L0: desk-checked; bench confirmation pending.
- Stage-1 close: `fprime-util check` on `Svc/FileComponentStore` passes with every row of the SDD unit-test list implemented.
- Image: Ref built from the manifest SHAs; dictionary from that build.
- Marker round trip: `cmdDisp.CMD_NO_OP_STRING("<id>")` echoed as `NoOpStringReceived` with the same decimal id (L0-2).
- Record directory empty at run start (bench recipe removes `./store`).
- Bench actions `restart` (SIGTERM, wait for exit, start), `kill_restart` (SIGKILL at a bench-random time, start; prints `EVIDENCE {"kill_t": …}`), `corrupt <file>` (flip one data byte of the named record file) and `read_store_files` are defined in `bench.json`.
- `boot_event` = `FileHandling.prmDb.PrmFileReadError`, the first event of every start (decision 11).

## 2 Test levels
L0 provenance/feasibility · L2 functional · L3 persistence/restart · L5 fault paths · L6 negative controls · L7 final state. No L4: the request states no performance goal.

## 3 Test entries

Window rule: rows from the **last** `cmdDisp.NoOpStringReceived(id=START)` row that precedes the first `cmdDisp.NoOpStringReceived(id=END)` row following it, through that END row plus the END `cmdDisp.CMD_NO_OP_STRING` command's own `cmdDisp` rows (at most two), inclusive; ordering key `t = epoch·1e6 + fsw`, archive index on ties. Channel rows are those with `t` between the first and last window event. `commands_sent` = commands from the matching START sending (its last sending if re-sent) through the END sending, inclusive.

Standard `complete` block (STD): both markers present; commands_sent == count(event cmdDisp.OpCodeDispatched); event cmdDisp.TooManyCommands count == 0; store samples >= 2.
Standard absence block (ABS): event fileComponentStore.StorageError count == 0; event storeTester.UnexpectedCompletion count == 0.
Packets (named channel sets for `<packet> samples >= n`): store = fileComponentStore.StoresCompleted, fileComponentStore.LoadsCompleted, fileComponentStore.RequestsFailed, fileComponentStore.StoresPending.

ID:        L0-1
Title:     Image identity
Purpose:   Shows the running image reports the versions named in the manifest.
Covers:    —
Setup:     Ref started by the bench, GDS attached.
Procedure: MARK(10); bracket (2 samples); version.VERSION(ALL); bracket (2 samples); MARK(11).
Window:    Marker(id=10) … Marker(id=11)
Pass rule: named checks declared in the integration test (test_L0_1).
Evidence:  Svc.Version events compared with the manifest at deliver
Planted faults:none

ID:        L0-2
Title:     Marker round trip
Purpose:   Shows markers round-trip and the store telemetry packet is sampled.
Covers:    —
Setup:     L0-1 passed.
Procedure: MARK(12); bracket (2 samples); bracket (2 samples); MARK(13).
Window:    Marker(id=12) … Marker(id=13)
Pass rule: named checks declared in the integration test (test_L0_2).
Evidence:  Marker pair; store packet samples
Planted faults:none

ID:        L2-1
Title:     Store then load one record
Purpose:   Shows a stored record completes OK once and loads back with identical bytes.
Covers:    SVC-FCS-001, SVC-FCS-002, SVC-FCS-003, SVC-FCS-037
Setup:     Record directory empty at run start (entry gate).
Procedure: MARK(20); bracket (2 samples); STORE(0, 1, 0x1111, 64, 0x1001); wait(storeTester.StoreDone, 5 s); LOAD(0, 1, 0x1111, 64, 0x1001); bracket (2 samples); MARK(21).
Window:    Marker(id=20) … Marker(id=21)
Pass rule: named checks declared in the integration test (test_L2_1).
Evidence:  StoreDone OK, LoadDone OK mismatches 0, both counters +1
Planted faults:load_wrong_seed

ID:        L2-2
Title:     Largest record and one byte over
Purpose:   Shows the largest record stores and loads, and one byte more completes TOO_LARGE.
Covers:    SVC-FCS-001, SVC-FCS-002, SVC-FCS-041
Setup:     Record directory empty at run start (entry gate).
Procedure: MARK(22); bracket (2 samples); STORE(0, 2, 0x2222, 4096, 0x2002); wait(storeTester.StoreDone, 5 s); LOAD(0, 2, 0x2222, 4096, 0x2002); STORE(0, 3, 0x2222, 4097, 0x2003); LOAD(0, 3, 0x2222, 4097, 0x2003); bracket (2 samples); MARK(23).
Window:    Marker(id=22) … Marker(id=23)
Pass rule: named checks declared in the integration test (test_L2_2).
Evidence:  4096-byte round trip; TOO_LARGE with StoreRejected; record 0.3 absent
Planted faults:erase_before_load

ID:        L2-3
Title:     Two clients, same record number
Purpose:   Shows two clients using one record number each load their own data.
Covers:    SVC-FCS-003, SVC-FCS-037
Setup:     Record directory empty at run start (entry gate).
Procedure: MARK(24); bracket (2 samples); STORE(0, 4, 0x3333, 128, 0x3001); wait(storeTester.StoreDone, 5 s); STORE(1, 4, 0x3333, 128, 0x3002); wait(storeTester.StoreDone, 5 s); LOAD(0, 4, 0x3333, 128, 0x3001); LOAD(1, 4, 0x3333, 128, 0x3002); bracket (2 samples); MARK(25).
Window:    Marker(id=24) … Marker(id=25)
Pass rule: named checks declared in the integration test (test_L2_3).
Evidence:  Two StoreDone OK, two LoadDone OK with different seeds, counters +2
Planted faults:load_short

ID:        L2-4
Title:     Held store: supersede and load the held value (client 0, 64 bytes)
Purpose:   Shows a second store supersedes the first and a load returns the held bytes.
Covers:    SVC-FCS-005, SVC-FCS-026, SVC-FCS-044
Setup:     Record directory empty at run start (entry gate).
Procedure: MARK(26); bracket (2 samples); STORE_STORE_LOAD(0, 5, 0x4444, 64, 0x4001, 0x4002); wait(storeTester.StoreDone, 5 s) (the SUPERSEDED completion); wait(storeTester.StoreDone, 5 s) (the OK completion at the schedule call); bracket (2 samples); MARK(27).
Window:    Marker(id=26) … Marker(id=27)
Pass rule: named checks declared in the integration test (test_L2_4).
Evidence:  StoreDone SUPERSEDED (first seed), LoadDone OK (second seed) before StoreDone OK (second seed)
Planted faults:none

ID:        L2-5
Title:     Held store: supersede and load the held value (client 1, 4096 bytes)
Purpose:   Shows the same as L2-4 for a second client and the largest record.
Covers:    SVC-FCS-005, SVC-FCS-026, SVC-FCS-044
Setup:     Record directory empty at run start (entry gate).
Procedure: MARK(28); bracket (2 samples); STORE_STORE_LOAD(1, 5, 0x4444, 4096, 0x4101, 0x4102); wait(storeTester.StoreDone, 5 s) (the SUPERSEDED completion); wait(storeTester.StoreDone, 5 s) (the OK completion at the schedule call); bracket (2 samples); MARK(29).
Window:    Marker(id=28) … Marker(id=29)
Pass rule: named checks declared in the integration test (test_L2_5).
Evidence:  StoreDone SUPERSEDED (first seed), LoadDone OK (second seed) before StoreDone OK (second seed)
Planted faults:none

ID:        L3-1
Title:     Record survives a restart
Purpose:   Shows the latest value stored OK loads with identical bytes after a restart.
Covers:    SVC-FCS-005, SVC-FCS-008
Setup:     Record directory empty at run start (entry gate).
Procedure: MARK(30); bracket (2 samples); STORE(0, 1, 0x1111, 64, 0x5001); wait(storeTester.StoreDone, 5 s); STORE(0, 1, 0x1111, 64, 0x5002); wait(storeTester.StoreDone, 5 s); MARK(31); action: restart; MARK(32); bracket (2 samples); LOAD(0, 1, 0x1111, 64, 0x5002); bracket (2 samples); MARK(33).
Window:    W1 = Marker(id=30) … Marker(id=31); R = Marker(id=31) … Marker(id=32) (reset window); W2 = Marker(id=32) … Marker(id=33)
Pass rule: named checks declared in the integration test (test_L3_1).
Evidence:  Two StoreDone OK in W1; one boot in R; LoadDone OK with the second seed in W2
Planted faults:load_wrong_seed

ID:        L3-2
Title:     Process kill while re-storing (64 bytes)
Purpose:   Shows a stored record and a record being re-stored load complete after a process kill.
Covers:    SVC-FCS-008
Setup:     Record directory empty at run start (entry gate).
Procedure: MARK(34); bracket (2 samples); STORE(1, 6, 0x6666, 64, 0x6003); wait(storeTester.StoreDone, 5 s); STORE(0, 6, 0x6666, 64, 0x6001); wait(storeTester.StoreDone, 5 s); STORE_ALTERNATE(0, 6, 0x6666, 64, 0x6001, 0x6002, 1000000); MARK(35); action: kill_restart (SIGKILL at a bench-random time within 3 s; prints EVIDENCE kill_t); MARK(36); bracket (2 samples); LOAD(1, 6, 0x6666, 64, 0x6003); LOAD_EITHER(0, 6, 0x6666, 64, 0x6001, 0x6002); bracket (2 samples); MARK(37).
Window:    W1 = Marker(id=34) … Marker(id=35); R = Marker(id=35) … Marker(id=36) (reset window); W2 = Marker(id=36) … Marker(id=37)
Pass rule: named checks declared in the integration test (test_L3_2).
Evidence:  Sentinel LoadDone OK; LoadEitherDone OK full size, mismatches 0; kill time in bench evidence
Planted faults:none

ID:        L3-3
Title:     Process kill while re-storing (4096 bytes)
Purpose:   Shows the same as L3-2 for a 4096-byte record.
Covers:    SVC-FCS-008
Setup:     Record directory empty at run start (entry gate).
Procedure: MARK(38); bracket (2 samples); STORE(1, 3, 0x6666, 4096, 0x7003); wait(storeTester.StoreDone, 5 s); STORE(0, 7, 0x6666, 4096, 0x7001); wait(storeTester.StoreDone, 5 s); STORE_ALTERNATE(0, 7, 0x6666, 4096, 0x7001, 0x7002, 1000000); MARK(39); action: kill_restart (SIGKILL at a bench-random time within 3 s; prints EVIDENCE kill_t); MARK(40); bracket (2 samples); LOAD(1, 3, 0x6666, 4096, 0x7003); LOAD_EITHER(0, 7, 0x6666, 4096, 0x7001, 0x7002); bracket (2 samples); MARK(41).
Window:    W1 = Marker(id=38) … Marker(id=39); R = Marker(id=39) … Marker(id=40) (reset window); W2 = Marker(id=40) … Marker(id=41)
Pass rule: named checks declared in the integration test (test_L3_3).
Evidence:  Sentinel LoadDone OK; LoadEitherDone OK full size, mismatches 0; kill time in bench evidence
Planted faults:none

ID:        L5-1
Title:     One copy damaged on disk
Purpose:   Shows a load with copy A damaged completes OK from copy B.
Covers:    SVC-FCS-009
Setup:     Record directory empty at run start (entry gate).
Procedure: MARK(50); bracket (2 samples); STORE(1, 1, 0x5555, 64, 0x8001); wait(storeTester.StoreDone, 5 s); action: corrupt c1_r1.a (flip one data byte); LOAD(1, 1, 0x5555, 64, 0x8001); STORE(1, 1, 0x5555, 64, 0x8002); wait(storeTester.StoreDone, 5 s); LOAD(1, 1, 0x5555, 64, 0x8002); bracket (2 samples); MARK(51).
Window:    Marker(id=50) … Marker(id=51)
Pass rule: named checks declared in the integration test (test_L5_1).
Evidence:  RecordCopyInvalid(1.1, A, CRC) once; both loads OK
Planted faults:erase_before_load

ID:        L5-2
Title:     Both copies damaged on disk
Purpose:   Shows a load with both copies damaged completes CORRUPT with size zero.
Covers:    SVC-FCS-009, SVC-FCS-022, SVC-FCS-038
Setup:     Record directory empty at run start (entry gate).
Procedure: MARK(52); bracket (2 samples); STORE(1, 2, 0x5555, 64, 0x8003); wait(storeTester.StoreDone, 5 s); action: corrupt c1_r2.a (flip one data byte); action: corrupt c1_r2.b (flip one data byte); LOAD(1, 2, 0x5555, 64, 0x8003); bracket (2 samples); MARK(53).
Window:    Marker(id=52) … Marker(id=53)
Pass rule: named checks declared in the integration test (test_L5_2).
Evidence:  RecordCorrupt(1.2, CRC, CRC); LoadDone CORRUPT size 0; RequestsFailed +1
Planted faults:none

ID:        L5-3
Title:     Record never stored
Purpose:   Shows a load of a record never stored completes NOT_FOUND with size zero.
Covers:    SVC-FCS-018, SVC-FCS-022, SVC-FCS-038
Setup:     Record 1.7 is never stored by any test.
Procedure: MARK(54); bracket (2 samples); LOAD(1, 7, 0x5555, 64, 0x8004); bracket (2 samples); MARK(55).
Window:    Marker(id=54) … Marker(id=55)
Pass rule: named checks declared in the integration test (test_L5_3).
Evidence:  RecordNotFound(1.7); LoadDone NOT_FOUND size 0; RequestsFailed +1
Planted faults:none

ID:        L5-4
Title:     Wrong type tag and short buffer
Purpose:   Shows a wrong type tag completes TAG_MISMATCH and a short buffer BUFFER_TOO_SMALL.
Covers:    SVC-FCS-022, SVC-FCS-041
Setup:     Record directory empty at run start (entry gate).
Procedure: MARK(56); bracket (2 samples); STORE(1, 0, 0x5555, 64, 0x8005); wait(storeTester.StoreDone, 5 s); LOAD(1, 0, 0x5556, 64, 0x8005); LOAD(1, 0, 0x5555, 63, 0x8005); bracket (2 samples); MARK(57).
Window:    Marker(id=56) … Marker(id=57)
Pass rule: named checks declared in the integration test (test_L5_4).
Evidence:  Two failed loads with size 0; two LoadRejected
Planted faults:none

ID:        L6-1
Title:     Rejected requests change nothing
Purpose:   Shows out-of-range requests and erase commands are rejected and change no record.
Covers:    SVC-FCS-041
Setup:     Record directory empty at run start (entry gate).
Procedure: MARK(60); bracket (2 samples); STORE(0, 0, 0x1111, 64, 0x9000); wait(storeTester.StoreDone, 5 s); STORE(0, 8, 0x1111, 64, 0x9001); LOAD(0, 8, 0x1111, 64, 0x9001); ERASE_RECORD(8, 0); ERASE_RECORD(0, 8); ERASE_ALL(0); LOAD(0, 0, 0x1111, 64, 0x9000); bracket (2 samples); MARK(61).
Window:    Marker(id=60) … Marker(id=61)
Pass rule: named checks declared in the integration test (test_L6_1).
Evidence:  INVALID_RECORD twice, three refused erases, sentinel still loads
Planted faults:none

ID:        L6-2
Title:     Erase one record
Purpose:   Shows the erase-record command removes that record only.
Covers:    SVC-FCS-018, SVC-FCS-032
Setup:     L2-3 ran (records 0.4 and 1.4 hold 128 bytes, tag 0x3333, seeds 0x3001 and 0x3002).
Procedure: MARK(62); bracket (2 samples); LOAD(0, 4, 0x3333, 128, 0x3001); ERASE_RECORD(0, 4); LOAD(0, 4, 0x3333, 128, 0x3001); LOAD(1, 4, 0x3333, 128, 0x3002); bracket (2 samples); MARK(63).
Window:    Marker(id=62) … Marker(id=63)
Pass rule: named checks declared in the integration test (test_L6_2).
Evidence:  Load OK, RecordErased(0.4), load NOT_FOUND, record 1.4 still loads
Planted faults:load_short

ID:        L7-1
Title:     Erase, then a known final image read outside the store
Purpose:   Shows both erase commands remove records and new files hold two CRC-protected copies.
Covers:    SVC-FCS-009, SVC-FCS-032
Setup:     L2-3 ran (record 1.4) and L5-1 ran (record 1.1); all earlier tests ran.
Procedure: MARK(70); bracket (2 samples); LOAD(1, 4, 0x3333, 128, 0x3002); ERASE_RECORD(1, 4); LOAD(1, 4, 0x3333, 128, 0x3002); ERASE_ALL(0x45524153); LOAD(1, 1, 0x5555, 64, 0x8002); STORE(0, 0, 0x7777, 256, 0xF1F1); wait(storeTester.StoreDone, 5 s); STORE(1, 0, 0x7777, 256, 0xF2F2); wait(storeTester.StoreDone, 5 s); action: read_store_files (EVIDENCE: name, size and hex of every file in the record directory); bracket (2 samples); MARK(71).
Window:    Marker(id=70) … Marker(id=71)
Pass rule: named checks declared in the integration test (test_L7_1).
Evidence:  Two NOT_FOUND after the erases; bench evidence: exactly four files, each parsed and checked outside the UUT
Planted faults:none

## 4 Traceability
| REQ | Tests | Note |
|---|---|---|
| SVC-FCS-001 | L2-1, L2-2 + UT | L2-1: event storeTester.StoreDone(client=0, record=1, status=OK, seed=0x1001) count == 1; L2-2: event storeTester.StoreDone(client=0, record=2, status=OK, seed=0x2002) count == 1 |
| SVC-FCS-002 | L2-1, L2-2 + UT | L2-1: event storeTester.LoadDone(client=0, record=1, status=OK, size=64, seed=0x1001, mismatches=0) count == 1; L2-2: event storeTester.LoadDone(client=0, record=2, status=OK, size=4096, seed=0x2002, mismatches=0) count == 1 |
| SVC-FCS-003 | L2-1, L2-3 + UT | L2-1: event storeTester.StoreDone(client=0, record=1, status=OK, seed=0x1001) count == 1 AND event storeTester.UnexpectedCompletion count == 0; L2-3: event storeTester.StoreDone(client=0, record=4, status=OK, seed=0x3001) count == 1 AND event storeTester.StoreDone(client=1, record=4, status=OK, seed=0x3002) count == 1 AND event storeTester.UnexpectedCompletion count == 0 |
| SVC-FCS-004 | waived: UT only | threading order is not observable from the ground |
| SVC-FCS-005 | L2-4, L2-5, L3-1 + UT | L2-4: event storeTester.LoadDone(client=0, record=5, status=OK, size=64, seed=0x4002, mismatches=0) count == 1; L2-5: event storeTester.LoadDone(client=1, record=5, status=OK, size=4096, seed=0x4102, mismatches=0) count == 1; L3-1: event storeTester.LoadDone(client=0, record=1, status=OK, size=64, seed=0x5002, mismatches=0) count == 1 |
| SVC-FCS-006 | waived: UT only | file reads are not observable from the ground |
| SVC-FCS-007 | waived: UT only | one system test (L2-3), not counted: second test not designed. unit test is the verification |
| SVC-FCS-008 | L3-1, L3-2, L3-3 + UT | L3-1: event storeTester.LoadDone(client=0, record=1, status=OK, size=64, seed=0x5002, mismatches=0) count == 1; L3-2: event storeTester.LoadDone(client=1, record=6, status=OK, size=64, seed=0x6003, mismatches=0) count == 1; L3-3: event storeTester.LoadDone(client=1, record=3, status=OK, size=4096, seed=0x7003, mismatches=0) count == 1 |
| SVC-FCS-009 | L5-1, L5-2, L7-1 + UT | L5-1: event fileComponentStore.RecordCopyInvalid(client=1, record=1, copy=A, defect=CRC) count == 1 AND event storeTester.LoadDone(client=1, record=1, status=OK, size=64, seed=0x8001, mismatches=0) count == 1; L5-2: event fileComponentStore.RecordCorrupt(client=1, record=2, defectA=CRC, defectB=CRC) count == 1; L7-1: the record directory holds exactly c0_r0.a, c0_r0.b, c1_r0.a, c1_r0.b, each a valid record file of the known data |
| SVC-FCS-010 | waived: UT only | which files a first store writes is observable only with Os stubs |
| SVC-FCS-011 | waived: UT only | needs a fault injected between stores |
| SVC-FCS-012 | waived: UT only | a sequence of Os calls |
| SVC-FCS-013 | waived: UT only | a kill inside a write cannot be placed or shown on this bench (one write per schedule call, SIGKILL keeps the page cache); unit test InterruptedStore forces every interruption point |
| SVC-FCS-014 | waived: UT only | needs copies of chosen generations |
| SVC-FCS-015 | waived: UT only | L5-1 shows it once |
| SVC-FCS-016 | waived: UT only | L5-1 shows it once |
| SVC-FCS-017 | waived: UT only | L5-2 shows it once |
| SVC-FCS-018 | L5-3, L6-2 + UT | L5-3: event fileComponentStore.RecordNotFound(client=1, record=7) count == 1; L6-2: event fileComponentStore.RecordNotFound(client=0, record=4) count == 1 |
| SVC-FCS-019 | waived: UT only | L5-4 shows it once |
| SVC-FCS-020 | waived: UT only | L5-4 shows it once |
| SVC-FCS-021 | waived: UT only | needs a record both corrupt and mismatched |
| SVC-FCS-022 | L5-2, L5-3, L5-4 + UT | L5-2: event storeTester.LoadDone(client=1, record=2, status=CORRUPT, size=0, seed=0x8003, mismatches=0) count == 1; L5-3: event storeTester.LoadDone(client=1, record=7, status=NOT_FOUND, size=0, seed=0x8004, mismatches=0) count == 1; L5-4: event storeTester.LoadDone(client=1, record=0, status=TAG_MISMATCH, size=0, seed=0x8005, mismatches=0) count == 1 AND event storeTester.LoadDone(client=1, record=0, status=BUFFER_TOO_SMALL, size=0, seed=0x8005, mismatches=0) count == 1 |
| SVC-FCS-023 | waived: UT only | no storage fault can be planted on the Linux bench without changing the image |
| SVC-FCS-024 | waived: UT only | Ref is configured ON_SCHEDULE; one image, one mode |
| SVC-FCS-025 | waived: UT only | a schedule call is not observable from the ground; every system store depends on it |
| SVC-FCS-026 | L2-4, L2-5 + UT | L2-4: event storeTester.StoreDone(client=0, record=5, status=SUPERSEDED, seed=0x4001) count == 1; L2-5: event storeTester.StoreDone(client=1, record=5, status=SUPERSEDED, seed=0x4101) count == 1 |
| SVC-FCS-027 | waived: UT only | needs an unconnected schedule input |
| SVC-FCS-028 | waived: UT only | one system test (L6-1), not counted: second test not designed. unit test is the verification |
| SVC-FCS-029 | waived: UT only | the tester cannot send a null buffer |
| SVC-FCS-030 | waived: UT only | one system test (L2-2), not counted: second test not designed. unit test is the verification |
| SVC-FCS-031 | waived: UT only | queue overflow is not reachable at GDS command rates |
| SVC-FCS-032 | L6-2, L7-1 + UT | L6-2: event storeTester.LoadDone(client=0, record=4, status=NOT_FOUND, size=0, seed=0x3001, mismatches=0) count == 1; L7-1: event storeTester.LoadDone(client=1, record=4, status=NOT_FOUND, size=0, seed=0x3002, mismatches=0) count == 1 |
| SVC-FCS-033 | waived: UT only | one system test (L7-1), not counted: second test not designed. unit test is the verification |
| SVC-FCS-034 | waived: UT only | one system test (L6-1), not counted: second test not designed. unit test is the verification |
| SVC-FCS-035 | waived: UT only | no storage fault can be planted |
| SVC-FCS-036 | waived: UT only | needs an erase between a store and the next schedule call |
| SVC-FCS-037 | L2-1, L2-3 + UT | L2-1: delta(fileComponentStore.StoresCompleted) == 1 AND delta(fileComponentStore.LoadsCompleted) == 1; L2-3: delta(fileComponentStore.StoresCompleted) == 2 AND delta(fileComponentStore.LoadsCompleted) == 2 |
| SVC-FCS-038 | L5-2, L5-3 + UT | L5-2: delta(fileComponentStore.RequestsFailed) == 1; L5-3: delta(fileComponentStore.RequestsFailed) == 1 |
| SVC-FCS-039 | waived: Inspection | inspection of the FPP model |
| SVC-FCS-040 | waived: UT only | no storage fault can be planted |
| SVC-FCS-041 | L2-2, L5-4, L6-1 + UT | L2-2: event fileComponentStore.StoreRejected(client=0, record=3, status=TOO_LARGE) count == 1; L5-4: event fileComponentStore.LoadRejected(client=1, record=0, status=TAG_MISMATCH) count == 1 AND event fileComponentStore.LoadRejected(client=1, record=0, status=BUFFER_TOO_SMALL) count == 1; L6-1: event fileComponentStore.StoreRejected(client=0, record=8, status=INVALID_RECORD) count == 1 AND event fileComponentStore.LoadRejected(client=0, record=8, status=INVALID_RECORD) count == 1 |
| SVC-FCS-042 | waived: UT only | one system test (L6-1), not counted: second test not designed. unit test is the verification |
| SVC-FCS-043 | waived: UT only | queue overflow is not reachable at GDS command rates |
| SVC-FCS-044 | L2-4, L2-5 + UT | L2-4: event storeTester.LoadDone(client=0, record=5, status=OK, size=64, seed=0x4002, mismatches=0) count == 1 AND event storeTester.LoadDone(client=0, record=5, status=OK, size=64, seed=0x4002, mismatches=0) precedes event storeTester.StoreDone(client=0, record=5, status=OK, seed=0x4002); L2-5: event storeTester.LoadDone(client=1, record=5, status=OK, size=4096, seed=0x4102, mismatches=0) count == 1 AND event storeTester.LoadDone(client=1, record=5, status=OK, size=4096, seed=0x4102, mismatches=0) precedes event storeTester.StoreDone(client=1, record=5, status=OK, seed=0x4102) |
| SVC-FCS-045 | waived: UT only | needs more than 10 failures of one kind in 60 s; unit test with time control |

## 5 Metrics
- (none)

## 6 Fault menu
Generated from `planted_faults.py` planted fault declarations (`fth planted-faults-menu`): erase_before_load (uut-state; L2-2, L5-1); load_short (stimulus; L2-3, L6-2); load_wrong_seed (harness-expectation; L2-1, L3-1).

## 7 Not covered
- Storage operation failures (SVC-FCS-023, 035, 040) and the event limit (045): no plantable mechanism on a Linux file system without changing the image; unit tests with Os stubs.
- Queue overflow (031, 043): not reachable at GDS command rates; unit tests.
- `ON_REQUEST` mode (024) and mode-versus-connection (027): one image, one configuration; unit tests.
- A kill inside a write (013): cannot be placed or shown on this bench; L3-2 and L3-3 show only that records are complete after a kill at an uncontrolled time. Unit test InterruptedStore forces every interruption point.
- `StoresPending` above zero (038): a held store lasts at most 1 s and is not reliably sampled; unit test Telemetry.
- Real power loss and media behaviour (file-system journal, flash wear): SIGKILL keeps the kernel page cache; not provable on this bench.

## 8 Decision log
1. 2026-12-31 designer — test deployment = Ref on Linux, no hardware, SIGKILL for power loss; human asked (question 12), no answer; DECISION NEEDED at gate 1 (scope line 2).
2. 2026-12-31 designer — marker = `cmdDisp.CMD_NO_OP_STRING` with the decimal id as the string.
3. 2026-12-31 designer — data pattern: byte i (from 0) of a record with seed s is the low 8 bits of x, where x = (s XOR ((i + 1) * 0x9E3779B9)) mod 2^32, x = 0xFFFFFFFF if that is 0, then x ^= x << 13; x ^= x >> 17; x ^= x << 5, each mod 2^32. The tester generates and checks it; the auditor regenerates it for L7-1. Before each load the tester fills the whole destination buffer with the complement of the expected pattern; store and load buffers are separate memory; `mismatches` is counted over the returned `size` bytes and `size` is the returned buffer's size.
4. 2026-12-31 designer — a requirement is counted as system-verified only with two tests that share no planted fault; the others are verified by unit test, reason in the traceability note.
5. 2026-12-31 designer — tester commands (all arguments integers). `STORE(client, record, tag, size, seed)`: fills a store buffer of `size` bytes with the pattern and sends it on `storeOut[client]`; emits `StoreDone(client, record, status, seed)` at the completion. `LOAD(client, record, tag, capacity, seed)`: sends a poisoned buffer of `capacity` bytes on `loadOut[client]`; emits `LoadDone(client, record, status, size, seed, mismatches)` with the returned size and the count of bytes that differ from the pattern of `seed`. `STORE_STORE_LOAD(client, record, tag, size, a, b)`: in one handler sends a store with seed a, a store with seed b and a load expecting b; emits two `StoreDone` and one `LoadDone`. `STORE_ALTERNATE(client, record, tag, size, a, b, n)`: n stores alternating seeds a and b from two buffers, each sent as soon as its buffer is returned; no per-store event; one `StoreAlternateDone` at the end (not reached when the process is killed). `LOAD_EITHER(client, record, tag, capacity, a, b)`: as `LOAD`, compared against both patterns; emits `LoadEitherDone` with the seed of the better match and its mismatches.
6. 2026-12-31 designer — tester events. `Started`: once, when the tester task starts. `UnexpectedCompletion(client, record, status)`: a completion whose buffer address or capacity differs from the request's, a completion with no request outstanding on that port and record, or a second completion for one request. The tester commands respond OK when the request is sent; the completion is reported by event only.
7. 2026-12-31 designer — records used: 0.0 L6-1 then L7-1; 0.1 L2-1, L3-1; 0.2, 0.3 L2-2; 0.4, 1.4 L2-3, L6-2, L7-1; 0.5 L2-4; 1.5 L2-5; 0.6, 1.6 L3-2; 0.7, 1.3 L3-3; 1.1 L5-1; 1.2 L5-2; 1.7 never stored (L5-3); 1.0 L5-4 then L7-1.
8. 2026-12-31 builder, approved by the human ("reorder ok", 2026-12-31 19:54 HST) — `event_reorder_s` = 0.01 s added. Each component stamps its own events, so two threads can be logged in the other order. `fth audit` of a harness shakedown run failed record integrity with `time-not-monotonic: L290: t 1802778229.071795 < previous 1802778229.071796 in epoch 4` (1 us). A backstep within 0.01 s becomes the audit note `time-reordered`; a larger one stays a finding. No check, threshold or procedure changes.
9. 2026-12-31 builder, on the human's ruling "A separate events. b fix" — A: the UUT event `RequestRejected` is replaced by `StoreRejected` and `LoadRejected`, same arguments. Each check that named it now names the event of the request its step sends: L2-2 TOO_LARGE is a store; L5-4 TAG_MISMATCH and BUFFER_TOO_SMALL are loads; L6-1 INVALID_RECORD count == 2 becomes one StoreRejected and one LoadRejected. No procedure changes. B: a store with both copies unreadable completes STORAGE_ERROR and changes nothing; no storage fault can be planted on this bench, so no system check changes and unit tests verify it.
10. 2026-12-31 builder, reviewer finding, pending the human's ruling — named check `event storeTester.StoreAlternateDone count == 0` added to windows W1 and R of L3-2 and L3-3, with its event pattern. Without it both tests pass when the alternating stores fail or run out before the kill, so nothing was being re-stored. No other check, threshold or procedure changes.
11. 2026-12-31 builder, pending the human's ruling — `boot_event` is the first event of a start, not `storeTester.Started`. `fth` opens a new boot at each `boot_event` row; 8 events precede `Started`, so the first start of the run counts as a boot outside a reset window and `fth audit` reports `reboot-outside-reset-window`. At each restart those 8 events would also count as the previous boot. `FileHandling.prmDb.PrmFileReadError` is the first event of every start under two conditions: no test sends a parameter command, and the bench empties its work directory, so no parameter file exists (the bench refuses to start Ref with one). The auditor confirms it on each record: `export-counts.json` counts 4 `boot_event` rows, one start and the three restarts of L3-1, L3-2 and L3-3, and the record integrity line says `noted reboot: 3`. No check, threshold or procedure changes.
12. 2026-12-31 builder, pending the human's ruling — `image_version.harness_in_image` is false: the harness that the manifest names is the `fth` checkout, a test tool that is not built into Ref. `fth rfr` refuses a manifest that names another checkout as the harness, and without this setting `fth manifest` looks for the version of `fth` in the image. The version of the UUT repository, which holds the tests, is still required in the image. No check, threshold or procedure changes.
