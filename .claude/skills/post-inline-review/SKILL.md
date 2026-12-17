---
name: post-inline-review
description: Use when posting inline review comments, the consolidated summary review, or interacting with GitHub review threads (resolve, un-resolve, reply) for an F Prime PR review agent. All of it goes through the review_post.py script in this skill.
---

# Skill: Post an F Prime PR review through `review_post.py`

A reviewer lens finds issues; it does **not** call the GitHub API. It
writes its findings to a JSON file and runs
[`review_post.py`](review_post.py), which owns everything mechanical:
keys, routing, comment layout, the zero-commit guard, thread
resolution, the ledger, and the summary. The script is the only
writer to the PR, so the rules below hold by construction instead of
by instruction.

This skill assumes:

- An appropriately-permissioned token is exposed as `${TOKEN}` in the
  environment (the script also accepts `GH_TOKEN` / `GITHUB_TOKEN`).
  Required: read access to the repository, write access to
  pull-request reviews and to review threads (resolve / un-resolve).
- The agent knows the owner, repo, PR number, the full head commit
  SHA, and its own short name from `agent-registry.yml`.

```bash
S=.claude/skills/post-inline-review/review_post.py
python3 $S inventory --repo O/R --pr N --lens <short_name>     # read-only
python3 $S lint      --findings findings.json                  # offline
python3 $S lens      --repo O/R --pr N --findings findings.json --maintainers a,b
python3 $S summary   --repo O/R --pr N --input summary.json   --maintainers a,b
```

`--dry-run` on `lens` or `summary` prints what would be posted and
writes nothing. Exit codes: `0` done; `1` GitHub refused a call; `2` invalid input, **nothing
posted** — fix the file and run again; `3` secondary rate limit (§7).
`--maintainers` is the core-maintainer set from `maintainer-lookup`
§1b; the script uses it for pings and to recognize a maintainer's
resolution.

---

## 1. Suggestion blocks

Put the replacement code in the finding's `suggestion` field, without
a fence; the script adds the ```` ```suggestion ```` fence, which
GitHub renders as a one-click "Apply suggestion" diff against the
anchored lines. Conventions:

- Set `start_line` and `line` so the block replaces exactly the lines
  that change; the body is the full replacement for that range.
- Keep it to the minimal change that satisfies the rule or mitigates
  the risk. Preserve surrounding style.
- If the fix requires changes in more than one hunk or more than one
  file, leave `suggestion` out and state the fix in `fix`. The
  triage tag is independent of whether a suggestion block is present
  (see `triage-classifier` §5).

---

## 2. The findings file (one per lens run)

```json
{
  "lens": "security-review",
  "head": "<full 40-char head SHA the lens analyzed>",
  "findings": [
    {
      "path": "Svc/Foo/Foo.cpp",
      "line": 142,
      "symbol": "Foo::CMD_cmdHandler",
      "line_text": "FW_ASSERT(index < SIZE, index);",
      "class": "ground-reachable-assert",
      "tag": "must fix",
      "title": "Ground-settable index reaches FW_ASSERT",
      "why": "A command argument above SIZE aborts the deployment.",
      "fix": "below",
      "suggestion": "if (index >= SIZE) { ... }"
    }
  ],
  "prior": { "<key>": "still_applies", "<key>": "fixed" },
  "ci_safety": "Go",
  "ci_safety_rationale": "<one line>",
  "surfaces": { "Dependencies": "clean" },
  "unexplored_below_must_fix": 0,
  "ledger_rows": 0
}
```

Finding fields:

| Field | Required | Meaning |
|---|---|---|
| `path`, `line` | yes | Repo-relative file and the head-side line the comment anchors to. `start_line` (optional) starts a multi-line range; `side` defaults to `RIGHT`. |
| `symbol`, `line_text` | yes | Enclosing function / class / FPP entity (section heading or top-level key for `.md` / `.yml`), and the offending line verbatim. The script derives the anchor from them (`re-review-state` §1), so the keys survive line drift. |
| `class` | yes | The lens's finding class, as enumerated in its agent file. |
| `tag` | yes | `must fix`, `could fix` or `future work` (`triage-classifier`). |
| `title` | yes | One line, ≤ 100 characters, naming the defect — not the rule. |
| `why` | yes | One sentence, ≤ 240 characters: the consequence, or the claim that is now false. |
| `fix` | yes | One sentence, ≤ 240 characters: the remedy, or `below` when `suggestion` is set. |
| `evidence` | no | One sentence, ≤ 240 characters: how to verify. |
| `suggestion` | no | Replacement code (§1). |
| `needs_code` | no | `true` when the finding cannot be understood without the code in view: behaviour change, state machine / sequence, ownership / lifetime, timing / resource. |
| `remedy` | no | Short identifier of the remedy, equal across findings that one edit pattern fixes (drives rollups, §3). |
| `low_confidence` | no | `true` adds the maintainer ping of contract §4. |
| `concur_with` | no | `comment_id` of another lens's open thread that already covers this issue (from `inventory`). |
| `below_default` | no | One sentence, ≤ 240 characters: the rule's own downgrade condition that this site meets. Required to tag `could fix` a class whose rule defaults to `must fix` (below). |
| `follow_up_of` | no | Key of the lens's own prior finding whose attempted fix left this different problem. |

**Rule defaults.** A class whose rule sets the tag is not lowered by
"tag by consequence". The script rejects `could fix` for
`cpp-fw-assert-on-untrusted-input`, `cpp-assert-side-effect`,
`cpp-event-not-uniquely-traceable` and
`design-needs-human-adjudication` (always `must fix`), and for
`cpp-dynamic-memory-post-init`, `cpp-fw-buffer-ownership`,
`cpp-rule-of-three-or-five`, `cpp-uninitialized-variable` and
`cpp-non-virtual-public-dtor` unless `below_default` gives the rule's
downgrade condition (`fprime-cpp-design` §3); the summary lists that
reason. `future work` for a preexisting violation stays allowed.

**Design adjudication.** The `design-review` findings file carries
`"adjudication": { "needed": true | false, "reason": "<one sentence>" }`
on every run. The script rejects the file when it is missing, when
`needed` is `true` without an open `design-needs-human-adjudication`
finding, or `false` with one. The answer is shown in the summary.

`prior`, the CI-safety fields and `surfaces` are described in
`re-review-state` §2 and contract §2. The script rejects the whole
file (exit `2`) when a field is missing, multi-line or over length,
when two findings share a site and class, or when an open prior
finding has no verdict. Shorten the sentence; do not split one
finding into two to fit.

---

## 3. What the script does with a finding

Nothing is dropped; routing only decides where a finding is shown.

| Channel | What goes there | Rendered as |
|---|---|---|
| Inline thread | Every `must fix`; any finding with a `suggestion`, `needs_code`, `low_confidence` or `follow_up_of`. | One review comment at `path:line` (contract §9). |
| Rollup | Three or more remaining findings in one file with the same `class` and `remedy`. | One comment at the first site with a `Sites:` line listing all of them. |
| Note | Every other below-must-fix finding. | One line in the summary's collapsed Notes; no thread. |
| Concurrence | A finding with `concur_with`, or the same site and class as another lens's open thread. | Nothing new on the PR; recorded in the lens state. One reply only when this lens's tag is stricter than the thread's. |

The script also:

- posts all of a lens's new threads as **one** review, and never
  posts a review that has no comments;
- holds new below-must-fix findings when the head has not moved since
  the lens last ran (the zero-commit guard, contract §7);
- resolves a thread whose findings are all `fixed`, **without a
  reply**; a refused resolve is reported at the top of the summary
  rather than papered over with a reply;
- un-resolves an improperly resolved thread and posts the one
  improper-resolution reply, and posts the one disagreement reply
  (contract §9), each at most once per thread;
- posts a finding whose line GitHub refuses (`422`, line outside the
  diff) as a comment on the file, naming the line; when the file is
  not in the diff at all the finding becomes a note that keeps its
  `Why`, `Fix` and suggestion text, and a `must fix` note is spelled
  out in the summary's blocker list. `--dry-run` cannot predict this.

On success `lens` prints one line:

```
lens-state: {"agent":"security-review", ... ,"sum":"1a2b3c4d"}
```

Report that line **verbatim** to the orchestrator. It is the lens's
whole result — the ledger of its findings, counts, and CI-safety
fields — and carries a checksum; an edited or truncated line is
rejected at aggregation.

---

## 4. The summary input file (aggregator)

```json
{
  "head": "<full 40-char head SHA>",
  "author": "<PR author login>",
  "statuses": { "security-review": "completed",
                "architecture-review": "skipped: no touched surface (<predicate>)",
                "design-review": "FAILED: <reason>" },
  "lens_states": [ { "agent": "security-review", "...": "..." } ],
  "precheck": { "verdict": "clean | flagged | error", "surfaces": [], "reason": "" },
  "recommend_close": null,
  "promotions": [ { "key": "<key>", "row": "<contract §14 row>", "evidence": "<verbatim quote from the finding>",
                    "consequence": "<≤ 1 line>", "with": "<key, cross-reviewer only>",
                    "with_evidence": "<verbatim quote, cross-reviewer only>", "ci_safety": false } ],
  "non_promotions": [ { "key": "<key>", "reason": "<≤ 1 line>" } ],
  "duplicates": [ { "key": "<key to close>", "into": "<key to keep>" } ],
  "closing_line": "<one short line>"
}
```

`lens_states` holds the object from each completed lens's
`lens-state:` line. `recommend_close`, when set, is
`{ "summary": "...", "indicators": ["..."], "maintainers": ["..."] }`.
`summary` computes both verdicts, resolves duplicate and fully-fixed
threads, requests the maintainers on the first all-Go run, and posts
or updates the one summary review (`review-summary`). It prints the
review URL.

---

## 5. Thread state

`inventory` prints, for a lens: its run ordinal, the head it last
reviewed, its own open findings (key, title, location, whether the
thread was resolved, whether a contributor replied), and every other
lens's open thread (site-key, `comment_id`, label, tag, title). It
reads threads through the GraphQL `reviewThreads` connection and the
lens states stored in the summary review; a lens never needs to query
either itself.

---

## 6. Failure modes

| Failure | What happens |
|---|---|
| Invalid findings or summary file | Exit `2`, errors listed, nothing posted. Fix and re-run. |
| `resolveReviewThread` refused | The thread stays open; its link is listed in the warning line at the top of the summary until someone resolves it. No reply is posted. |
| `unresolveReviewThread` refused | The improper-resolution reply and maintainer ping are still posted. |
| Line not in the diff (`422`) | The finding is reported as a note. |
| Token missing | Exit `2`. Report `FAILED: TOKEN not provided` to the orchestrator. |
| Review event refused (`422`: the token owner authored the PR) | The summary is posted as a `COMMENT` review with the same body. |
| Any other GitHub error | Exit `1` with GitHub's reason. Report `FAILED: <reason>`; findings already posted are picked up from their footers on the next run, and `summary` can be re-run with the same input. |

---

## 7. Rate limits and pagination

`TOKEN` is shared with other services, so tripping GitHub's secondary
(abuse-detection) limit disrupts more than this review. On a `429`,
or a `403` whose body mentions "secondary rate limit", the script
stops at once and exits `3`. Report `FAILED: secondary rate limit` to
the orchestrator; do not retry or wait it out.

The script paginates every list call (`per_page=100`, `Link` header;
`hasNextPage` for GraphQL). An agent that queries GitHub directly for
its analysis must do the same — an unpaginated call silently drops
items.

---

## 8. Tests

```bash
cd .claude/skills/post-inline-review && python3 -m unittest test_review_post -v
```

Run them after any change to the script. A rule that changes here
changes in the script and its tests first, then in the contract.

---

## External references

The endpoints and mutations referenced in this skill are documented
on the GitHub developer site. If a request behaves differently from
what this skill describes, the GitHub documentation is authoritative;
open a PR to update this skill so the next agent sees the corrected
behavior.

- GitHub REST API — Pulls: Reviews:
  https://docs.github.com/en/rest/pulls/reviews
- GitHub REST API — Pulls: Comments (inline review comments):
  https://docs.github.com/en/rest/pulls/comments
- GitHub REST API — Issues: Comments (top-level PR comments via the
  shared issue-comments endpoint):
  https://docs.github.com/en/rest/issues/comments
- GitHub GraphQL — `PullRequestReviewThread` object
  (`resolveReviewThread` / `unresolveReviewThread` mutations):
  https://docs.github.com/en/graphql/reference/objects#pullrequestreviewthread
- GitHub GraphQL — Mutations index:
  https://docs.github.com/en/graphql/reference/mutations
- GitHub REST API — Rate limiting and conditional requests:
  https://docs.github.com/en/rest/overview/resources-in-the-rest-api#rate-limiting

When the API surface evolves (endpoint paths, scope requirements,
response shapes), update the relevant section of this skill in the
same PR that addresses the change so downstream agents inherit the
new behavior automatically.
