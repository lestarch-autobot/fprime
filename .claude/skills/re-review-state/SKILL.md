---
name: re-review-state
description: Use when re-running a review on a PR that already has prior comments; explains the stable finding-keys, the verdict (still_applies or fixed) a lens gives each of its open findings, and what review_post.py then does - nothing, silent resolve, improper-resolution or disagreement escalation, or a follow-up.
---

# Skill: Re-review state (keys, verdicts, decision table)

How a reviewer lens behaves on the second-and-later run on the same
PR. The behavioral rules and the decision table live in the review
contract §7. The lens supplies judgement — does each finding still
apply? — and `.claude/skills/post-inline-review/review_post.py`
carries out the rest.

---

## 1. Keys

The script computes both keys from fields of the findings file
(`post-inline-review` §2); a lens never hashes anything itself.

```
anchor      = symbol + ":" + fingerprint
finding-key = sha256(agent_name + "|" + file_path + "|" + anchor + "|" + finding_class)
site-key    = sha256(file_path + "|" + anchor)
```

- `symbol` is the **enclosing symbol name** at the offending line —
  the deepest containing function / method / class / FPP entity. For
  `.md` / `.yml` files, the section heading or top-level YAML key.
  If it cannot be resolved, use `<file>`.
- `fingerprint` is the offending line (`line_text`) with leading and
  trailing whitespace stripped and interior whitespace collapsed,
  truncated or right-padded to exactly 40 characters.
- `finding_class` is the agent-defined name of the finding (e.g.
  `ground-reachable-assert`), enumerated in the lens's agent file.

No line number enters either key, so the same finding keeps its key
across reformatting and line drift. Comment footers carry the full
keys; the lens state and the `inventory` output use their first 16
hex characters.

---

## 2. Procedure for a lens on run ≥ 2

1. **Inventory.** Run `review_post.py inventory` for the lens. It
   returns the run ordinal, `last_reviewed_head`, the lens's own open
   findings, and the other lenses' open threads.
2. **Analyze the new head.** Scope per contract §7:
   - must-fix candidates across the whole PR diff, as on run 1;
   - new below-must-fix findings only where the incremental diff
     `<last_reviewed_head>...<head>` reaches (§2a);
   - when `last_reviewed_head` equals the head, look for must-fix
     candidates only — the script holds anything lower (zero-commit
     guard).
3. **Give every own open finding a verdict** in the `prior` map of
   the findings file, keyed by the `key` from the inventory:
   - `still_applies` — the defect is still present on the new head;
   - `fixed` — it is gone. Decide by reading the code, never from an
     author's "fixed" reply.
   A finding listed again under `findings` with the same site and
   class counts as `still_applies`. The script refuses to run while
   any open finding lacks a verdict, so nothing is resolved by
   omission.
4. **List new findings** under `findings`. Set `concur_with` when
   another lens's open thread already covers the same underlying
   issue at the same site (same spot but a genuinely different issue
   is a new finding). Set `follow_up_of` when an attempted fix left a
   different problem in the same symbol.
5. **Run `review_post.py lens`** and report its `lens-state:` line.

### 2a. Incremental diff for new below-must-fix findings

1. In the local clone, after fetching the PR head
   (`git fetch origin pull/{n}/head`):

   ```bash
   git diff --unified=0 <last_reviewed_head>...<head_sha>
   ```

   If `last_reviewed_head` is not in the object store (force-push),
   use `GET /repos/{owner}/{repo}/compare/{last_reviewed_head}...{head_sha}`
   — its `files[]` list is capped at 300 entries.
2. Widen the hunks with **newly reached** code: symbols whose callers
   were added or changed, per `pr-diff-scoping` applied to this
   incremental diff.
3. Keep a new below-must-fix finding only if it falls in those hunks
   or its enclosing symbol is newly reached. Must-fix candidates,
   follow-ups and every finding with a prior key are never dropped.
4. Fall back to the full PR diff when there is no
   `last_reviewed_head`, when it cannot be resolved (404 / unknown
   revision), or when the compare response has exactly 300 files.
   Widen on doubt; never narrow.

---

## 3. What the script does per finding

| Lens says | Thread state | Script action |
|---|---|---|
| `still_applies` | open, no contributor reply | Nothing. Never reposted. |
| `still_applies` | open, contributor replied | One disagreement reply with maintainer ping (contract §11), once per thread. |
| `still_applies` | resolved by a core maintainer | Nothing, now and on every later run: the maintainer adjudicated. The finding is closed in the ledger. |
| `still_applies` | resolved by anyone else | Un-resolve, plus one improper-resolution reply with maintainer ping, once per thread. |
| `fixed` | open | Resolve the thread. **No reply.** A rollup thread is resolved once every site on it is fixed. A thread another lens concurs on is resolved too; a concurrence that lens still holds goes on as its note in the summary. |
| `fixed` | already resolved, or a note | Closed in the ledger; nothing posted. |
| new finding | key was fixed on an earlier run | New thread carrying `Re-introduced after an earlier fix.` (GitHub cannot re-open the old one usefully). |
| new finding | key was closed by a maintainer | Nothing: adjudicated. |
| new finding | head unchanged since last run, below must fix | Held (zero-commit guard); counted, not posted. |
| new finding | otherwise | Routed per `post-inline-review` §3. |

---

## 4. Ledger and counts

The lens state holds one record per finding the lens ever raised —
thread, rollup site, note or concurrence — each `open` or closed with
a reason (`fixed`, `maintainer`, `duplicate`, `other`). Every count
in the summary is derived from those records and the live thread
state, so a finding is counted once however it was shown and however
many runs it stays resolved. There is no per-lens review on the PR to
update; the states live in hidden lines of the summary review.

On a PR reviewed before the lens state existed, the script rebuilds
the records from the lens's threads (footers) and its old
`<!-- fprime-agent: <name> v1 -->` metadata review, and reads a
legacy `**suggestion**` tag as `could fix`.

---

## 5. Guardrails (do not violate)

- Never mark a finding `fixed` because the author says so; read the
  new head.
- Never leave an open finding without a verdict.
- Never work around the script — no direct comment, reply, resolve
  or review call to GitHub. If the script rejects the input, fix the
  input.
- Never argue. The script posts one escalation; further back-and-
  forth is for the maintainer (contract §11).
- Never re-raise a finding a core maintainer resolved.

---

## 6. Edge cases

- **Force-push.** Keys do not depend on commits or line numbers, so
  findings still match. If `last_reviewed_head` is gone, §2a falls
  back to the full PR diff.
- **Contributor resolves without fixing and replies.** The
  improper-resolution row wins; one reply covers both.
- **A lens FAILED on the previous run.** Its state was not recorded,
  so its `last_reviewed_head` is the one before; the next run
  re-evaluates from there.
- **Token cannot resolve threads.** Fixed threads stay open and are
  listed in the summary's warning line until a human resolves them.

---

## 7. One-line summary

`Inventory; analyze the new head; give every open finding a verdict
(still_applies | fixed); list new findings; run review_post.py lens
and report its lens-state line.`
