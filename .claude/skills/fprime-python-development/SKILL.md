---
name: fprime-python-development
description: >-
  Use when adding or changing any Python file in the F Prime
  repository — agent tools under `.agents/tools/`, CMake autocoder
  and build scripts, CI helpers, test utilities. States the
  formatting CI enforces.
  Keywords: F Prime, Python, black, format, script, tool.
---

# Skill: Writing Python in F Prime

## 1. Format before every commit

CI (`.github/workflows/python-format.yml`) runs `black --check` over
the whole repository and fails on any unformatted `.py` file. The
pre-commit hook covers only `Fw/Python/` and `Gds/`, so it does not
catch files elsewhere. Format every Python file you add or change,
with the versions CI pins:

```bash
pip install click==8.0.4 black==21.6b0
black <changed .py files>
black --check --diff ./        # what CI runs
```

Read the pinned versions from the workflow file; a newer `black`
formats differently and fails the check. Do not reformat files the
change does not touch (`fprime-maintenance`).

## 2. Conventions

- Use the standard library and packages already in
  `requirements.txt`; adding a dependency is a deliberate change the
  PR states.
- Module docstring first: what the script does and how it is invoked.
- A script exits non-zero on failure and prints errors to `stderr`.
