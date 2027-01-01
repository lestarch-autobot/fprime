# QUAL-FCS dry runs: progress summary

Written 2027-01-01 08:12 UTC. Work in progress, not run-for-record evidence.

- UUT: `f119dfe342d3d84879923eb4fe20eebc878fd011`
- Harness: `e98e876da57a3b9d222cdca0de0d5ab45d06958a`

| Run | Planted fault | PASS | Not PASS | Failed checks |
| --- | --- | --- | --- | --- |
| a1 | none | 17 of 17 |  |  |
| b1 | L2-1: load_wrong_seed | 16 of 17 | L2-1 FAIL | `event storeTester.LoadDone(client=0, record=1, status=OK, size=64, seed=0x1001, mismatches=0) count == 1` |
| b2 | L3-1: load_wrong_seed | 16 of 17 | L3-1 FAIL | `event storeTester.LoadDone(client=0, record=1, status=OK, size=64, seed=0x5002, mismatches=0) count == 1` |
| b3 | L2-2: erase_before_load | 16 of 17 | L2-2 FAIL | `event storeTester.LoadDone(client=0, record=2, status=OK, size=4096, seed=0x2002, mismatches=0) count == 1` |
| b4 | L5-1: erase_before_load | 16 of 17 | L5-1 FAIL | `event fileComponentStore.RecordCopyInvalid(client=1, record=1, copy=A, defect=CRC) count == 1`<br>`event storeTester.LoadDone(client=1, record=1, status=OK, size=64, seed=0x8001, mismatches=0) count == 1` |
| b5 | L2-3: load_short | 16 of 17 | L2-3 FAIL | `event storeTester.LoadDone(client=0, record=4, status=OK, size=128, seed=0x3001, mismatches=0) count == 1`<br>`delta(fileComponentStore.LoadsCompleted) == 2` |
| b6 | L6-2: load_short | 16 of 17 | L6-2 FAIL | `event storeTester.LoadDone(client=1, record=4, status=OK, size=128, seed=0x3002, mismatches=0) count == 1` |
| c1 | none | 17 of 17 |  |  |
| r1 | L2-2: erase_before_load, L3-1: load_wrong_seed | 15 of 17 | L2-2 FAIL, L3-1 FAIL | `event storeTester.LoadDone(client=0, record=2, status=OK, size=4096, seed=0x2002, mismatches=0) count == 1`<br>`event storeTester.LoadDone(client=0, record=1, status=OK, size=64, seed=0x5002, mismatches=0) count == 1` |
