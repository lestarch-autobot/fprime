# Develop a Component with AI Agents

This guide describes the iterative approach to developing an F´ component with an AI coding agent. The agent writes the requirements, model, tests, and code; a human approves the design before any code exists and reviews the result at the end. Everything in between is an automated loop of testing and review.

The approach rests on three concepts:

1. **Skills codify the software standards.** The agent follows written procedures rather than improvising.
2. **Adversarial review.** Every artifact is reviewed by a separate agent that did not write it.
3. **Gating unit tests.** Tests are designed before the code and must pass before the work moves on.

This guide covers a single component. System-level testing and whole-project development are outside its scope.

---

## Prerequisites

Before starting, you should have:

* Completed the [Hello World](https://fprime.jpl.nasa.gov/latest/tutorials-hello-world/docs/hello-world/) and [LED Blinker](https://fprime.jpl.nasa.gov/latest/tutorials-led-blinker/docs/led-blinker/) tutorials, so that you can read an FPP model and a unit test.
* Read the [Test-Driven Development guide](../test/test-driven-development.md).
* A working F´ checkout in which `fprime-util check` runs.
* An AI coding agent that can read the repository, run shell commands, and start separate agent sessions (sub-agents).
* Read the [F´ Generative AI Usage Guidelines](https://github.com/nasa/fprime/blob/devel/AI_POLICY.md). AI usage must be disclosed in the pull request.

---

## Concepts

### Skills Codify the Standards

A *skill* is a short, version-controlled procedure that tells an agent how to do one job. F´ keeps its skills in [`.claude/skills/`](https://github.com/nasa/fprime/tree/devel/.claude/skills) and lists them in [`AGENTS.md`](https://github.com/nasa/fprime/blob/devel/AGENTS.md). The skills hold the project's standards in a form an agent applies on every run:

| Standard | Skill |
|---|---|
| The component lifecycle and its approval gates | `fprime-component-development` |
| How requirements are written | `fprime-component-requirements` |
| How a component is modeled in FPP and documented in the SDD | `fprime-component-design-fpp` |
| C++ rules for flight code | `fprime-cpp-design`, `jpl-design-principles` |
| How unit tests are listed and written | `fprime-component-unit-test`, `fprime-unit-testing` |
| The test-and-review loop | `fprime-iterative-development` |

Start the work through the [`fprime-development`](https://github.com/nasa/fprime/blob/devel/.claude/agents/fprime-development.md) agent, which runs these skills in order. Do not restate a standard in your prompt. If the agent produces something you do not want, correct the skill so that the next run is also corrected.

### Adversarial Review

An agent that reviews its own work tends to agree with it. Each artifact is therefore reviewed by a *separate* agent session that receives only the artifact and the intent behind it (the request, or the approved requirements), never the author's reasoning. The reviewer's job is to find what is wrong.

The author fixes the *must-fix* findings and the same reviewer checks the fixes. The loop is bounded: by default three reviews per design phase and five iterations of the code loop. Findings that remain at the bound go to the human. A finding the author declines is recorded with a reason in a ledger, which the human reads first.

All reviews are local. Nothing is posted to GitHub by the loop.

### Gating Unit Tests

The unit-test list is written from the requirements and the FPP model *before* implementation, and it is approved with the design. Each test is then written before the code it exercises. Unit tests gate the work in three ways:

* A phase is not complete until `fprime-util check` passes.
* Every requirement verified by unit test has a test in the list, and every test in the list is implemented.
* The agent never weakens or removes a test to make it pass. A test that must change is a change to the approved design and returns to the human.

The component skill targets 95% code coverage, measured with `fprime-util check --coverage`.

---

## The Process

```
          DESIGN                                    DEVELOPMENT
Request → requirements → FPP + SDD → test list → [Approve SDD] → code + unit tests ⇄ review → [Final review]
          (each step reviewed by a separate agent)                (loop until clean)
```

The human acts at the three points below. The agent runs everything else.

| Human stage | When | What you read | What you decide |
|---|---|---|---|
| **Request** | Start | — | What to build, the goals, and whether the agent may run the iterative loop. |
| **Approve SDD** | After design, before any code | `docs/sdd.md`: requirements table, design, and Tests table, with a review summary of at most ten lines | Whether the requirements are correct, the design is acceptable, and the tests would prove the requirements. |
| **Final review** | After the loop exits | The pull request, the unit-test and coverage results, the final review summary, and the ledger | Whether the residual findings are acceptable and the code may be merged. |

### Step 1 — Make the Request

Give the agent a short request: what the component must do, where it lives, and any constraint it could not discover by reading the repository. Ask it to follow `fprime-development` and state that the iterative loop is approved. The agent replies with its loop plan (tests it will run, reviewers, exit criteria). Answer its questions now; the loop is designed not to need you later.

### Step 2 — Let the Agent Design

The agent writes three artifacts in order, each closed by an adversarial review before the next begins:

1. **Requirements**: a table of one-sentence, verifiable requirements.
2. **Design**: the `.fpp` model and the `docs/sdd.md` draft.
3. **Test design**: the unit-test list in the SDD, one row per test with the requirements it verifies.

No implementation or test code is written in this step.

### Step 3 — Approve the SDD

The agent hands you one document: the component's `docs/sdd.md`. Review records are attached as supporting material. Read the SDD as you would for a human-written design:

* Does each requirement state something you asked for, and is anything missing?
* Do the ports, commands, events, telemetry, and parameters fit the deployment?
* Does each requirement trace to a test that would fail if the requirement were not met?

Read the review summary for findings the reviewers could not close, and for any answer the agent proposed to a question you were not asked. Approve or reject. A rejection sends the agent back to the affected phase. This is the cheapest point to change direction; after it, the SDD is the baseline that the code is judged against.

> [!NOTE]
> The `fprime-development` agent presents each SDD section for approval as its phase closes. You may approve the sections one at a time or read the complete SDD once.

### Step 4 — Let the Agent Iterate

The agent writes each listed unit test, then the code that passes it, and then repeats the following loop on its own:

1. Build and run the unit tests.
2. Run the review agents locally against the diff.
3. Classify each finding (fix, false positive, accepted as designed, future work), fix the valid ones, and record the rest in the ledger.

The loop exits when all tests pass and no new significant findings appear, when the finding count stops falling across two iterations, or after five iterations. The agent returns to you early only when it cannot proceed: a requirement turns out to be ambiguous, or a fix would change the approved design.

### Step 5 — Perform the Final Review

The agent delivers the code and tests through your normal pull-request workflow, with the final review summary and the ledger. Read in this order:

1. **The ledger.** Each row is a finding the agent chose not to fix. Confirm that you agree with each reason.
2. **The test results.** All tests pass; the coverage report meets the target; no test in the approved list is missing or weakened.
3. **The diff.** The agent reviews at scale, but you remain accountable for the code. The pull request also receives the project's normal review.

---

## Tips

* Keep requests small. One component per request keeps the SDD short enough to read properly.
* Spend your attention on the SDD. An error approved there is faithfully implemented and tested.
* Treat a reviewer disagreement as information. When the author and reviewer cannot agree, both positions reach you; that is the system working.
* Do not ask the agent to skip a review because the change is small. A short artifact takes a short review.

## Further Reading

* [F´ Development Process](../../user-manual/overview/development-practice.md)
* [Test-Driven Development in F Prime](../test/test-driven-development.md)
* [Write Rule-Based Tests for F Prime Components](../test/rule-based-testing.md)
* [`fprime-development-campaign`](https://github.com/nasa/fprime/blob/devel/.claude/skills/fprime-development-campaign/SKILL.md): the same process extended through system tests and a run-for-record.
