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
  no more than 1 MiB/s, so a 16 MiB file takes about 32 s, and writes every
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

## Development coverage

`fth dev-campaign` makes the development evidence of a plan: unit-test coverage of the component, coverage of
one run of the plan on an instrumented `Ref`, and one run on the uninstrumented `Ref`. The instrumented `Ref`
is never the image a campaign qualifies.

`Ref` runs on the host, so the instrumented `Ref` writes its `.gcda` files beside the `.gcno` files of its
build cache when it stops; no dump command or dump plan is needed, and `fth dev-campaign` reads them with
`--gcda-dir`. The bench stops `Ref` with SIGTERM, which `Ref` handles by leaving `main`, so the files are
complete after the run. gcov adds up the counts of every start of `Ref` inside one run (the `reset` action).

The instrumented build is opt-in. `-DREF_APID_SEQUENCE_COVERAGE=ON` instruments three files only:
`ApidSequenceValidator.cpp`, `ApidSequenceGenerator.cpp` and `ApidSequenceTester.cpp`, with the count
arithmetic of `Svc/Ccsds/Utils/SequenceCount.hpp` that the first two compile in. It goes in a build cache
and an install directory of its own (`DESTDIR`), and its binary is named `Ref-coverage`, so it cannot replace
the uninstrumented `Ref` wherever it is installed:

```bash
cd uut/TestDeploymentsProject/Ref
fprime-util generate --build-cache <cov>/build -DREF_APID_SEQUENCE_COVERAGE=ON
DESTDIR=<cov>/artifacts fprime-util build --build-cache <cov>/build
```

From the campaign directory, with `B=$I/../apid_sequence_bench/apidseq_bench.py`, `C` the component
(`ApidSequenceValidator` or `ApidSequenceGenerator`) and `manifest.json` the manifest of the uninstrumented
`Ref` made as above with `--toolchain-json toolchain-pure.json`:

```bash
python3 $B toolchain uut/TestDeploymentsProject/build-fprime-automatic-native > toolchain-pure.json
python3 $B toolchain <cov>/build > toolchain-coverage.json
fth manifest --uut uut --harness uut --tool <fth checkout> --plan $I/plan.json --menu $I/faults-menu.json \
    --bench $I/bench.json --tests $I --toolchain-json toolchain-coverage.json \
    --image Ref=<cov>/artifacts/Linux/Ref/bin/Ref-coverage -o manifest-coverage.json
(cd uut/Svc/Ccsds/$C && fprime-util check --coverage \
    --pass-through --filter "$(realpath ../Utils/SequenceCount.hpp)" \
    | tee /dev/stderr | grep -E '^(lines|functions|branches): ' > coverage/print-summary.txt)
find <cov>/build -name '*.gcda' -delete          # counts of this run only
fth dev-campaign --out dev-evidence --plan $I/plan.json --tests $I --bench $I/bench.json \
    --ut-coverage uut/Svc/Ccsds/$C/coverage --coverage-run coverage-run --coverage-manifest manifest-coverage.json \
    --coverage-toolchain toolchain-coverage.json --gcda-dir <cov>/build --gcno-root <cov>/build \
    --project-root uut/TestDeploymentsProject --filter ../Svc/Ccsds/$C --filter ../Svc/Ccsds/Utils --gcov gcov \
    --pure-run pure-run --pure-manifest manifest.json --pure-toolchain toolchain-pure.json
```

`fth dev-campaign` runs the plan itself on each `Ref`, one after the other, when `coverage-run` and `pure-run`
do not exist. `fprime-util check --coverage` runs in the component directory, against the unit-test build
cache of the repository root (`fprime-util generate --ut` there), which has the default configuration. It
reports the component directory only, so the `--pass-through --filter` adds `SequenceCount.hpp`, which is code
of the unit kept outside that directory; `print-summary.txt` holds the totals `fth` reads. The system report
holds the files under the project root, which is the tester, and under each `--filter`, which are the
component of the plan and `SequenceCount.hpp`. The plan's `coverage.system` threshold is judged on the
component's files and `SequenceCount.hpp` only, which the plan names in `coverage.system.unit`; the tester's
figures are reported beside them and not judged. Both plans use the same instrumented build; delete the
`.gcda` files before each.
