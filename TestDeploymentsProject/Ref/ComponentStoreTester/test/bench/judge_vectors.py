#!/usr/bin/env python3
"""The plan's exit gate over recorded runs, in place of `fth vectors`, which cannot judge this plan (see ../int/README.md).

Each run directory becomes one vector: a run with a sealed draw must FAIL exactly the checks its one planted fault
declares, any other run must PASS every test. The comparison is fth's own; the verdicts compared are those of the
runner and those of the auditor, so run `fth audit --tests` first.

Usage, from the campaign root: python3 judge_vectors.py <plan.json> <new vectors directory> <run directory>...
"""

import json
import shutil
import sys
from pathlib import Path

from fth.plan import load_plan
from fth.vectors import verdict_problems


def main():
    plan, vectors, runs = load_plan(sys.argv[1]), Path(sys.argv[2]), sys.argv[3:]
    if not runs:
        raise SystemExit(__doc__)
    vectors.mkdir()
    good = True
    for run in map(Path, runs):
        vector = vectors / run.name
        for part in ("record", "runner", "auditor", "sealed"):
            if (run / part).is_dir():
                shutil.copytree(run / part, vector / part)
        kind = "single-knob" if (vector / "sealed").is_dir() else "clean"
        (vector / "vector.json").write_text(
            json.dumps({"kind": kind}) + "\n", encoding="utf-8"
        )
        for judge in ("runner", "auditor"):
            verdicts = json.loads(
                (vector / judge / "verdicts.json").read_text(encoding="utf-8")
            )
            problems = verdict_problems(plan, vector, verdicts["tests"])
            print("FAIL" if problems else "ok  ", run.name, kind, judge, *problems)
            good = good and not problems
    sys.exit(0 if good else 1)


if __name__ == "__main__":
    main()
