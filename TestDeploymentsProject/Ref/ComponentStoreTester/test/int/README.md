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
first data byte of a record file), `read_store_files` (name, size and content of every file in the record directory).

## Running

Build `TestDeploymentsProject`, then, from a directory that holds this checkout as `uut`:

```bash
T=uut/TestDeploymentsProject/Ref/ComponentStoreTester/test/int
python -B -m pytest -p no:cacheprovider $T/../kat
fth verify-plan $T/plan.json --tests $T --bench $T/bench.json
fth verify-stimulus $T/plan.json --tests $T
fth manifest --uut uut --harness uut --plan $T/plan.json --menu $T/faults-menu.json --bench $T/bench.json \
    --tests $T --image Ref=uut/TestDeploymentsProject/build-artifacts/Linux/Ref/bin/Ref -o manifest.json
fth run --run-dir runs/dry-1 --manifest manifest.json --plan $T/plan.json --bench $T/bench.json --tests $T --unsealed
```

Add `--plant <TEST>=<FAULT>` for a development run with one planted fault. Each run needs a new run directory.

One test: several tests load records that earlier tests stored (see their Setup in `plan.md`), so a run always holds the
whole plan. To judge one test again over a recorded run, with no bench:

```bash
python -m pytest $T/test_L2_1.py -p fth.pytest_plugin --fth-plan $T/plan.json --fth-bench $T/bench.json \
    --fth-run-dir <new directory> --fth-replay-record runs/dry-1/record --fth-allow-partial
```
