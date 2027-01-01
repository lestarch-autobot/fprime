# QUAL-FCS dry runs: progress summary

Written 2027-01-01 07:36 UTC. Work in progress, not run-for-record evidence.

- UUT: `f119dfe342d3d84879923eb4fe20eebc878fd011`
- Harness: `e98e876da57a3b9d222cdca0de0d5ab45d06958a`

| Run | Planted fault | PASS | Not PASS | Failed checks |
| --- | --- | --- | --- | --- |
| a1 | none | 17 of 17 |  |  |
| b1 | L2-1: load_wrong_seed | 16 of 17 | L2-1 FAIL | `event storeTester.LoadDone(client=0, record=1, status=OK, size=64, seed=0x1001, mismatches=0) count == 1` |
| b2 | L3-1: load_wrong_seed | 16 of 17 | L3-1 FAIL | `event storeTester.LoadDone(client=0, record=1, status=OK, size=64, seed=0x5002, mismatches=0) count == 1` |
| b3 | | in progress | | |
