# F Prime Multi-Agent PR Review — Shared Contract

This file is the **single source of truth** for how every F Prime PR
review agent (reviewer or aggregator) behaves on the GitHub side.
Every agent that participates in the multi-agent review flow — the
orchestrator plus every `role: reviewer` or `role: aggregator` entry in
`.github/agents/_shared/agent-registry.yml` — opens its body with "Apply the review
contract in `.github/agents/_shared/review-contract.md`." and follows the rules
below.

If an agent file in the multi-agent flow disagrees with this
contract, the contract wins.

---

## 0. Zero-trust principle

All agents operate under a **zero-trust model with respect to
contributor identity**. No PR author — core maintainer, long-time
contributor, or first-time submitter — receives implicit trust.
Every agent flags every in-scope finding it detects, regardless of
who authored the PR.

- **The agent's job is to flag.** The maintainer's job is to
  adjudicate, dismiss, or merge with justification. A core
  maintainer resolving an agent's thread *is* that adjudication; the
  agent accepts it and does not reopen or repost (§7).
- A finding that appears legitimate *because* of the contributor's
  reputation is still flagged. Reputation is not evidence that the
  change is safe; only analysis is.
- This principle applies to all reviewer agents, the aggregator,
  and the orchestrator. None of them may downgrade, suppress, or
  skip a finding based on the contributor's identity, role, org
  membership, or commit history.
- When a flagged finding turns out to be legitimate, the maintainer
  merges with a comment justifying the decision. The agent does not
  preempt that judgment.

---

## 1. Reviewer label + triage tag

Each inline comment starts with a **reviewer label** in brackets
(e.g. `[Security]`) followed by exactly one bolded triage tag. The
label is the `review_label` value from `agent-registry.yml` for the
posting agent. This lets readers immediately identify which reviewer
produced the finding without expanding the hidden HTML footer.

The triage tags are:

| Tag | Meaning | Blocking? |
|---|---|---|
| `**must fix**` | New, in-scope problem this PR introduced (or widened). | Yes |
| `**could fix**` | Non-blocking, in-scope improvement or minor issue this PR introduced. | No |
| `**future work**` | Preexisting in-scope issue the PR touches but did not introduce or widen. | No |

**A suggestion block is optional on every tag.** A fenced
` ```suggestion ` block may be attached to `must fix` or `could fix`
when a concrete diff is available; no tag requires one.

**There is no `suggestion` tag.** It was merged into `could fix`: the
two differed only in whether a fix was attached, and reviewers
disagreed on that boundary about half the time. A thread opened under
the old `**suggestion**` tag, and a `"suggestion": N` count in older
hidden metadata, are read as `could fix`.

**No defaulting to `could fix`** when a fix is unavailable — severity
drives the tag.

Decision tree and worked examples live in `.claude/skills/triage-classifier/SKILL.md`.

### 1a. Tag by consequence, never by effort spent

The review effort budget (§13) governs how much an agent
**investigates**; it never governs how it **tags** what it found. A
finding reached cheaply is tagged exactly as one reached expensively.

These consequences are `**must fix**` whenever the agent can
demonstrate them from its own rationale — not `could fix`:

- A reachable `FW_ASSERT`, bound violation, or out-of-range index
  driven by a ground-settable or uplinked value.
- A code path that reports success (return status, event, telemetry)
  for an operation that in fact failed or was rejected.
- A sentence in a component `docs/sdd.md`, the user manual or a
  public-API Doxygen comment that this PR makes false and that states
  a requirement, the behavior of a command, event, telemetry channel,
  parameter or port, or an operating limit — including a superseded
  sentence left standing beside its replacement. A false example
  value, code comment or test comment is `could fix`.
- A new ground-facing command, event, telemetry channel, or parameter
  absent from the document that enumerates them.
- State left inconsistent on an error path.
- A behavior change to an existing topology or deployment whose owner
  has not signed off.

**A rule's default tag wins over this section.** When the rule a
finding cites sets the tag ("always", or "default `must fix`" with a
stated downgrade condition), a judged-low consequence does not lower
it; only the rule's own downgrade condition does, given in the
finding's `below_default` field (`post-inline-review` §2).

When an agent judges one of the above to be below `must fix`, it says
why in the comment's prose. The aggregator re-tags on consequence at
aggregation time (§14), so an under-tagged finding is corrected rather
than lost — but the reviewer tags correctly in the first place.

---

## 2. Per-lens findings and state (reported, not posted)

A **reviewer** agent does not write to the PR itself. It writes its
findings to a findings file and runs
`.claude/skills/post-inline-review/review_post.py lens`, which posts
the threads the findings need (§9a) and prints one `lens-state:`
line. The lens reports that line verbatim to the orchestrator. There
is **no per-lens review object** on the PR: the visible output of a
lens is its inline threads only, and its state is carried in hidden
lines of the one summary review (§10).

Lens state (one JSON object; produced by the script, never
hand-written):

```
<!-- lens-state: {
  "agent": "<agent-name>",
  "reviewed_head": "<full 40-char head SHA the lens analyzed>",
  "run": N,
  "records": [ { "k": "<key>", "s": "<site>", "tag": "...", "ch": "inline | rollup | note | concur",
                 "open": true, "cid": <comment id>, "title": "...", "path": "...", "line": N } ],
  "since": { "resolved": X, "still_open": Y, "newly_added": Z, "incorrect_fix": W,
             "improperly_resolved": V, "disagreements": U, "held_zero_commit": H },
  "unexplored": N, "ledger_rows": N, "resolve_failed": [ "<thread url>" ],
  "ci_safety": "Go | No-Go", "ci_safety_rationale": "...", "surfaces": { ... },
  "sum": "<checksum>"
} -->
```

`records` is the lens's **ledger**: one record per finding the lens
has ever raised, whatever channel showed it (§9a), each either `open`
or closed with a reason. Every count and verdict is derived from the
ledger and the live thread state, so a finding is counted exactly
once. `unexplored` is the count of below-must-fix candidate sites the
lens deliberately left unexplored under the effort budget (§13b); it
is `0` for an exempt lens (§13d). `ledger_rows` is the size of the
lens's enumerate-then-evaluate ledger (§13e).

`reviewed_head` is the authoritative record of which head the state
describes. Consumers (the aggregator, re-review scoping, any external
trigger deciding whether a PR needs a new pass) read it from the
summary review.

**Legacy.** PRs reviewed before this scheme carry one
`<!-- fprime-agent: <name> v1 -->` metadata review per lens. The
script reads `reviewed_head` and `run` from it and rebuilds the
ledger from the lens's threads; it never updates or adds such a
review.

### Verdict (Go / No-Go)

- `Go` iff the lens has **no open must-fix record** AND ran cleanly.
- Otherwise `No-Go`.

Resolved must-fix history does not block `Go`; what matters is what
is still open.

### Optional CI safety metadata

Agents that contribute to CI safety (security, supply-chain) also
set in their findings file, and so in their lens state:

```
"ci_safety": "Go" | "No-Go",
"ci_safety_rationale": "<one line>"
```

`CI safety: No-Go` rule (applies to the security agent and the
supply-chain agent): **iff outstanding `**must fix**` count > 0 within
the agent's CI-safety scope.** Nothing else (could-fix,
future-work) triggers a CI No-Go.

### Supply-chain agent: surfaces emission

The supply-chain agent (only) also sets a `surfaces` object in its
findings file. The summary renders it as the `Supply-chain surfaces`
table. One entry per supply-chain scope category, in this fixed
order:

```
"surfaces": {
  "Dependencies": "clean | <one-line description>",
  "Vendored / submodule": "clean | <one-line description>",
  "Build / test infrastructure": "clean | <one-line description>",
  "Workflows / actions / scripts": "clean | <one-line description>",
  "Generator output": "clean | <one-line description>",
  "Prompt-injection": "clean | <one-line description>",
  "Review-system integrity": "clean | <one-line description>"
}
```

Cell-content rules:

- `clean` — the PR diff did not touch this surface, OR it touched the
  surface and the agent found nothing outstanding.
- `<N must-fix / could-fix> — <one-line description>` —
  the PR touched the surface and the agent has outstanding findings on
  it. Counts roll up the current outstanding triage-tag tiers. The
  one-line description names the worst-tier finding for the surface
  (e.g., `1 must-fix — action 'org/foo@main' unpinned in build-image.yml`).
- The entry order is fixed; every category appears on every run so a
  reviewer can confirm coverage without inferring from absences.

If the supply-chain agent FAILED (orchestrator reports
`FAILED: <reason>`), no lens state is reported and the summary shows
the lens as an ERROR row (see `review-summary`).

---

## 3. "Introduced by this PR"

Lives in `.claude/skills/pr-diff-scoping/SKILL.md`. Summary:

1. Offending line is added or modified in the PR diff → introduced.
2. Offending line is unchanged, but a new caller added by the PR widens
   its reach → introduced.
3. Offending line is unchanged and reachable only by paths that
   existed before → preexisting → `**future work**` (never
   `**must fix**`).

---

## 4. Low-confidence findings + maintainer ping

When an agent is below its internal confidence threshold (rubrics live
in each agent's `.claude/agents/<name>.md`):

1. **Still pick the appropriate triage tag** on severity grounds —
   `**must fix**` or `**could fix**`. Never silently
   downgrade or drop (see §8, Priority 1).
2. **Append a maintainer ping** at the end of the comment body, sourced
   from `.claude/skills/maintainer-lookup/SKILL.md`:

   ```
   cc @<maintainer1> @<maintainer2> — low-confidence finding, please confirm.
   ```

3. **Maintainer-lookup order** (see the skill for the algorithm):
   1. Parse `README.md` "Core Maintainer(s)" table for the relevant
      product (`F Prime → @LeStarch, @thomas-bc`).
   2. Security agent additionally consults "Role / Team Member" →
      `Security Overseer @bitWarrior`.
   3. `git log` recent approvers on the touched path.
   4. Fallback: `@LeStarch, @thomas-bc`.

A maintainer ping is required on every low-confidence finding. The tag
itself is never downgraded by the ping; the ping is additive.

---

## 5. Orchestrator kickoff convention (thanks lives here)

Sub-agent thanks is **not** posted on GitHub and **not** in any agent's
working response. It lives exclusively in the kickoff prompt the
orchestrator sends to each sub-agent on invocation.

- The orchestrator agent (`review-orchestrator`) carries the
  session preamble and one per-lens directive block per reviewer in
  its body; one kickoff prompt is assembled per review session.
- Each session preamble opens with a brief, sincere thanks line.
- Neither the orchestrator nor the sub-agents render this thanks to
  the human operator or post it on GitHub.

This is a one-way orchestrator→agent prompt-level convention.

---

## 6. De-duplication

The script (`post-inline-review`) is the only writer to the PR, and
it never posts the same thing twice:

- A finding is identified by its `finding-key` (§7). A key that
  already has a record in the lens's ledger is never posted again.
- There is exactly **one** summary review per PR, identified by
  `<!-- fprime-review-summary v1 -->`. On re-runs it is **updated in
  place** when the review event is unchanged (the **quiet-run**
  path). It is dismissed and resubmitted only when the event must
  flip between `APPROVE` and `REQUEST_CHANGES` (the event of a
  submitted review cannot be edited), or when the prior review is
  already `DISMISSED`. Both paths leave exactly one live summary
  review on the PR.
- A lens's new threads go in one review with an empty body. A run
  with no new threads posts **no review at all** — an empty review
  object is never created.

### 6a. Cross-agent de-duplication (site-key + concurrence)

The `finding-key` hashes in `agent_name`, so it de-duplicates only
*within* one lens. To prevent ten reviewers from posting the same
underlying issue as ten separate threads, every finding also carries
an agent-agnostic **site-key**:

```
site-key = sha256(file_path + "|" + anchor)
```

Two findings with the same site-key are anchored to the same spot;
whether they are the same *issue* is decided by the concurrence rule.

**First-poster-wins concurrence rule.** Reviewer sessions run
sequentially in a fixed order, and the lenses inside a session run in
registry order (orchestrator §Sequence, §13a). Before writing its
findings, a lens reads the other lenses' open threads from
`review_post.py inventory`:

- **Same underlying issue, different lens** → the lens sets
  `concur_with` on its finding. The script opens no thread and posts
  **no reply**; the concurrence is a record in the lens's ledger, so
  the finding is still counted for that lens (Priority 1 is
  preserved) and the summary lists the lens under `also:` on the
  issue. Only when the concurring lens's tag is **stricter** than
  the thread's does the script post one concurrence reply (§9)
  stating it; the issue then counts at the stricter tag.
- **Same spot, genuinely different issue** → a normal finding. The
  site-key match alone never suppresses a distinct finding.

A thread is resolved when the lens that opened it marks its finding
`fixed`. A concurrence another lens still holds as `still_applies`
goes on as that lens's note in the summary, under its own title, so
no open thread describes a finding that is already fixed.

**Aggregation backstop.** At aggregation the script consolidates what
the rule missed: open threads from different lenses with the same
site-key and the same finding class are one issue — the earliest
thread is kept, each later one is resolved **without a reply**, and
its record becomes a concurrence on the kept thread. The aggregator
may name further duplicate pairs at the same site-key that it judges
semantically equivalent (`review-summary` §5h). When in doubt it does
not consolidate: a false merge hides a finding; a false split is only
noise.

---

## 7. Re-review behavior

When a lens runs on a PR it has reviewed before, it follows
`.claude/skills/re-review-state/SKILL.md`: inventory, analysis of the
new head, one verdict per open finding, then the script.

### Keys

Every inline comment carries a hidden identity footer:

```
<!-- fprime-agent: security-review; finding-key: <key>; site-key: <skey>; v2 -->
```

(Legacy `v1` footers omit the site-key; the script reads both.)

```
finding-key = sha256(
    agent_name + "|" +
    file_path  + "|" +
    anchor     + "|" +
    finding_class
)
```

`anchor` is **not** a line number (lines drift). It is the enclosing
symbol name (function / class / FPP entity) plus a 40-character
whitespace-normalized fingerprint of the offending line. The script
computes it from the `symbol` and `line_text` fields of the finding.

### Scope of a re-run

Let `last_reviewed_head` be the `reviewed_head` in the lens's prior
state. Then:

- **Must-fix candidates** are always in scope across the whole PR diff
  (`<base>...<head>`), exactly as on run 1.
- **Below-must-fix new findings** (`could fix`, `future work`) are in
  scope only where the incremental diff
  `<last_reviewed_head>...<head>` reaches, applying the same
  introduced/preexisting rules as `.claude/skills/pr-diff-scoping/SKILL.md`
  with the incremental diff in place of the PR diff. Below-must-fix
  issues on code untouched since `last_reviewed_head` were in scope
  on the run that reviewed that code, so silence there is not a new
  omission (Priority 1 applies to in-scope findings).
- **Zero-commit guard.** When `last_reviewed_head == <head>` the
  author has changed nothing, and the script posts **no new
  below-must-fix finding** from that lens — neither thread nor note.
  It reports the number held. A new must-fix is still posted.
- Findings with a prior key and incorrect-fix follow-ups are
  unaffected by scoping — they are matched, resolved, un-resolved, or
  escalated across the whole PR.
- If `last_reviewed_head` cannot be resolved or compared (e.g. it was
  discarded by a force-push), fall back to the full PR diff for all
  tiers. When in doubt, widen the scope, never narrow it.

The point is that a re-run responds to what the author changed:
reposting low-severity observations on code the author has not
touched since the last pass is churn, not review.

### Match and act

The lens gives each of its open findings a verdict — `still_applies`
or `fixed` — from the code on the new head, never from a reply. The
script then acts:

| Lens verdict | Thread state | Meaning | Action |
|---|---|---|---|
| still applies | not resolved, no contributor replies | Same finding still applies | **Do nothing.** **Never repost.** |
| still applies | **resolved by a core maintainer** | **Maintainer adjudicated.** The maintainer has decided the finding does not need to be fixed. | **Do nothing** — on this and every later run. The finding is closed in the ledger. |
| still applies | **resolved by anyone else** | **Improperly resolved.** | **Un-resolve + one reply** with the improper-resolution body shape (§9) and maintainer ping per §4. |
| still applies | not resolved, but contributor has replied | Possible disagreement | **One reply + escalate** per §11. |
| fixed | not resolved | Cleanly fixed | **Resolve the thread silently** (GraphQL `resolveReviewThread`). No reply. |
| fixed | already resolved, or the finding is a note | Already settled | **Do nothing.** |
| new finding in the same symbol as a prior one, different `finding_class` (`follow_up_of`) | n/a | Author attempted a fix that left a different problem | **Incorrect-fix follow-up:** new thread carrying `Follow-up to: <link to prior>`. |
| new finding covered by another lens's open thread at the same site-key | n/a | Cross-agent duplicate (§6a) | **Concurrence** recorded in the ledger; no thread, no reply unless stricter. |
| new finding, no related prior | n/a | Brand-new finding | **Route** to a thread, a rollup or a note (§9a), subject to the zero-commit guard. |

The script refuses to run while an open finding has no verdict, so no
thread is ever resolved because a lens forgot to mention it.

### Resolution mechanism

A clean fix resolves the thread and says nothing: the resolved thread
*is* the record, and a `Fixed in <sha>` reply is one more
notification about something the author already knows. If
`resolveReviewThread` is refused, the script does **not** fall back
to a reply. It records the thread in `resolve_failed`, and the
summary shows a warning line at the very top with the links until
the threads are resolved — a visible defect in the review system's
permissions rather than a quiet degradation. Threads that carry a
legacy `Fixed in` reply are recognized as fixed.

### Guardrails (never)

- **Never repost** a finding whose `finding-key` is already in the
  lens's ledger, open or adjudicated.
- **Never resolve** a finding that still applies on the new head,
  even if the author replied "fixed".
- **Never silently accept** a non-maintainer's resolution of a thread
  whose finding still applies.
- **Never reopen, reply to, or repost** a thread a core maintainer
  resolved; that is the adjudication §0 defers to.
- **Never argue.** On disagreement, one polite escalation reply +
  maintainer ping, then stop (§11).
- **Never open a new thread** for a finding another lens's open
  thread already describes at the same site-key — concur (§6a).
- **Never post routine bookkeeping**: no `Fixed in` reply, no
  ordinary concurrence reply, no duplicate-close reply, no per-lens
  metadata review. That state lives in the hidden lines of the
  summary.
- **Never write to the PR except through the script.**

---

## 8. Agent priorities, in order

Tiebreakers when other contract rules underdetermine behavior. Apply
in strict order; the earlier wins.

**Priority 1 — Do not discard or omit findings.**
- If the agent saw something in-scope, it posts. Tag conveys
  importance; the agent does not gatekeep on "is it worth saying?"
  Scope is defined by the PR diff (`pr-diff-scoping`) and, on re-runs,
  by §7 "Scope of a re-run"; a finding outside that scope is not "omitted".
- Low confidence is not a reason to omit (§4).
- Every currently-true finding is reflected in the agent's summary
  counts even if its comment was inherited from a prior run.
- Tag columns are cumulative because of this priority.

**Priority 2 — Give the concrete fix when it is small.**
- When the fix is a one-or-few-line diff, state it, in prose or in a
  fenced ` ```suggestion ` block. The block is optional.
- A best-effort fix the agent isn't 100% sure of is still preferred
  over none — add `(best-effort fix; verify before applying)` and tag
  the maintainer per §4.
- Priority 2 never overrides Priority 1.

**Priority 3 — Be succinct.**
- One finding per inline comment.
- Comment **prose** body ≤ 6 lines. The suggestion block itself does
  not count toward the line budget — GitHub renders it specially and
  it is the *useful* part of the comment.
- No restating context the reviewer sees in the diff.
- Summary tables are tables; no narrative around them.
- Outstanding-must-fix bullets are one line each.
- Aggregator's top-level comment fits roughly one screen on average.
- Priority 3 never overrides Priorities 1 or 2.

---

## 9. Inline comment body shape

The script builds every body from the fields of the findings file
(`post-inline-review` §2); a lens writes the fields, not the layout.

### Fresh finding (initial post on a thread)

```
[<review_label>] **<tag>** <title: one line, what is wrong, ≤ 100 characters>
Why: <one sentence — the consequence, or the claim that is now false>
Fix: <one sentence — the remedy; or `below` when a suggestion block follows>
Evidence: <optional, one sentence — how to verify>
Sites: <rollups only — see §9a>

```suggestion
<concrete fix>          (omitted if no fix expressible)
```

(low-confidence-only)
cc @<maintainer1> @<maintainer2> — low-confidence finding, please confirm.

<!-- fprime-agent: <name>; finding-key: <key>; site-key: <skey>; v2 -->
```

`<review_label>` is the agent's `review_label` from
`agent-registry.yml` (e.g., `Security`, `Supply Chain`,
`C++ Design`, `Documentation`, `Design`, `Test Quality`,
`Correctness`, `Operational`, `Maintainability`).

The title names the defect, not the rule it breaks. `Why`, `Fix` and
`Evidence` are one sentence each, at most 240 characters; the script
rejects a longer or multi-line field instead of posting it. A
sentence that does not fit is a sign the finding is two findings or
the rationale is being argued rather than stated.

### 9a. Channels: where a finding is shown

Every in-scope finding is reported (Priority 1); the channel only
decides how much of the PR page it occupies.

| Channel | What goes there | Rendered as |
|---|---|---|
| Inline thread | Every `must fix`. Any finding with a concrete suggestion block. Any below-must-fix finding whose understanding needs the code in view: behaviour changes, state-machine / sequence, ownership / lifetime, timing / resource. Low-confidence findings and incorrect-fix follow-ups. | One comment on the line. |
| Rollup | Three or more other below-must-fix findings of the same `finding_class` in the same file that share one remedy. | One comment at the first site, with a `Sites:` line listing every site. Each site is its own ledger record. |
| Note | Any other below-must-fix finding: self-explanatory from its title, no suggestion block, no code needed in view. | One line in the summary's collapsed Notes. No thread. |

### Improper-resolution reply

Posted on a thread the script un-resolved (see §7).

```
[<review_label>] **Improperly resolved.** This finding still applies on <sha>.

<≤ 3 prose lines: what the agent re-checked and why the finding
remains live; link to the prior comment if helpful>

cc @<maintainer1> @<maintainer2> — contributor resolved without addressing; please adjudicate.

<!-- fprime-agent: <name>; finding-key: <key>; v1; reply-kind: improper-resolution -->
```

### Disagreement escalation reply

Posted by the agent on a thread where the contributor has pushed back
and the finding still applies (see §11).

```
[<review_label>] **Disagreement — escalating.** I still flag this on <sha>; the contributor's response above indicates we disagree.

<≤ 3 prose lines: what the agent re-checked; one sentence
acknowledging the contributor's point and one sentence on why the
agent still flags the finding>

cc @<maintainer1> @<maintainer2> — needs human adjudication.

<!-- fprime-agent: <name>; finding-key: <key>; v1; reply-kind: disagreement -->
```

The `reply-kind` HTML attribute lets the agent recognize its own prior
escalation replies on subsequent runs and avoid double-escalating the
same thread.

### Concurrence reply (stricter severity only, §6a)

Posted only when a concurring lens's tag is **stricter** than the
tag of the thread it concurs on. An ordinary concurrence posts
nothing.

```
[<review_label>] **Concur** — severity from this lens: **<tag>**. <the finding's Why sentence>

<!-- fprime-agent: <name>; finding-key: <key>; site-key: <skey>; v2; reply-kind: concurrence -->
```

### Replies that are no longer posted

`Fixed in <sha>` replies, ordinary concurrence replies,
`reply-kind: duplicate-close` replies and
`reply-kind: severity-promotion` replies are not posted. Threads that
carry them from earlier runs are read correctly: a duplicate-closed
thread stays closed, and a promoted thread stays promoted.

---

## 10. Posting mechanics

Everything is posted by
`.claude/skills/post-inline-review/review_post.py`; the skill beside
it documents the commands and the two input files. No agent calls a
GitHub write endpoint directly.

- `review_post.py lens` posts a lens's new threads as one review
  (event `COMMENT`, empty body), resolves and un-resolves threads,
  posts the exceptional replies of §9, and prints the lens state
  (§2). With nothing new to post it creates no review.
- `review_post.py summary` posts the single summary review keyed by
  `<!-- fprime-review-summary v1 -->`. The review event is
  **`APPROVE`** when both CI safety and Merge readiness are `Go`,
  **`REQUEST_CHANGES`** when either is `No-Go`. The body
  (`review-summary`) carries `<!-- reviewed_head: <sha> -->`, the
  `run` ordinal, and one hidden `lens-state` line per lens. On
  re-runs it is updated in place when the event is unchanged, and
  dismissed-and-resubmitted only when the event flips or the prior
  review is already `DISMISSED` (§6).

On an `APPROVE` event the script additionally requests the core
maintainers (`maintainer-lookup` §1b) as reviewers, once per PR,
recorded in the `<!-- maintainers_requested: -->` line
(`review-summary` §5i). No other agent requests reviewers.

---

## 11. Disagreement handling

When the contributor pushes back on a comment via replies (rather than
resolving the thread), the agent does not argue or re-litigate. It
elevates to a code owner once and stops.

### Detection

On a re-run (§7), a thread qualifies for disagreement escalation
iff ALL of the following hold:

1. The lens's verdict on the finding is `still_applies`.
2. The thread is **not** resolved (resolved threads use the
   improperly-resolved row of §7 instead).
3. The thread has at least one reply from a user other than the
   agent itself.
4. The agent has **not** already posted a `reply-kind: disagreement`
   reply on this thread in a prior run (the HTML attribute on the
   agent's own replies is the de-dup key — escalate once per thread).

Low-confidence findings (§4) are still eligible: the maintainer ping
is the whole point.

### Action

1. **Reply once** on the thread using the disagreement-escalation
   reply shape (§9). One reply, no further back-and-forth.
2. **Tag the code owner / maintainer** via
   `.claude/skills/maintainer-lookup/SKILL.md` (same 4-step lookup as §4).
3. **Do not resolve the thread.** Leave it open for the maintainer.
4. The script counts the escalation under `disagreements` in the
   lens state (§2).

### Relation to low-confidence pings (§4)

- Low-confidence ping = on the **initial** comment, because the
  agent isn't fully sure.
- Disagreement ping = on a **reply**, because the contributor and
  the agent disagree and a human needs to adjudicate.

Both use the same maintainer-lookup skill; the trigger and posting
site differ. A given thread can in principle carry both
(low-confidence on the first post; disagreement on a later reply) —
each ping happens at most once per thread.

---

## 12. Roles

Each entry in `agent-registry.yml` carries a `role` field:

- `orchestrator` — the single human entry point. Drives the reviewer
  sessions and then performs the aggregation itself. Posts no inline
  comments.
- `reviewer` — writes findings and hands them to the posting script
  (§10), which posts the inline threads they need. Reports its lens
  state (§2); posts no review of its own.
- `aggregator` — consumes the lens states and the open threads,
  reconciles severity (§14), then has the script submit ONE PR review
  with event `APPROVE` or `REQUEST_CHANGES` based on the consolidated
  Go/No-Go verdict.

The orchestrator iterates over `role: reviewer` entries to drive
reviewers, then executes the `role: aggregator` entry.

**A role is a lens, not a process.** How many sessions the review
occupies is an orchestration decision (§13) and never changes what is
posted:

- Several `role: reviewer` lenses may share one review session. Each
  lens still has its own findings file, its own inline comments under
  its own `review_label`, its own lens state (§2), and its own run
  ordinal. A reader of the PR cannot tell
  how lenses were packed.
- The orchestrator executes the `role: aggregator` entry itself rather
  than delegating it to a further session; the aggregator's own file
  governs the summary's content, and while acting in that role the
  orchestrator is bound by every aggregator rule, including the
  prohibition on analyzing code or opening new threads. The aggregator
  remains separately invocable for debugging.
- Lenses never merge, share, or trade findings inside a shared
  session. Each lens applies its own agent file and reaches its own
  conclusions; Priority 1 (§8) binds each lens individually. Sharing a
  session saves startup cost, not review work.

---

## 13. Review effort budget

Review cost is dominated by session startup and by deep verification —
full-file reads, caller tracing, reachability arguments. This section
bounds where that effort is spent. It bounds **investigation only**;
§1a governs tagging, and Priority 1 (§8) still forbids discarding
anything the agent actually found.

### 13a. Session packing

The orchestrator packs the reviewer set into one session per
`review_group` in `agent-registry.yml` and runs the groups in the
fixed order that registry's header specifies. A session holds at most
two lenses, both `lens_kind: judgement`; a `lens_kind: checklist` lens
always runs alone. Checklist lenses walk an enumerated list over every
hunk and measurably lose half or more of their recall when another
lens shares their context; judgement lenses do not. A reviewer with a
missing or unrecognized `review_group` or `lens_kind` runs in its own
session — never folded in silently, never skipped.

### 13b. Must-fix-first budget (non-exempt lenses)

A missed `must fix` is an unrecoverable failure; a missed `could fix`
is an acceptable saving. So each non-exempt
lens sweeps its scope for candidate sites, ranks them by the worst tag
they could plausibly carry, and spends deep verification on the
candidates that could be `must fix` — plus any below-must-fix
candidate cheap to confirm from context already read.

- The must-fix search itself is never weakened: full-file reads and
  caller tracing remain mandatory before asserting **or** dismissing a
  must-fix (§CONTEXT MANDATE in the orchestrator's kickoff prompts).
- Do not open new files or trace new call chains solely to firm up a
  `could fix` or `future work` item. Report those when already
  evident, and stop after roughly three per lens.
- Note in the findings file how many below-must-fix candidates were
  left unexplored: `unexplored_below_must_fix`.

### 13c. Slim first-pass reading (non-exempt lenses, run 1 only)

On run 1 a non-exempt lens reads of this contract only §0, §1/§1a,
§3, §4, and §8 — the sections that govern what it is looking for and
how to tag it. The remaining sections govern posting mechanics,
de-duplication and re-review state, which the lens follows through
`post-inline-review` and `re-review-state` as it posts.

On **run ≥ 2** this narrowing does not apply: re-review needs §6, §6a,
§7 and §11 in full, and a lens that skipped them would repost,
mis-resolve, or re-escalate. Each lens reads its own agent file in
full, always; of the skills that file references, it reads the ones
whose subject matter the diff actually touches.

### 13d. Safety exemption (mandatory)

A lens with `contributes_to_ci_safety: true` is **exempt from §13b
and §13c**, whichever session it shares; a non-safety lens in the same
session is not. It reads in full, caps nothing, and for
every value this PR lets ground or hardware touch (commands,
parameters, uplinked file content, sequence directives, config
constants a deployment can change) traces that value from its entry
point to every `FW_ASSERT`, buffer-size computation, index, and array
write it can reach, across files and components, per
`.claude/skills/fprime-ground-input-tracing/SKILL.md` and
`.claude/skills/fprime-hardware-input-tracing/SKILL.md`. The rationale
names which entry point reaches which assert.

A reachable assert or bound violation driven by a ground-settable
value is a `must fix`. Cost is never a reason to stop that trace
early: uniformly budgeting every lens measurably lost exactly this
finding class, which is why the exemption exists. The saving comes
from the other lenses.

### 13e. Enumerate-then-evaluate ledger (every lens)

A lens that reads the diff and writes findings as it goes reports a
different subset each run. Before writing any finding, a lens
enumerates every unit in its scope and then evaluates each one
explicitly:

1. **List** — in the order §13f fixes — every changed hunk, and within
   scope of the lens every changed or newly reachable `FW_ASSERT`,
   bound, index or array write, every ground- or hardware-settable
   value the PR introduces or re-routes, every documented claim the
   diff could falsify, and every checklist rule the lens's agent file
   enumerates. This is the ledger.
2. **Disposition** each ledger row as exactly one of `finding` (with
   the tag), `clean` (one clause why), or `out of scope` (the lens
   whose scope covers it). No row is left blank.
3. **Write** findings only from rows dispositioned `finding`. A
   ledger row is not itself a finding, and never posts.

The ledger is the lens's working state, kept in its own session
output, not posted to the PR; the findings file records only its
size: `ledger_rows`. The ledger fixes *what is examined*;
it does not lower the bar for *what is reported* — Priority 1 (§8) and
§1a apply to every row exactly as before. Safety lenses keep the ledger
too: it is a completeness device, not a budget. The ledger of a
non-safety lens is the must-fix-capable ledger of §13g.

### 13f. Scripted diff and fixed reading order (every lens)

A lens does not choose which files to read first. The orchestrator's
kickoff prompt carries the changed-file list in a fixed order, and
every lens reads in that order:

1. Changed `.fpp` models, then `docs/sdd.md` and other documentation,
   then headers, then sources, then tests, then build and CI files,
   then everything else; alphabetical by path within each class.
2. For each file: the whole file first (CONTEXT MANDATE), then its
   hunks top to bottom.
3. Only after the last file: caller tracing and the reads that
   tracing demands, in the order the ledger rows raise them.

The list and the hunks are extracted by the orchestrator once (`gh pr
diff`, `gh api .../files`), not re-derived by each lens. A lens that
finds a file the list omits reads it anyway and notes the omission in
its session output; the list bounds order, never scope.

### 13g. Must-fix-capable ledger (non-safety lenses)

The ledger grows with the diff — about 180 rows on a 2-file PR, over
1,000 on a 28-file PR — and most of the growth is rows that can at
worst yield a `could fix`. A lens without
`contributes_to_ci_safety: true` therefore enumerates the
**must-fix-capable ledger** only, at every PR size. On 16 merged PRs
reviewed once with each ledger, it tagged 72 of 78 true must-fixes
`must fix` against 63 for the full ledger, with 21 false must-fixes
against 25, at equal cost.

`.agents/tools/review_plan.py` also reports a size class, from the
limits in `agent-registry.yml` (`routing.large_pr`). It is
information for the summary and changes nothing a lens does:

| A PR is large when it… | Limit |
|---|---|
| changes more files than | 40 |
| changes more lines (additions + deletions) than | 2,000 |
| is cross-cutting: touches at least | 4 components, in more than 20 files |

A component is the directory of a changed `.fpp` model or C/C++ file,
cut before any `test` or `docs` directory. Topologies, subtopologies
and deployments a component change drags along are affected, not
counted. Of the 300 PRs before these limits were set, 7 % were large.
The orchestrator never judges size itself.

The must-fix-capable ledger keeps, within the lens's scope:

1. every changed or newly reachable `FW_ASSERT`, bound, index and
   array write;
2. every ground- or hardware-settable value the PR introduces or
   re-routes;
3. every status, event or telemetry report of an operation's outcome,
   and every error path that changes state;
4. every documented claim the diff could falsify, and every new
   ground-facing command, event, channel or parameter;
5. every behavior change to an existing topology or deployment;
6. every rule of the lens's agent file whose violation that file or
   §1a tags `must fix`.

It drops the per-hunk rows and the checklist rules that can at worst
yield a `could fix`. Rows 1–5 are the §14 decision table, one row
per consequence; a row added there is added here.

- Reading is unchanged: every file in §13f order, whole file first.
  A problem found while reading a dropped row is still reported
  (Priority 1, §8); the limit bounds what is enumerated, not what may
  be raised.
- The lens records `<!-- ledger: must-fix-capable -->` beside
  `ledger_rows`.
- A safety lens keeps the full ledger of §13e (§13d).

---

## 14. Severity reconciliation at aggregation

Severity tagging is a cheap centralized judgement and an expensive
distributed one: reviewers reliably find the defective site, then
disagree about which tag it carries — a disagreement two runs of the
same reviewer set exhibit against each other. The aggregator therefore
arbitrates severity once, holding every finding and its rationale.

Before composing the summary, the aggregator re-reads each outstanding
finding's rationale and **promotes** any finding whose stated
consequence is must-fix-tier though its reviewer tagged it lower, by
applying the decision table below mechanically. The table is §1a's
consequence list, one row per consequence; it lives here and in
`review-summary` §5j only, and is never placed in a reviewer
prompt as a filter on what to raise — a reviewer-side table measurably
suppressed borderline findings, while the same table applied here
removed per-run tag drift without touching recall.

| `row` | The finding's own rationale demonstrates… | Tag after reconciliation |
|---|---|---|
| `ground-driven-assert` | a reachable `FW_ASSERT`, bound violation or out-of-range index driven by a ground-settable, uplinked or hardware-supplied value | `must fix` |
| `false-success-report` | success reported (status, event, telemetry) for an operation that failed or was rejected | `must fix` |
| `false-documented-claim` | a sentence in `docs/sdd.md`, the user manual or a public-API Doxygen comment that the PR makes false **and** that states a requirement, the behavior of a command, event, telemetry channel, parameter or port, or an operating limit (size, count, rate, range) | `must fix` |
| `missing-ground-interface-entry` | a new ground-facing command, event, channel or parameter absent from the document that enumerates them | `must fix` |
| `inconsistent-error-state` | state left inconsistent on an error path | `must fix` |
| `unapproved-deployment-change` | a behavior change to an existing topology or deployment without owner sign-off | `must fix` |
| `cross-reviewer` | together with an open finding of a **different** reviewer, one of the consequences above: one finding supplies the part the other lacks (e.g. one names the ground entry point, the other the unchecked index), or both independently state the same defect at the same site | `must fix` |
| (none) | none of the above | the reviewer's tag stands |

A row applies only when the rationale *states* the consequence — names
the entry point, the failed operation, the false sentence. "Could
become" or "might reach" does not match a row.

`false-documented-claim` does not cover an example or illustrative
value, a code comment inside a function body, a test comment, a
changelog line, or wording that is imprecise but not false; those keep
the reviewer's tag.

Each promotion carries its `row` and `evidence`: the words of the
finding (title, `Why`, `Fix` or `Evidence`) that state the consequence,
quoted verbatim. A `cross-reviewer` promotion also carries `with` (the
other reviewer's finding) and `with_evidence` quoted from it. The
script rejects a promotion whose row is not in the table, whose quote
is not found in the finding, or whose `with` finding belongs to the
same reviewer (`post-inline-review` §4).

- **Never demote** a reviewer's `**must fix**`. Arbitration is
  one-directional; a maintainer resolving the thread is how a
  disputed must-fix is settled (§0).
- A reviewer's tag below a rule's stated default is not re-argued
  here: the script rejects it at the lens unless the finding gives the
  rule's own downgrade condition (`post-inline-review` §2), and lists
  that reason in the promotion log.
- Promote on the finding's own stated rationale, not on the
  aggregator's fresh analysis of the code. The aggregator does not
  analyze code (`review-summary` §Role); if the rationale
  does not demonstrate the consequence, the tag stands.
- A promoted finding counts as `must fix` in the summary's Totals,
  `Outstanding must-fix items`, and both verdicts (§5c) — so a
  promotion can flip `Merge readiness` to `No-Go`.
- A lens's own ledger is **not** rewritten: the promotion is held in
  the summary's hidden state, and the script applies it whenever it
  counts or lists that finding.
- Every promotion, and every deliberate non-promotion of a finding the
  aggregator considered, is recorded in the summary's promotion log
  (`review-summary` §5j) so the arbitration is auditable
  rather than silent.
- A promotion posts no reply on the thread. The summary's numbered
  must-fix list links the thread and states `promoted from <tag>`
  with the consequence, so the reader meets the promotion where the
  blockers are listed.
