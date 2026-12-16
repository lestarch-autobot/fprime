---
name: export-control-scan
description: Use when scanning a codebase, library, or deployment for ITAR / EAR export-control exposure, CUI, and trade-secret (proprietary) content, and when proposing changes that lower that exposure without changing functionality. Produces a fixed-format risk report and a remediation plan. Advisory only — not a legal determination. Keywords: ITAR, EAR, USML, CUI, export control, trade secret, proprietary, scrub, sanitize, open-source release.
---

# Skill: Export-control, CUI, and trade-secret scan

This skill is a **fixed procedure**. Follow the steps in §3 in order,
use only the finding classes in §4, score only with the tables in
§5, pick remediations only from §6, and write the report only in the
shape of §7. Do not invent categories, tags, or sections. When a
step tells you to write a file, write it before moving on.

The skill is consumed by `.github/agents/export-control-scan.agent.md`.
It is **not** part of the PR review flow and produces no PR comments.

---

## 0. What this skill decides and what it does not

This skill produces an **advisory** report. It never produces a legal
determination.

| The report MAY say | The report MUST NEVER say |
|---|---|
| "Likely ITAR-relevant; escalate to the Export Control Office." | "This code is ITAR-free." / "Cleared for release." |
| "Candidate CUI (category EXPT) — marking required if retained." | "This is not CUI." |
| "Candidate trade secret — owner confirmation required." | "No proprietary content present." |
| "Risk level: High." | "Compliant." / "Approved." |

Final authority rests with the Export Control Office (Empowered
Official), the Office of General Counsel, and the data owner. Every
report ends with an escalation list (§7, section 8) — even when it is
empty, write the heading and `None.`

---

## 1. Orientation — the three regimes

Read this section once; it defines the vocabulary used in §4.
Citations are entry points for a human reader, not something to
quote back. Regulations change: prefer "per 22 CFR 120.33 as of the
scan date" over asserting exact wording.

### 1a. ITAR / EAR (export control)

- **ITAR** — International Traffic in Arms Regulations, 22 CFR
  Parts 120–130, administered by DDTC (State). Controls *defense
  articles* and *technical data* (22 CFR 120.31 / 120.33) listed on
  the **United States Munitions List (USML)**, 22 CFR 121.1.
  Spaceflight-relevant categories: **IV** (launch vehicles, missiles),
  **XI** (military electronics), **XII** (fire control, sensors,
  imaging, guidance), **XV** (spacecraft and related articles,
  including XV(f) technical data). *Software directly related to a
  defense article is technical data.*
- **EAR** — Export Administration Regulations, 15 CFR Parts 730–774,
  administered by BIS (Commerce). Controls dual-use items on the
  **Commerce Control List (CCL)**. Spaceflight-relevant ECCNs:
  **9A515** (spacecraft, subsystems, parts), **9D515** (software for
  those), **9E515** (technology), and the **600 series**; encryption
  is Category 5 Part 2 (e.g. 5D002). Items not listed are **EAR99**.
- **Public domain / published** — 22 CFR 120.34 (ITAR) and 15 CFR
  734.7 (EAR) exclude information already lawfully public. Code that
  is *already* on a public repository under an approved release is
  evidence of low exposure for *that* content — not for additions.
  Publicly available **encryption** source code has its own rule
  (15 CFR 742.15(b): publication plus notification to BIS/NSA); an
  encryption implementation is therefore always an EC-4 finding
  with the escalation "confirm 742.15(b) notification on file",
  never a dismissal.
- **Standard framework code is not automatically safe.** F Prime
  itself is published; a project's *use* of it (topology, packet
  definitions, fault responses, limits) is where the exposure lives.
- **Key question for code**: does the artifact reveal *how a
  controlled article is designed, developed, produced, operated,
  repaired, or tested* — i.e. is it **technical data** (ITAR) or
  **technology / software** (EAR) tied to a controlled item? Generic
  framework code (message passing, serialization, OS abstraction,
  build tooling) normally does not. Project-specific control laws,
  performance limits, interface definitions to controlled hardware,
  and fault-protection logic for a specific flight system often do.

### 1b. CUI (Controlled Unclassified Information)

- Governed by **32 CFR Part 2002** and the **NARA CUI Registry**.
  Agencies (NASA) and their contractors (JPL / Caltech) implement it
  through internal directives; the local implementing directive and
  the CUI program office are the source of truth for marking rules.
- Registry categories that appear in code and docs:
  - **EXPT** — Export Controlled (banner `CUI//SP-EXPT`).
  - **CTI** — Controlled Technical Information (`CUI//SP-CTI`).
  - **PROPIN** — Proprietary Business Information (`CUI//PROPIN`).
  - **PRVCY** — Privacy / PII (`CUI//SP-PRVCY`).
  - **PROCURE** — Procurement and Acquisition (`CUI//PROCURE`).
- Legacy markings still found in older sources: `SBU`, `FOUO`,
  `Sensitive But Unclassified`, `For Official Use Only`. Treat them as
  CUI candidates.
- **Key question**: is the content marked, or *should* it have been
  marked, under one of the categories above? Unmarked content that
  matches EXPT / CTI / PROPIN is a finding, not a pass.

### 1c. Trade secrets (proprietary information)

- Federal: **Defend Trade Secrets Act**, 18 U.S.C. § 1836 et seq.,
  and the **Economic Espionage Act**, 18 U.S.C. §§ 1831–1839. State:
  Uniform Trade Secrets Act variants. Contractual: NDAs, proprietary
  information agreements, vendor license terms.
- Definition used here: information that (a) derives value from not
  being generally known and (b) the owner takes reasonable measures
  to keep secret. In code this shows up as marked-proprietary
  content, vendor-supplied code or data under NDA, internal
  algorithms or tuning data the owner treats as confidential, and
  business terms (pricing, schedules, contract numbers).
- **Key question**: who owns it, and did they agree to release it?
  If the answer is unknown, it is a finding.

---

## 2. Inputs

| Input | Required | Description |
|---|---|---|
| `target` | yes | Directory to scan (a repo checkout, a sub-library, a deployment). |
| `terms` | no | Path to a terms file (format in §2a). Default: `terms.txt` beside this skill if none is given — a template only; results without a project-specific terms file are marked `terms: template` in the report and class EC-2 findings are limited to what the generic heuristics catch. |
| `out` | no | Output directory for artifacts. Default: `<target>/.export-control-scan/`. Never inside a directory that will be shipped. |
| `mode` | no | `scan` (default) or `apply`. `apply` is only entered on explicit human request and is limited by §6c. |

### 2a. Terms file format

Plain text, one entry per line: `<kind> <term>`. Blank lines and
lines beginning with `#` are ignored. `term` is an extended regular
expression, case-insensitive except for `docref`. The script checks
the file first: an unknown kind, a missing term, or an invalid regex
stops the scan with exit status 2 and nothing scanned — fix the line
and re-run. `project`, `dataitem`, `hardware`, `docref`, and `vendor`
terms are matched against file contents **and file paths**. Kinds:

| Kind | Meaning | Feeds finding class |
|---|---|---|
| `project` | Mission / project / spacecraft / instrument / program name or acronym. | EC-2 |
| `dataitem` | Named data item, packet, channel, ICD field, register, mode, or parameter that belongs to a specific project. | EC-3 |
| `hardware` | Controlled or vendor-specific hardware part name / number. | EC-5 |
| `docref` | Pattern for internal document identifiers (e.g. `D-[0-9]{5,6}`). | EC-6 |
| `host` | Internal host / domain / path fragment. | EC-6 |
| `vendor` | Third party whose code or data may be under NDA. | EC-7 |
| `allow` | Term that is *known public*. The script fills the `allow-hint` column when it matches; Step 4 dismisses `R2` only if the allow term is what triggered the hit. | dismissal reason `R2` |
| `boilerplate` | Standard license / copyright header line. `EC-7` rows whose matched text matches are auto-dismissed `R4` into `02-dismissed.tsv`; rows of every other class stay candidates. | dismissal reason `R4` |

A template with the expected shape (fictional example entries only)
is `terms.txt` beside this skill. Copy it and fill it in **before**
scanning a real product; the template's own entries never match real
content.

---

## 3. Procedure

Execute every step. Each step names the file it writes under `out`.
If a step cannot be completed, write the file anyway with the line
`INCOMPLETE: <reason>` at the top and continue; §5c turns that into
an `Unknown` risk level rather than a silent gap.

### Step 1 — Inventory (`01-inventory.txt`)

1. List every tracked / regular file under `target`, excluding:
   `.git/`, `build-*/`, `*venv*/`, `node_modules/`, `__pycache__/`,
   binary files (`grep -I` skips them), and `out`.
2. Record: total file count, count per extension, and the list of
   **attention files** — paths matching any of:
   `README*`, `*.md`, `docs/**`, `*.fpp`, `*.xml`, `*.json`,
   `*.yaml`, `*.yml`, `*.ini`, `*.cfg`, `*.toml`, `*.csv`, `*.txt`,
   `*.hpp`, `*.h`, `*ICD*`, `*icd*`, `*Interface*`, `*Config*`,
   `*Table*`, `*Calib*`, `*Params*`, `*Limits*`.
   Attention files carry the highest density of names, numbers, and
   prose and are read **in full** in Step 3.
3. If the target is a git checkout, record the commit SHA and the
   remote URL. Note whether the remote is public (a `github.com/`
   URL that is not `github.jpl.nasa.gov`) — this drives modifier
   `M1` in §5a.

`scan-candidates.sh` (beside this skill) performs Steps 1 and 2 when
run as `bash scan-candidates.sh <target> [terms] [out]` (pass `""`
for `terms` to use the template). Use it; it is the single
definition of the candidate patterns (§8). It records every path
relative to `target` and writes a `.gitignore` into `out`, because
the artifacts quote the content they find. If it cannot run, write
`INCOMPLETE: scan-candidates.sh did not run: <reason>` into
`01-inventory.txt` and `02-candidates.tsv` and continue from Step 3.

### Step 2 — Candidate scan (`02-candidates.tsv`)

1. The script writes this file. Every hit is a **candidate**, not a
   finding. Output is tab-separated:
   `class<TAB>file<TAB>line<TAB>matched-text<TAB>allow-hint`.
   A row with line `0` and text `path: <file>` means a term matched
   the file's **path**, not a line in it.
2. Rows are sorted by file, then line; only exact duplicates are
   dropped, so one line may carry several rows of different classes.
3. Candidate counts per class are at the top of the file as
   `# counts: EC-1=<n> EC-2=<n> ...`.
4. `EC-7` rows matching a `boilerplate` term go to `02-dismissed.tsv`
   as `R4` rows in the Step 4 row format; they are copied into
   `04-findings.tsv` unchanged so the accounting in §9 stays
   complete.

### Step 3 — Read pass (`03-readpass.txt`)

Greps miss prose. For **every attention file** from Step 1, and for
every file that had 3 or more candidates in Step 2:

1. Read the file in full.
2. For each paragraph, comment block, table, or constant table, ask
   the four questions in the order given and stop at the first `yes`:

   | # | Question | If yes, add candidate of class |
   |---|---|---|
   | Q1 | Does it name a specific mission, spacecraft, instrument, launch vehicle, program, customer, or contract? | EC-2 |
   | Q2 | Does it define or describe a specific data item — packet layout, channel, ICD field, register map, mode table, limit, calibration value, timing budget — that belongs to a specific project or controlled hardware? | EC-3 (or EC-5 if the item is hardware) |
   | Q3 | Does it describe *how* a flight system is controlled, guided, navigated, protected from faults, communicates over a controlled link, or encrypts data — beyond a generic framework mechanism? | EC-4 |
   | Q4 | Is it marked, or does it read as, proprietary / confidential / NDA / vendor-supplied? | EC-7 |

3. Append each new candidate to `02-candidates.tsv` with class and a
   one-line quote. Record in `03-readpass.txt` the list of files read
   and, per file, `candidates added: <n>`.

If reading every attention file is impossible in the available
budget, read them in this priority order and record the ones **not
read** as `NOT-READ<TAB><file><TAB><reason>` — those rows force risk
level `Unknown` (§5b): `README*` and `docs/**` first, then `*.fpp`,
then headers, then configuration / data files, then everything else.

### Step 4 — Classify (`04-findings.tsv`)

For **each** candidate in `02-candidates.tsv`, in order, decide
exactly one outcome:

- **Finding** — assign the final class from §4 (it may differ from
  the candidate class), the base severity from §4, the modifiers from
  §5a, and the resulting severity. Write one row:
  `finding-id<TAB>class<TAB>severity<TAB>file<TAB>line<TAB>anchor<TAB>evidence`.
- **Dismissed** — write one row:
  `-<TAB>dismissed<TAB><reason-code><TAB>file<TAB>line<TAB>anchor<TAB><one-line why>`.

Dismissal reason codes (use only these):

| Code | Reason | Test |
|---|---|---|
| `R1` | Generic vocabulary | The match is a common word or framework term with no project tie (e.g. `Ref` deployment, `earth` in a comment about time, `EARLY`). |
| `R2` | Known public | The term is on an `allow` line of the terms file, **or** the content is verifiably already published under an approved release (cite the public URL in the "why" field). |
| `R3` | Synthetic / test data | The value is obviously placeholder or test data with no real-world referent (`0xDEADBEEF`, `example.com`, `TODO`). |
| `R4` | License / copyright boilerplate | Standard OSS license or copyright header (Apache, MIT, BSD, GPL, LGPL, the Caltech "United States Government Sponsorship acknowledged" header) with no NDA or proprietary clause. |
| `R5` | Duplicate | Same file + same anchor already produced a finding of the same class. |
| `R6` | Out of scope | The file is in an excluded path that the inventory should have skipped (record so the exclusion list can be fixed). |

Never dismiss because "it is probably fine". If none of R1–R6 applies,
it is a finding — use EC-10 if no other class fits.

**Finding-id** = first 12 hex chars of
`sha256("export-control-scan|<class>|<file>|<anchor>")`, where
`anchor` is the matched line, whitespace-collapsed and trimmed. Line
numbers are excluded from the hash so IDs survive unrelated edits.
Compute with `printf '%s' '<string>' | sha256sum | cut -c1-12`.

### Step 5 — Inventories (`05-controlled-data.md`, `05-trade-secrets.md`)

From the findings in Step 4:

1. **Controlled-data inventory**: every EC-3, EC-4, EC-5 finding,
   grouped by the *data item or subject* it reveals (one heading per
   item, e.g. `Packet layout: <name>`, `Control law: <name>`,
   `Register map: <part>`). Under each heading: the regime it most
   plausibly falls under (`ITAR/USML XV(f) candidate`,
   `EAR/9E515 candidate`, `CUI/CTI candidate`, `undetermined`), the
   findings that expose it, and the *minimum* content that would need
   to be removed to no longer reveal it.
2. **Trade-secret inventory**: every EC-7 finding plus any EC-3 /
   EC-6 finding whose owner is a third party. One heading per
   *owner* (vendor, partner, project). Under each: what is present,
   whether the terms of use are known (`NDA`, `license: <name>`,
   `unknown`), and whether written release consent is on file
   (`yes: <ref>`, `no`, `unknown`).

If a list is empty, write the heading and `None.`

### Step 6 — Score (`06-score.txt`)

Apply §5 mechanically. Write: counts per class × severity, the
product risk level, the exposure count, and the reasons for any
`Unknown`.

### Step 7 — Remediation plan (`07-remediation.md`)

For every finding with severity Moderate or above (and every EC-9,
regardless), pick the **default remediation** from §6b, then, if a
lower-impact option in §6a also removes the exposure, prefer that.
Record per finding: remediation code, functional-impact tier
(`F0`–`F3`, §6a), a concrete before/after (identifier, comment,
value, or file move), and the verification command (§6d).

Group the plan by functional-impact tier, `F0` first. End with the
**projected risk level** if every `F0` and `F1` item were applied —
computed by re-running §5 with those findings removed.

### Step 8 — Report (`report.md`)

Assemble `report.md` exactly per §7 from the files above. Then run
the self-check in §9 and fix anything that fails before declaring
the scan complete.

---

## 4. Finding classes (closed list)

Use exactly these class names. Base severity is one of `Low`,
`Moderate`, `High`, `Critical`.

| Class | Name | What it is | Base severity | Regime hint |
|---|---|---|---|---|
| `EC-1` | Explicit control marking | Text carrying an export-control or CUI marking: `ITAR`, `EAR`, `USML`, `ECCN`, `CUI`, `SP-EXPT`, `SBU`, `FOUO`, `Export Controlled`, `Distribution Statement`, `NOFORN`. | **High** (`Critical` if the marking is `ITAR`, `USML`, or `SP-EXPT` and the file is in a public or to-be-public artifact) | ITAR / CUI-EXPT |
| `EC-2` | Project / mission reference | A specific mission, spacecraft, instrument, launch vehicle, program, customer, or contract named in code, identifiers, comments, docs, paths, or commit-visible text. | **Moderate** | context for all regimes |
| `EC-3` | Project-specific data item | A named data item tied to a specific project: packet / frame layout, telemetry channel, command opcode table, ICD field, mode or state table, limit, calibration constant, timing or link budget, orbit / trajectory parameter. | **High** | ITAR XV(f) / EAR 9E515 / CUI-CTI |
| `EC-4` | Controlled algorithm or design detail | Implementation or description of GN&C / attitude control, orbit determination, propulsion or thruster control, fault-protection responses for a specific system, RF link or ranging specifics, encryption / key management, radiation-mitigation design, beyond a generic framework mechanism. | **High** | ITAR XV / IV / XII, EAR 9D515 / 5D002 |
| `EC-5` | Controlled or vendor hardware reference | Part number, register map, timing diagram, or interface detail for rad-hard, space-grade, or otherwise controlled / vendor-restricted hardware (FPGAs, processors, transceivers, star trackers, IMUs, thrusters). A bare part name is `Moderate`; register-level or performance detail is `High`. | **Moderate** / **High** | ITAR XI / XV, EAR 9A515 / 3A001 |
| `EC-6` | Internal reference | Internal document number (e.g. `D-#####`), internal host / URL / wiki / ticket, internal file path, internal mailing list. Breadcrumb to controlled material rather than the material itself. | **Low** (`Moderate` if the reference includes a title or excerpt of the referenced document) | CUI hint |
| `EC-7` | Third-party proprietary content | Code, data, or text marked `Proprietary`, `Confidential`, `NDA`, `Do not distribute`, `All rights reserved` by a non-releasing party, or vendor-supplied files (SDK excerpts, register headers, calibration files) whose license does not permit redistribution. | **High** | Trade secret / CUI-PROPIN |
| `EC-8` | Personnel / PII | Names paired with email, phone, badge, or employee ID; personal email addresses; home addresses. Bare author names in headers are **not** findings. | **Low** (`Moderate` if 5+ distinct people or any badge / employee ID) | CUI-PRVCY |
| `EC-9` | Credential or key material | Password, token, API key, private key, certificate with private component, symmetric key, or seed embedded in source, config, tests, or history. | **Critical** | security; also CUI |
| `EC-10` | Undetermined technical content | Content that plausibly reveals design detail of a flight system but cannot be tied to a class above without domain knowledge the scanner lacks. | **Moderate** | escalate |

Class boundaries:

- A *name* alone is EC-2. A name **plus a value, layout, or
  behavior** is EC-3 (data) or EC-4 (algorithm).
- Hardware goes to EC-5 even when project-specific; the project tie
  is noted in evidence, not a second finding.
- Markings (EC-1) are findings *about the marking*, in addition to
  whatever the marked content is; classify the content separately.
- Credentials (EC-9) are never downgraded by modifiers.

---

## 5. Risk scoring (mechanical)

### 5a. Severity modifiers

Apply to the base severity of each finding, at most one step up and
one step down, in this order:

| Mod | Condition | Effect |
|---|---|---|
| `M1` | The file is in a public repository, a to-be-published artifact, an installer / package, or a docs site source. | +1 step |
| `M2` | The finding is in a shipped binary-adjacent file (header installed with a package, dictionary, generated docs). | +1 step (do not stack with M1) |
| `M3` | The exact content is verifiably already public under an approved release (URL recorded). | −1 step |
| `M4` | The file is test-only, never shipped, and the content is synthetic. | −1 step |

Ladder: `Low → Moderate → High → Critical`. `Critical` does not
step down for EC-9. A finding may not drop below `Low`.

### 5b. Product risk level

| Level | Condition (first match wins) |
|---|---|
| `Unknown` | Any Step wrote `INCOMPLETE`, or Step 3 has a non-empty `NOT READ:` list, or `terms: template`. Also report the level that *would* apply from the rows below as "at least <level>". |
| `Critical` | Any finding at `Critical`. |
| `High` | Any finding at `High`, **or** 10 or more findings at `Moderate`. |
| `Moderate` | Any finding at `Moderate`, **or** 20 or more findings at `Low`. |
| `Low` | Only `Low` findings, or none. |

### 5c. Exposure count

`exposure = 8×Critical + 4×High + 2×Moderate + 1×Low` over all
findings (not dismissals). Report it next to the level; it lets two
scans of the same product be compared even when the level is the
same.

### 5d. Per-regime roll-up

Report the highest severity present per regime column, using the
regime hint in §4 (a finding may count in more than one regime):

`ITAR/EAR: <level>` · `CUI: <level>` · `Trade secret: <level>` ·
`Credentials: <level>`.

---

## 6. Remediation catalogue

### 6a. Functional-impact tiers

| Tier | Meaning | Verification required |
|---|---|---|
| `F0` | No behavior change: comments, docs, strings never read by code, file names not referenced by the build. | Build passes. |
| `F1` | Rename only: identifiers, FPP names, file names, CMake target names. Same behavior, different symbols. **Renaming FPP commands, channels, events, or parameters changes the ground dictionary** — flag as `F1-dict`. | Build + unit tests pass; if `F1-dict`, GDS dictionary regenerates and integration tests updated. |
| `F2` | Value externalized: constant moved to a config header / file / parameter with a **neutral default**; behavior identical when the project supplies its old value. | Build + tests pass with the neutral default; document the override. |
| `F3` | Content removed or split: file deleted, module moved to a private repository, feature behind a build option. Behavior changes for anyone without the private part. | Build passes in both configurations; document the split. |

### 6b. Remediation codes

| Code | Action | Tier | Default for |
|---|---|---|---|
| `RM-1` | Rename identifier to a generic role name (`<Project>Tlm` → `SpacecraftTlm`; `EXM_PKT_ID` → `PRIMARY_PKT_ID`). | F1 | EC-2 in identifiers |
| `RM-2` | Delete or generalize the comment / doc sentence; keep the *engineering rationale*, drop the *who / which mission*. | F0 | EC-2 in comments and docs, EC-6 |
| `RM-3` | Replace the internal reference with a public equivalent (public spec, published paper, public repo) or with a generic description of what the reference contained. | F0 | EC-6 |
| `RM-4` | Move a numeric constant to configuration (`AcConstants.fpp`, a `*Cfg.hpp`, a parameter, or a settings file) with a neutral default; project supplies the real value out of tree. | F2 | EC-3 single values, EC-5 timing values |
| `RM-5` | Replace a project-specific table (packet layout, limits, calibration, mode table) with a loader for an out-of-tree file plus a minimal synthetic example. | F2 | EC-3 tables |
| `RM-6` | Split: keep the generic mechanism in tree; move the project-specific implementation (control law, fault response, ICD adapter, vendor driver) to a private repository or a build-time-selected implementation. | F3 | EC-4, EC-5 register-level, EC-7 code |
| `RM-7` | Replace vendor part number / register map with an interface description (`SPI, 16-bit registers, see vendor datasheet`) and, where a driver is needed, an implementation-selected stub. | F1 / F3 | EC-5 |
| `RM-8` | Remove third-party proprietary file; replace with a reference to where an authorized user obtains it and a loader or stub. | F3 | EC-7 data / files |
| `RM-9` | Remove PII; replace with a role mailbox or the project's public contact. | F0 | EC-8 |
| `RM-10` | Remove the credential from source **and history**, rotate it, and load it from the environment or a secret store. History rewrite requires explicit human approval; list it as an escalation. | F0 (code) | EC-9 |
| `RM-11` | Retain content and **apply the correct marking** (e.g. `CUI//SP-EXPT` banner, distribution statement) and keep the file out of public artifacts. Use only when the content is essential and cannot be externalized. | F0 | EC-1 content that must stay, EC-3 / EC-4 the owner will not externalize |
| `RM-12` | Remove a stale marking **only after** the marked content has been scrubbed (RM-1…RM-9) **and** the Export Control Office confirms. Otherwise leave it. | F0 | EC-1 |

Preferences when more than one code applies: lowest tier that fully
removes the exposure wins; ties go to the lower-numbered code. Never
propose RM-12 without RM-1…RM-9 having been applied first.

### 6c. `apply` mode limits

`apply` mode is entered only when a human explicitly asks. In
`apply` mode the agent may perform **F0 and F1 items only**, one
finding at a time, re-running the verification in §6d after each.
F1-dict, F2, and F3 items are written as proposals (before/after
snippets) and left for a human. RM-10 history rewrites and RM-12
marking removals are never applied automatically. Every applied
change is recorded in `08-applied.tsv` as
`finding-id<TAB>remediation<TAB>tier<TAB>file<TAB>verification-exit-status`.

### 6d. Verification after remediation

Run, from the target's build root, whichever applies:

```bash
fprime-util generate && fprime-util build -j"$(nproc)"          # F0, F1
fprime-util generate --ut && fprime-util check -j"$(nproc)"      # F1, F2
grep -rnI '<old-identifier>' <target> --exclude-dir=build-* ...   # must return nothing
```

For `F1-dict`, also confirm the regenerated dictionary contains the
new name and no old name. Record the exact commands and their exit
status in `07-remediation.md`.

### 6e. Worked example

Before:

```cpp
// EXM flight rule FR-217: thruster firing window per D-102938 §4.2
static const U32 EXM_THRUSTER_WINDOW_MS = 1250;
```

Findings: EC-2 (`EXM`), EC-3 (`1250` ms firing window is a
project-specific limit), EC-6 (`D-102938`), EC-4 candidate
(thruster control detail — classify EC-4 if the surrounding code
implements the firing logic for the specific system).

After (RM-2 + RM-4, tier F2):

```cpp
// Maximum single-burn thruster window; project supplies the flight
// value via <Deployment>Cfg.hpp.
static const U32 THRUSTER_WINDOW_MS = THRUSTER_WINDOW_MS_CFG;
```

with `THRUSTER_WINDOW_MS_CFG` defaulting to a neutral value (e.g.
`1000`) in a config header the project overrides out of tree.
Verification: build + unit tests with the default; `grep -rnI EXM_`
returns nothing.

---

## 7. Report format (`report.md`)

Write exactly these sections in this order. Where a section has no
content, keep the heading and write `None.` No timestamps, no
session IDs — the report must be diffable across runs.

```markdown
# Export-control, CUI, and trade-secret scan — <target-short-name>

<!-- export-control-scan v1 -->
<!-- target: <path or owner/repo> -->
<!-- commit: <sha or n/a> -->
<!-- terms: <path or template> -->
<!-- risk_level: Unknown | Critical | High | Moderate | Low -->
<!-- exposure: <n> -->
<!-- counts: {"EC-1": n, "EC-2": n, ..., "EC-10": n, "dismissed": n} -->

## 1. Verdict

Risk level: **<level>** (exposure <n>).
Per regime — ITAR/EAR: <level> · CUI: <level> · Trade secret: <level> · Credentials: <level>.
Projected after F0+F1 remediation: **<level>** (exposure <n>).
<One sentence: the single largest driver of the level.>
<If Unknown: which steps were incomplete / which files were not read.>

This report is advisory and is not an export-control, CUI, or legal
determination. See section 8 for required escalations.

## 2. Scope

Files scanned: <n>. Attention files read in full: <n> of <n>.
Excluded paths: <list>. Terms file: <path or "template (no project terms supplied)">.

## 3. Findings

| ID | Class | Severity | Location | Evidence | Remediation |
|---|---|---|---|---|---|
| <finding-id> | EC-n | <sev> | <file>:<line> | <≤ 1 line, quote trimmed> | <RM-n> / <tier> |

Sorted by file, then line, then class. Every finding from
`04-findings.tsv` appears here.

## 4. Controlled-data inventory

<contents of 05-controlled-data.md>

## 5. Trade-secret inventory

<contents of 05-trade-secrets.md>

## 6. Remediation plan

<contents of 07-remediation.md, grouped F0, F1, F1-dict, F2, F3>

## 7. Dismissed candidates

| Reason | Count | Examples (≤ 3) |
|---|---|---|
| R1 | n | <file>:<line> … |

## 8. Escalations

Items that require a human decision before release. Always include:
- Export Control Office review of every EC-1, EC-3, EC-4, EC-5 (High) finding.
- Data-owner consent for every EC-7 owner listed in section 5.
- Credential rotation and history handling for every EC-9.
- Any `Unknown` cause.

## 9. Method

One paragraph: script version / recipes used, files not read, known
blind spots (binary files, images, PDFs, git history not scanned
unless stated).
```

---

## 8. Candidate recipes

The candidate patterns are **starter signals**, not the contract. A
hit is a candidate that Step 4 must classify or dismiss; a miss
proves nothing, which is why Step 3 exists. The patterns are defined
once, in `scan-candidates.sh` beside this skill (one `emit` line per
class: EC-1 markings, EC-3 / EC-4 domain vocabulary, EC-5 part-number
shapes, EC-6 internal references, EC-7 proprietary markings, EC-8
PII, EC-9 credentials, plus the terms file). EC-2 has no generic
pattern: project names come only from `project` terms and Step 3.
Do not retype the patterns elsewhere.

Evasion mindset: authors do not hide export-controlled content on
purpose, but it hides itself — in abbreviations (`EXM`, `EC`),
in numbers without units (`1250`), in file names (`ExmTlmPackets.fpp`),
in test fixtures copied from real flight data, and in git history
(a scrubbed constant is still in the log). When `target` is a git
checkout, search for the EC-1 markings, `project` terms, and EC-9 credential
shapes also in `git log -p --all -- <target>` if the budget allows and record
whether history was scanned in report section 9.

---

## 9. Self-check before declaring the scan complete

Answer every line `yes`; fix the report until you can.

1. Every candidate in `02-candidates.tsv` has exactly one row in
   `04-findings.tsv` (finding or dismissed with R1–R6), and every
   row of `02-dismissed.tsv` was copied in.
2. Every finding row appears in report section 3 with a file:line.
3. Every class name used is one of EC-1 … EC-10; every severity is
   one of Low / Moderate / High / Critical; every remediation is one
   of RM-1 … RM-12 with a tier F0–F3 (or F1-dict).
   Run: `cut -f2 04-findings.tsv | sort -u` and
   `cut -f3 04-findings.tsv | sort -u` — the outputs must be subsets
   of the closed lists.
4. The risk level in the metadata comment equals the level in
   section 1 and follows §5b from the counts.
5. Section 8 lists at least the four standing escalation lines.
6. The report contains none of the forbidden phrases in §0.
7. No timestamps, session IDs, or absolute local paths outside
   `target` appear anywhere in the artifacts.
8. If Step 3 left files `NOT READ`, the level is `Unknown` and
   section 1 says so.

---

## 10. One-line summary

`Inventory → grep candidates → read attention files in full →
classify every candidate (EC-1…EC-10 or R1–R6) → inventory
controlled data and trade secrets → score mechanically (§5) →
propose lowest-impact remediation per finding (§6) → write the
fixed-format advisory report (§7) → self-check (§9). Never declare
clearance; always escalate.`
