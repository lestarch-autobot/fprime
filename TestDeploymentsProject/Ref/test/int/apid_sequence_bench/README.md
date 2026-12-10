# APID sequence system tests

System tests of `Svc::Ccsds::ApidSequenceValidator` (plan APIDVAL, campaign `apidval`) and
`Svc::Ccsds::ApidSequenceGenerator` (plan APIDGEN, campaign `apidgen`) on the `Ref` deployment, run as a native
Linux process with `fprime-gds` over TCP. They are written for the `fth` test tool
(`fprime-testing-harness`). The two plans are independent: each has its own directory, manifest and package.

| Path (under `TestDeploymentsProject/Ref/test/int/`) | Content |
|---|---|
| `apid_sequence_validator/`, `apid_sequence_generator/` | One plan each: `plan.json` and its rendering `plan.md`, `test_<ID>.py` (one per plan test), `apidval_common.py` or `apidgen_common.py` (check functions of that plan), `planted_faults.py`, `faults-menu.json` (`fth planted-faults-menu plan.json`), `bench.json` |
| `apid_sequence_common/names.py` | Command, event and channel names and the check names both plans use |
| `apid_sequence_common/link_counts.py` | Decoder of the captured link into Space Packet rows, and the check functions over those rows |
| `apid_sequence_bench/apidseq_bench.py` | Bench actions: install and start `Ref`, the ground system and the link capture; restart `Ref`; write the link rows into the record |
| `apid_sequence_bench/kat/` | Known-answer tests of the decoder and of every check function, and static checks that each planted fault changes one send of its own test and that every window declares a check |
| `../../ApidSequenceTester/` | The harness component `Ref.apidSequenceTester` the tests command |

## Shared code

`apid_sequence_common/` is the one home of the code both plans use. Each `plan.json` names it in
`shared_stimulus` (`fth` v0.1.33, commit `49555a61`), so `fth` makes it importable under that name and pins every
Python file of it in each manifest as `../apid_sequence_common/<file>`. Neither plan directory holds a copy.

The bench script and the known-answer tests are not in that package: `fth` refuses file access and `importlib`
in pinned test code, and both need them. They are in `apid_sequence_bench/`, pinned by the harness commit.

## Evidence

- Events, telemetry and commands come from the recorder and the command log, as in any `fth` run.
- The link capture is a TCP relay the bench puts between `Ref` and the ground system. It passes the downlink on at
  no more than 700 KiB/s, so a 16 MiB file takes about 45 s, and writes every
  block of bytes it relays to `link-capture.jsonl` in the record. The bench action `link_counts` decodes the
  file with `link_counts.decode` and writes one evidence row per Space Packet. The decoder follows the CCSDS
  frame and packet formats and uses no ground system code.
- A connection number in the rows counts the starts of `Ref`: `Ref` connects once per start.
- Idle packets (`SPP_IDLE_PACKET`) on the downlink are written by `Svc::ComAggregator`, which asks no
  component for their count; no downlink check reads them.
- Check functions read the record only. Test code reads no file.

## Running

Build `Ref` (`TestDeploymentsProject/Ref`). From a campaign directory in which `uut` is this repository, for
`P` either `apid_sequence_validator` or `apid_sequence_generator`:

```bash
I=uut/TestDeploymentsProject/Ref/test/int/$P
export PYTHONDONTWRITEBYTECODE=1
fth verify-plan $I/plan.json --tests $I --bench $I/bench.json
fth manifest --uut uut --harness uut --tool <fth checkout> --plan $I/plan.json --menu $I/faults-menu.json \
    --bench $I/bench.json --tests $I \
    --image Ref=uut/TestDeploymentsProject/build-artifacts/Linux/Ref/bin/Ref -o manifest.json
fth run --run-dir <new directory> --manifest manifest.json --plan $I/plan.json \
    --bench $I/bench.json --tests $I --unsealed
```

Known-answer tests, with no bench:

```bash
cd TestDeploymentsProject/Ref/test/int/apid_sequence_bench && python3 -m pytest kat
```

## Limits

- One run at a time on a host: the ground system listens on port 50000 and the link capture on 50001.
- `Ref` runs in `bench-work/` under the campaign directory; `flash` empties that directory.
- The time of a link row is the host time at which the capture relayed the bytes. Checks that compare it
  with an event time rely on `Ref` and the bench being one host with one clock.
