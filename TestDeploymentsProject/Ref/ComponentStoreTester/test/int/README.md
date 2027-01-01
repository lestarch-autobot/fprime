# FileComponentStore system tests

The 17 tests of [`plan.md`](plan.md), run on the `Ref` deployment as a native Linux process with `fprime-gds`, by the
`fth` test tool (`fprime-testing-harness`). Each `test_<ID>` function sends the plan's procedure between two record
markers and declares the plan's named checks; `fth` judges them over the recorded window.

| File | Content |
|---|---|
| `plan.json`, `plan.md` | The approved plan and its rendering (`fth render-plan`) |
| `test_<ID>.py` | One plan test: commands, waits and named checks |
| `planted_faults.py`, `faults-menu.json` | The three planted faults, the `final_image` helper, and the generated menu |
| `bench.json`, [`../bench/fcs_bench.py`](../bench/fcs_bench.py) | The bench: `Ref` runs in `./bench-work`, its records are in `./bench-work/store` |
| [`../kat`](../kat/test_final_image_kat.py) | Known-answer tests of `final_image` |

Stimulus and observation come from the test component [`ComponentStoreTester`](../../docs/sdd.md).

Bench actions: `restart` (SIGTERM, wait, start), `kill_restart` (SIGKILL within 3 s, start), `corrupt_<file>` (flip the
first data byte of a record file), `read_store_files` (number of files in the record directory, then the name, size and
content of each). Both restarts fail when `Ref` had already exited. No start is made with a parameter file in the work
directory, because the boot event would be missing. The console output of `Ref` is `record/raw/ref.out`.

## Running

Build `TestDeploymentsProject`, then, from a directory that holds this checkout as `uut` and the `fth` checkout (v0.1.29,
installed with `pip install -e harness`) as `harness`:

```bash
T=uut/TestDeploymentsProject/Ref/ComponentStoreTester/test/int
python -B -m pytest -p no:cacheprovider $T/../kat
fth verify-plan $T/plan.json --tests $T --bench $T/bench.json
fth verify-stimulus $T/plan.json --tests $T
fth manifest --uut uut --harness harness --plan $T/plan.json --menu $T/faults-menu.json --bench $T/bench.json \
    --tests $T --image Ref=uut/TestDeploymentsProject/build-artifacts/Linux/Ref/bin/Ref -o manifest.json
fth run --run-dir runs/dry-1 --manifest manifest.json --plan $T/plan.json --bench $T/bench.json --tests $T --unsealed
```

Add `--plant <TEST>=<FAULT>` for a development run with one planted fault. Each run needs a new run directory.

The dry runs are one clean run and one run per planted fault and test, each audited. Then, in place of `fth vectors`:

```bash
fth audit --run-dir runs/dry-1 --manifest manifest.json --plan $T/plan.json --bench $T/bench.json --tests $T --unsealed
python3 $T/../bench/judge_vectors.py $T/plan.json vectors runs/dry-1 runs/<planted run>...
```

Tool limit: `fth vectors` of v0.1.29 judges only plans whose checks are in `plan.json`. This plan's checks are in the test
functions, so `fth/engine.py:496` refuses it ("plan.json declares no checks"). `judge_vectors.py` applies the same
comparison, `fth.vectors.verdict_problems`, to the verdicts of the runner and of the auditor. A planted run is judged
only when it is a sealed draw (`fth draw`) of one fault, because `fth audit` fails every `--plant` record.

`test/evidence/` holds summaries that name the fault of each run. It exists only on the work-in-progress branch: never
commit it to `component-store` or put it in `rfr-input`, because the runner and the auditor must not see them.

One test: several tests load records that earlier tests stored (see their Setup in `plan.md`), so a run always holds the
whole plan. To judge one test again over a recorded run, with no bench (without `--fth-dry-run` the commands are sent):

```bash
python -m pytest $T/test_L2_1.py -p fth.pytest_plugin --fth-plan $T/plan.json --fth-bench $T/bench.json \
    --fth-manifest manifest.json --fth-run-dir <new directory> --fth-dry-run --fth-allow-partial \
    --fth-replay-record runs/dry-1/record
```

## Self-check

The five questions of the system-test harness skill. Paths are relative to `ComponentStoreTester/`.

1. Can a check hold without the unit under test doing the thing? No. Load checks compare the returned bytes with the
   pattern (`ComponentStoreTester.cpp:177`). For a status other than OK the size is 0 and `mismatches=0` is trivial: the
   status decides. `seed` is an echo of the command in every event. L3-2 and L3-3 check that the alternating stores had
   not ended before the kill (`test/int/test_L3_2.py:20`, `:26`, `test/int/test_L3_3.py:22`, `:28`).
2. Is a status swallowed? No. Each is logged unchanged (`ComponentStoreTester.cpp:159`, `:164`, `:174`, `:181`, `:185`).
   `STORE_ALTERNATE` reports the first status that is neither OK nor SUPERSEDED (`:198`, `:209`) and only counts the
   others.
3. Does a planted fault reach another test? No. `load_wrong_seed` and `load_short` change the arguments of one LOAD
   (`test/int/planted_faults.py:29`, `:79`). `erase_before_load` (`:55`) erases record 0.2, which only L2-2 uses, or 1.1,
   which L5-1 stores again and L7-1 expects to be absent.
4. Does a test depend on another? Two, as the plan's Setup says: L6-2 loads the records of L2-3
   (`test/int/test_L6_2.py:11`, `:14`) and L7-1 one of them (`test/int/test_L7_1.py:11`). Each needs status OK before it
   erases the record, so a missing earlier test gives FAIL, never PASS.
5. Do the helpers have known answers? Yes. `final_image` is the only one: `test/kat/test_final_image_kat.py:70` holds,
   `:90` to `:109` fail, `:117` is unverified.
