#!/usr/bin/env python3
"""Deterministic GitHub posting for the F Prime multi-agent PR review.

Reviewer lenses find issues and write them to a findings file; this script
owns everything mechanical: keys, routing, comment layout, the zero-commit
guard, thread resolution, the ledger, and the blocker-first summary.

    review_post.py inventory --repo O/R --pr N --lens <short_name>
    review_post.py lint      --findings findings.json
    review_post.py lens      --repo O/R --pr N --findings findings.json
    review_post.py summary   --repo O/R --pr N --input summary.json

`--dry-run` prints the plan and writes nothing. `--threads` / `--reviews`
replace the GitHub reads with files (implies `--dry-run`). Exit codes:
0 done, 2 invalid input (nothing posted), 3 GitHub secondary rate limit.
The file formats are documented in SKILL.md beside this script.
"""

import argparse
import base64
import hashlib
import json
import os
import re
import sys
import urllib.error
import urllib.request
import zlib
from collections import defaultdict
from pathlib import Path

TAGS = ("must fix", "could fix", "future work")
LEGACY_TAGS = {"suggestion": "could fix"}
RANK = {tag: rank for rank, tag in enumerate(TAGS)}
TITLE_MAX = 100
SENTENCE_MAX = 240
ROLLUP_MIN = 3
NOTE_SUGGESTION_MAX = 600
BODY_MAX = 60000
SURFACES = (
    "Dependencies",
    "Vendored / submodule",
    "Build / test infrastructure",
    "Workflows / actions / scripts",
    "Generator output",
    "Prompt-injection",
    "Review-system integrity",
)
SUMMARY_MARKER = "<!-- fprime-review-summary v1 -->"
SINCE_KEYS = (
    "resolved",
    "still_open",
    "newly_added",
    "incorrect_fix",
    "improperly_resolved",
    "disagreements",
    "held_zero_commit",
)
ADJUDICATION = "design-needs-human-adjudication"
ADJUDICATION_ASK = "design needs human adjudication before deeper review."
ADJUDICATION_LENS = "design-review"
# Finding classes whose rule fixes the tag of an introduced violation. `future work`
# (preexisting) stays allowed. True: `could fix` needs a `below_default` reason.
# False: `could fix` is rejected.
CLASS_FLOOR = {
    "cpp-dynamic-memory-post-init": True,
    "cpp-fw-buffer-ownership": True,
    "cpp-rule-of-three-or-five": True,
    "cpp-uninitialized-variable": True,
    "cpp-non-virtual-public-dtor": True,
    "cpp-fw-assert-on-untrusted-input": False,
    "cpp-assert-side-effect": False,
    "cpp-event-not-uniquely-traceable": False,
    ADJUDICATION: False,
}
# Rows of the severity-reconciliation table (contract §14).
PROMOTION_ROWS = (
    "ground-driven-assert",
    "false-success-report",
    "false-documented-claim",
    "missing-ground-interface-entry",
    "inconsistent-error-state",
    "unapproved-deployment-change",
    "cross-reviewer",
)
CROSS_REVIEWER = "cross-reviewer"
REGISTRY = (
    Path(__file__).resolve().parents[3]
    / ".github"
    / "agents"
    / "_shared"
    / "agent-registry.yml"
)

FOOTER = re.compile(
    r"<!-- fprime-agent: ([\w-]+); finding-key: ([0-9a-f]+)"
    r"(?:; site-key: ([0-9a-f]+))?; v[12](?:; reply-kind: ([\w-]+))? -->"
)
HEAD = re.compile(r"^\[([^\]]+)\] \*\*([a-z ]+)\*\* (.*)$", re.M)
WHY = re.compile(r"^Why: (.*)$", re.M)
LENS_STATE = re.compile(r"<!-- lens-state: (\{.*?\}|z:[A-Za-z0-9+/=]+) -->", re.S)
SUMMARY_STATE = re.compile(r"<!-- summary-state: (\{.*?\}) -->", re.S)
LEGACY_META = re.compile(r"<!-- fprime-agent: ([\w-]+) v1 -->")


class InputError(Exception):
    """The findings or summary input breaks the format; nothing is posted."""


class RateLimited(Exception):
    """GitHub secondary rate limit; the run must abort, never retry."""


# --------------------------------------------------------------------------
# Keys, tags, registry
# --------------------------------------------------------------------------


def fingerprint(line_text):
    return " ".join(line_text.split())[:40].ljust(40)


def anchor(symbol, line_text):
    return "%s:%s" % (symbol, fingerprint(line_text))


def site_key(path, symbol, line_text):
    return hashlib.sha256(
        ("%s|%s" % (path, anchor(symbol, line_text))).encode()
    ).hexdigest()


def finding_key(lens, path, symbol, line_text, finding_class):
    return hashlib.sha256(
        (
            "%s|%s|%s|%s" % (lens, path, anchor(symbol, line_text), finding_class)
        ).encode()
    ).hexdigest()


def short(key):
    return (key or "")[:16]


def norm_tag(tag):
    tag = (tag or "").strip().strip("*").lower()
    return LEGACY_TAGS.get(tag, tag)


def load_registry(path=REGISTRY):
    """Reviewer entries of agent-registry.yml, in registry order."""
    entries, cur = [], None
    for line in Path(path).read_text(encoding="utf-8").splitlines():
        m = re.match(r"^  - name: (.*)$", line)
        if m:
            cur = {"name": m.group(1).strip()}
            entries.append(cur)
            continue
        m = re.match(r"^    (\w+): (.*)$", line)
        if m and cur is not None:
            cur[m.group(1)] = m.group(2).strip().strip("\"'")
    return [
        dict(
            lens=e["short_name"],
            label=e.get("review_label", e["short_name"]),
            ci_safety=e.get("contributes_to_ci_safety") == "true",
        )
        for e in entries
        if e.get("role") == "reviewer"
    ]


# --------------------------------------------------------------------------
# Lint and comment layout
# --------------------------------------------------------------------------


def _one_line(errs, where, name, value, limit):
    if not isinstance(value, str) or not value.strip():
        errs.append("%s: `%s` is required" % (where, name))
    elif "\n" in value or "-->" in value:
        errs.append("%s: `%s` must be one line without `-->`" % (where, name))
    elif len(value) > limit:
        errs.append("%s: `%s` is %d chars, limit %d" % (where, name, len(value), limit))


def lint_finding(f, index=0):
    where = "finding %d (%s)" % (index, f.get("path", "?"))
    errs = []
    for name in ("path", "symbol", "line_text", "class"):
        if not isinstance(f.get(name), str) or not f[name].strip():
            errs.append("%s: `%s` is required" % (where, name))
    if not isinstance(f.get("line"), int) or f["line"] < 1:
        errs.append("%s: `line` must be a positive integer" % where)
    if norm_tag(f.get("tag")) not in TAGS:
        errs.append("%s: `tag` must be one of %s" % (where, ", ".join(TAGS)))
    _one_line(errs, where, "title", f.get("title"), TITLE_MAX)
    _one_line(errs, where, "why", f.get("why"), SENTENCE_MAX)
    _one_line(errs, where, "fix", f.get("fix"), SENTENCE_MAX)
    if f.get("evidence") is not None:
        _one_line(errs, where, "evidence", f["evidence"], SENTENCE_MAX)
    if f.get("suggestion") is not None and "```" in f["suggestion"]:
        errs.append("%s: `suggestion` is the replacement code only, no fence" % where)
    if f.get("below_default") is not None:
        _one_line(errs, where, "below_default", f["below_default"], SENTENCE_MAX)
    reasoned = CLASS_FLOOR.get(f.get("class"))
    if reasoned is not None and norm_tag(f.get("tag")) == "could fix":
        if not reasoned:
            errs.append(
                "%s: class `%s` is always must fix when the PR introduced it"
                % (where, f["class"])
            )
        elif not f.get("below_default"):
            errs.append(
                "%s: class `%s` defaults to must fix; tag it must fix, or give "
                "the rule's downgrade condition in `below_default`"
                % (where, f["class"])
            )
    return errs


def lint_adjudication(doc):
    """The design lens answers the adjudication question on every run."""
    classes = [f.get("class") for f in doc.get("findings", [])]
    if doc.get("lens") != ADJUDICATION_LENS:
        return []
    adj, errs = doc.get("adjudication"), []
    if not isinstance(adj, dict) or not isinstance(adj.get("needed"), bool):
        return [
            '`adjudication` is required: {"needed": true | false, "reason": '
            '"<one sentence>"}'
        ]
    _one_line(errs, "adjudication", "reason", adj.get("reason"), SENTENCE_MAX)
    if not adj["needed"] and ADJUDICATION in classes:
        errs.append(
            "adjudication: `needed` is false but a `%s` finding is listed"
            % ADJUDICATION
        )
    return errs


def lint_doc(doc):
    errs = []
    if not isinstance(doc.get("lens"), str):
        errs.append("`lens` is required")
    if not re.fullmatch(r"[0-9a-f]{40}", str(doc.get("head", ""))):
        errs.append("`head` must be the full 40-character head SHA")
    if doc.get("ci_safety", "Go") not in ("Go", "No-Go"):
        errs.append("`ci_safety` must be Go or No-Go")
    seen = set()
    for i, f in enumerate(doc.get("findings", [])):
        ferrs = lint_finding(f, i)
        errs += ferrs
        if not ferrs:
            key = finding_key(
                doc.get("lens"), f["path"], f["symbol"], f["line_text"], f["class"]
            )
            if key in seen:
                errs.append(
                    "finding %d (%s): same site and class as an earlier "
                    "finding; merge them" % (i, f["path"])
                )
            seen.add(key)
    for key, verdict in doc.get("prior", {}).items():
        if verdict not in ("still_applies", "fixed"):
            errs.append("prior %s: verdict must be still_applies or fixed" % key)
    return errs + lint_adjudication(doc)


def footer(lens, key, skey, reply_kind=None):
    tail = "; reply-kind: %s" % reply_kind if reply_kind else ""
    return "<!-- fprime-agent: %s; finding-key: %s; site-key: %s; v2%s -->" % (
        lens,
        key,
        skey,
        tail,
    )


def comment_body(f, sites=None, maintainers=()):
    """Fixed-field body of a fresh finding (contract section 9)."""
    lines = [
        "[%s] **%s** %s" % (f["label"], f["tag"], f["title"]),
        "Why: " + f["why"],
        "Fix: " + f["fix"],
    ]
    if f.get("evidence"):
        lines.append("Evidence: " + f["evidence"])
    if f.get("follow_up_url"):
        lines.append("Follow-up to: " + f["follow_up_url"])
    if f.get("reintroduced"):
        lines.append("Re-introduced after an earlier fix.")
    if sites:
        lines.append("Sites: " + ", ".join("`%s`" % s for s in sites))
    if f.get("suggestion"):
        lines += ["", "```suggestion", f["suggestion"].rstrip("\n"), "```"]
    ask = (
        ADJUDICATION_ASK
        if f["class"] == ADJUDICATION
        else "low-confidence finding, please confirm."
        if f.get("low_confidence")
        else ""
    )
    if ask and maintainers:
        lines += ["", "cc %s — %s" % (" ".join("@" + m for m in maintainers), ask)]
    lines += ["", footer(f["lens"], f["finding_key"], f["site_key"])]
    return "\n".join(lines)


def reply_body(label, lens, key, skey, kind, text, maintainers=(), ask=""):
    lines = ["[%s] %s" % (label, text)]
    if maintainers and ask:
        lines += ["", "cc %s — %s" % (" ".join("@" + m for m in maintainers), ask)]
    lines += ["", footer(lens, key, skey, kind)]
    return "\n".join(lines)


# --------------------------------------------------------------------------
# Routing
# --------------------------------------------------------------------------


def needs_thread(f):
    return bool(
        f["tag"] == "must fix"
        or f.get("suggestion")
        or f.get("needs_code")
        or f.get("low_confidence")
        or f.get("follow_up_of")
        or f.get("reintroduced")
    )


def route(findings):
    """Give each finding a channel: inline | rollup | note. Nothing is dropped."""
    groups = defaultdict(list)
    for f in findings:
        if not needs_thread(f) and f.get("remedy"):
            groups[(f["path"], f["class"], f["remedy"])].append(f)
    out = []
    for f in findings:
        group = groups.get((f["path"], f["class"], f.get("remedy")), [])
        if needs_thread(f):
            channel = "inline"
        elif len(group) >= ROLLUP_MIN and f in group:
            channel = "rollup"
        else:
            channel = "note"
        out.append(dict(f, channel=channel))
    return out


# --------------------------------------------------------------------------
# GitHub state
# --------------------------------------------------------------------------


def load_threads(raw):
    """Normalize a GraphQL reviewThreads dump (or an already-normal list)."""
    if isinstance(raw, dict):
        raw = raw["data"]["repository"]["pullRequest"]["reviewThreads"]["nodes"]
    threads = []
    for t in raw:
        if "comments" in t and isinstance(t["comments"], dict):
            comments = [
                dict(
                    id=c.get("databaseId"),
                    author=(c.get("author") or {}).get("login", ""),
                    body=c.get("body", ""),
                    url=c.get("url", ""),
                )
                for c in t["comments"]["nodes"]
            ]
            t = dict(
                id=t["id"],
                resolved=t["isResolved"],
                resolved_by=(t.get("resolvedBy") or {}).get("login"),
                path=t.get("path"),
                line=t.get("line") or t.get("originalLine") or 0,
                comments=comments,
            )
        if t.get("comments"):
            threads.append(t)
    return threads


def parse_thread(t):
    """Facts the ledger needs from one thread, or None if it is not ours."""
    first = t["comments"][0]
    foot = FOOTER.search(first["body"])
    head = HEAD.search(first["body"])
    if not foot or foot.group(4) or not head:
        return None
    bot = first["author"]
    kinds = defaultdict(set)
    human_reply = False
    fixed_reply = False
    for c in t["comments"][1:]:
        f = FOOTER.search(c["body"])
        if f and f.group(4):
            kinds[f.group(4)].add(f.group(1))
        elif "reply-kind: duplicate-close" in c["body"]:
            kinds["duplicate-close"].add("review-summary")
        elif "reply-kind: severity-promotion" in c["body"]:
            kinds["severity-promotion"].add("review-summary")
        elif c["author"] == bot or "fprime-agent:" in c["body"]:
            fixed_reply = fixed_reply or "Fixed in" in c["body"]
        else:
            human_reply = True
    return dict(
        thread=t,
        lens=foot.group(1),
        key=foot.group(2),
        site=foot.group(3) or "",
        label=head.group(1),
        tag=norm_tag(head.group(2)),
        title=head.group(3).strip(),
        why=(WHY.search(first["body"]) or [""] * 2)[1],
        cid=first["id"],
        url=first["url"],
        kinds=kinds,
        human_reply=human_reply,
        fixed_reply=fixed_reply,
    )


def index_threads(threads):
    parsed = [p for p in (parse_thread(t) for t in threads) if p]
    return parsed, {p["cid"]: p for p in parsed}


def checksum(state):
    body = {k: v for k, v in state.items() if k != "sum"}
    return hashlib.sha256(
        json.dumps(body, sort_keys=True, separators=(",", ":")).encode()
    ).hexdigest()[:8]


def seal(state):
    state["sum"] = checksum(state)
    return state


def pack(state):
    """A lens state as it is stored in the summary: compressed, to stay under BODY_MAX."""
    raw = json.dumps(state, sort_keys=True, separators=(",", ":")).encode()
    return "z:" + base64.b64encode(zlib.compress(raw, 9)).decode()


def unpack(text):
    if text.startswith("z:"):
        text = zlib.decompress(base64.b64decode(text[2:])).decode()
    return json.loads(text)


def find_summary(reviews):
    """Newest summary review, or None."""
    hits = [r for r in reviews if SUMMARY_MARKER in (r.get("body") or "")]
    return max(hits, key=lambda r: r["id"]) if hits else None


def prior_states(reviews):
    """Lens states and summary state carried by the newest summary review."""
    summary = find_summary(reviews)
    body = summary["body"] if summary else ""
    states = {}
    for m in LENS_STATE.finditer(body):
        state = unpack(m.group(1))
        if isinstance(state.get("records"), list):  # else: an older state shape
            states[state["agent"]] = state
    m = SUMMARY_STATE.search(body)
    return states, (json.loads(m.group(1)) if m else {})


def legacy_state(lens, parsed, reviews):
    """State of a lens on a PR reviewed before lens-state existed."""
    records = []
    for p in parsed:
        t = p["thread"]
        if p["lens"] == lens:
            rec = dict(
                k=short(p["key"]),
                s=short(p["site"]),
                tag=p["tag"],
                ch="inline",
                open=not t["resolved"],
                cid=p["cid"],
            )
            if t["resolved"]:
                rec["closed"] = "fixed" if p["fixed_reply"] else "other"
            else:
                rec.update(title=p["title"], path=t["path"], line=t["line"])
            records.append(rec)
        elif lens in p["kinds"].get("concurrence", ()):
            records.append(
                dict(
                    k="c" + short(p["key"])[1:],
                    s=short(p["site"]),
                    tag=p["tag"],
                    ch="concur",
                    open=not t["resolved"],
                    cid=p["cid"],
                    title=p["title"],
                    path=t["path"],
                    line=t["line"],
                )
            )
    meta = [
        r
        for r in reviews
        if (LEGACY_META.search(r.get("body") or "") or [None, None])[1] == lens
    ]
    if not records and not meta:
        return None
    head, run = "", 1
    if meta:
        newest = max(meta, key=lambda r: r["id"])
        m = re.search(r"<!-- reviewed_head: (\w+) -->", newest["body"])
        head = m.group(1) if m else newest.get("commit_id", "")
        m = re.search(r"<!-- run: (\d+) -->", newest["body"])
        run = int(m.group(1)) if m else 1
    return dict(agent=lens, reviewed_head=head, run=run, records=records)


def adopt_orphans(lens, state, parsed, reviews):
    """Prior state plus own threads it does not know (a run that died mid-way)."""
    legacy = legacy_state(lens, parsed, reviews)
    if not state or not legacy:
        return state or legacy
    known = {r.get("cid") for r in state["records"]} | {
        r["k"] for r in state["records"]
    }
    orphans = [
        r
        for r in legacy["records"]
        if r["ch"] == "inline" and r["cid"] not in known and r["k"] not in known
    ]
    return dict(state, records=state["records"] + orphans)


# --------------------------------------------------------------------------
# Lens plan
# --------------------------------------------------------------------------


def inventory(lens, threads, reviews):
    """What a lens must know before it writes findings on a re-run."""
    parsed, by_cid = index_threads(threads)
    states, _ = prior_states(reviews)
    prior = adopt_orphans(lens, states.get(lens), parsed, reviews)
    own = []
    for rec in (prior or {}).get("records", []):
        if not rec["open"]:
            continue
        p = by_cid.get(rec.get("cid"))
        own.append(
            dict(
                key=rec["k"],
                channel=rec["ch"],
                tag=rec["tag"],
                title=rec.get("title", ""),
                path=rec.get("path", ""),
                line=rec.get("line", 0),
                url=p["url"] if p else "",
                thread_resolved=bool(p and p["thread"]["resolved"]),
                contributor_replied=bool(p and p["human_reply"]),
            )
        )
    others = [
        dict(
            site_key=p["site"],
            comment_id=p["cid"],
            label=p["label"],
            tag=p["tag"],
            title=p["title"],
            why=p["why"],
            path=p["thread"]["path"],
            line=p["thread"]["line"],
            url=p["url"],
        )
        for p in parsed
        if p["lens"] != lens and not p["thread"]["resolved"]
    ]
    return dict(
        lens=lens,
        run=(prior or {}).get("run", 0) + 1,
        last_reviewed_head=(prior or {}).get("reviewed_head", ""),
        own_open=own,
        other_lens_open_threads=others,
    )


def plan_lens(doc, threads, reviews, registry, maintainers=()):
    """Pure decision step: what to post, resolve and record for one lens."""
    errs = lint_doc(doc)
    labels = {r["lens"]: r["label"] for r in registry}
    lens = doc.get("lens")
    if lens not in labels:
        errs.append("`lens` %r is not a reviewer in the agent registry" % lens)
    if errs:
        raise InputError("\n".join(errs))
    label, head = labels[lens], doc["head"]
    parsed, by_cid = index_threads(threads)
    states, _ = prior_states(reviews)
    prior = adopt_orphans(lens, states.get(lens), parsed, reviews) or {}
    zero_commit = bool(prior) and prior.get("reviewed_head") == head
    since = dict.fromkeys(SINCE_KEYS, 0)
    plan = dict(comments=[], resolve=[], unresolve=[], replies=[], held=[])

    current = {}
    for f in doc.get("findings", []):
        f = dict(f, lens=lens, label=label, tag=norm_tag(f["tag"]))
        f["finding_key"] = finding_key(
            lens, f["path"], f["symbol"], f["line_text"], f["class"]
        )
        f["site_key"] = site_key(f["path"], f["symbol"], f["line_text"])
        current[short(f["finding_key"])] = f
    doc_keys = {k: [n for n in f if f.get(n) is not None] for k, f in current.items()}

    verdicts = dict(doc.get("prior", {}))
    records, missing = [], []
    by_key = {}
    for rec in prior.get("records", []):
        rec = dict(rec)
        records.append(rec)
        by_key[rec["k"]] = rec
        if not rec["open"]:
            continue
        verdict = verdicts.get(rec["k"]) or (
            "still_applies" if rec["k"] in current else None
        )
        if verdict is None:
            missing.append(
                "%s (%s:%s %s)"
                % (rec["k"], rec.get("path"), rec.get("line"), rec.get("title"))
            )
            continue
        p = by_cid.get(rec.get("cid"))
        thread = p["thread"] if p else None
        if verdict == "fixed":
            rec.update(open=False, closed="fixed")
            for name in ("title", "path", "line", "fix"):
                rec.pop(name, None)
            since["resolved"] += 1
            continue
        if thread and thread["resolved"]:
            if "duplicate-close" in p["kinds"]:
                rec.update(open=False, closed="duplicate")
            elif thread["resolved_by"] in maintainers:
                rec.update(open=False, closed="maintainer")
                since["resolved"] += 1
            elif rec["ch"] != "concur":
                plan["unresolve"].append(thread["id"])
                since["improperly_resolved"] += 1
                if lens not in p["kinds"].get("improper-resolution", ()):
                    plan["replies"].append(
                        dict(
                            cid=rec["cid"],
                            body=reply_body(
                                label,
                                lens,
                                p["key"],
                                p["site"],
                                "improper-resolution",
                                "**Improperly resolved.** This finding still applies on %s."
                                % head[:10],
                                maintainers,
                                "contributor resolved without addressing; please adjudicate.",
                            ),
                        )
                    )
            continue
        since["still_open"] += 1
        if (
            p
            and p["human_reply"]
            and rec["ch"] != "concur"
            and lens not in p["kinds"].get("disagreement", ())
        ):
            since["disagreements"] += 1
            plan["replies"].append(
                dict(
                    cid=rec["cid"],
                    body=reply_body(
                        label,
                        lens,
                        p["key"],
                        p["site"],
                        "disagreement",
                        "**Disagreement — escalating.** I still flag this on %s after "
                        "re-checking the reply above." % head[:10],
                        maintainers,
                        "needs human adjudication.",
                    ),
                )
            )
    if (
        (doc.get("adjudication") or {}).get("needed")
        and not any(f["class"] == ADJUDICATION for f in current.values())
        and not any(r["open"] and r.get("cls") == ADJUDICATION for r in records)
    ):
        raise InputError(
            "adjudication: `needed` is true but no `%s` finding is listed "
            "or still open" % ADJUDICATION
        )
    if missing:
        raise InputError(
            "`prior` needs a verdict (still_applies | fixed) for every "
            "open finding of this lens:\n" + "\n".join(missing)
        )

    # A thread closes when every record of its lens is fixed; a concurrence another
    # lens still holds is carried on as that lens's note by the summary.
    open_cids = {r.get("cid") for r in records if r["open"]}
    for rec in records:
        p = by_cid.get(rec.get("cid"))
        if (
            rec.get("closed") == "fixed"
            and rec["ch"] in ("inline", "rollup")
            and p
            and not p["thread"]["resolved"]
            and rec["cid"] not in open_cids
            and p["thread"]["id"] not in plan["resolve"]
        ):
            plan["resolve"].append(p["thread"]["id"])

    other_open = defaultdict(list)
    for p in parsed:
        if p["lens"] != lens and not p["thread"]["resolved"]:
            other_open[p["cid"]].append(p)
    same_issue = {
        (r["s"], r["cls"]): r["cid"]
        for s in states.values()
        if s["agent"] != lens
        for r in s.get("records", [])
        if r["open"] and r["ch"] == "inline" and r.get("cls")
    }
    fresh = []
    for key in sorted(current):
        f = current[key]
        old = by_key.get(key)
        if old and (old["open"] or old.get("closed") != "fixed"):
            if old["open"]:  # reported again: follow the code as it moved
                old.update(line=f["line"], title=f["title"])
                if "fix" in old:
                    old["fix"] = f["fix"]
            continue
        if old:
            f["reintroduced"] = True
            records.remove(old)
        if zero_commit and f["tag"] != "must fix":
            since["held_zero_commit"] += 1
            plan["held"].append("%s:%d %s" % (f["path"], f["line"], f["title"]))
            continue
        f.setdefault("concur_with", same_issue.get((short(f["site_key"]), f["class"])))
        target = other_open.get(f.get("concur_with"))
        if (
            f.get("concur_with")
            and not target
            and "concur_with" in doc_keys.get(key, ())
        ):
            raise InputError(
                "finding %s: `concur_with` %r is not an open thread of "
                "another lens" % (f["path"], f["concur_with"])
            )
        if target:
            p = target[0]
            records.append(
                dict(
                    k=key,
                    s=short(f["site_key"]),
                    tag=f["tag"],
                    ch="concur",
                    open=True,
                    cid=p["cid"],
                    cls=f["class"],
                    title=f["title"],
                    path=f["path"],
                    line=f["line"],
                    fix=f["fix"],
                    why=f["why"],
                )
            )
            since["newly_added"] += 1
            if RANK[f["tag"]] < RANK[p["tag"]]:
                plan["replies"].append(
                    dict(
                        cid=p["cid"],
                        body=reply_body(
                            label,
                            lens,
                            f["finding_key"],
                            f["site_key"],
                            "concurrence",
                            "**Concur** — severity from this lens: **%s**. %s"
                            % (f["tag"], f["why"]),
                        ),
                    )
                )
            continue
        if f.get("follow_up_of"):
            prev = by_cid.get((by_key.get(f["follow_up_of"]) or {}).get("cid"))
            f["follow_up_url"] = prev["url"] if prev else ""
            since["incorrect_fix"] += 1
        else:
            since["newly_added"] += 1
        fresh.append(f)

    rollups = defaultdict(list)
    for f in route(fresh):
        rec = dict(
            k=short(f["finding_key"]),
            s=short(f["site_key"]),
            tag=f["tag"],
            ch=f["channel"],
            open=True,
            cls=f["class"],
            title=f["title"],
            path=f["path"],
            line=f["line"],
        )
        if f.get("below_default"):
            rec["below"] = f["below_default"]
        records.append(rec)
        if f["channel"] == "note":
            rec.update(fix=f["fix"], why=f["why"])
        elif f["channel"] == "rollup":
            rollups[(f["path"], f["class"], f["remedy"])].append(f)
        else:
            plan["comments"].append(
                dict(
                    keys=[rec["k"]],
                    finding=f,
                    body=comment_body(f, maintainers=maintainers),
                )
            )
    for group in rollups.values():
        group.sort(key=lambda f: f["line"])
        first = group[0]
        sites = ["%s:%d" % (f["path"], f["line"]) for f in group]
        plan["comments"].append(
            dict(
                keys=[short(f["finding_key"]) for f in group],
                finding=first,
                body=comment_body(first, sites=sites),
            )
        )
    plan["comments"].sort(
        key=lambda c: (c["finding"]["path"], c["finding"]["line"], c["keys"][0])
    )

    state = dict(
        agent=lens,
        reviewed_head=head,
        run=prior.get("run", 0) + 1,
        records=records,
        since=since,
        unexplored=int(doc.get("unexplored_below_must_fix", 0)),
        ledger_rows=int(doc.get("ledger_rows", 0)),
        resolve_failed=[],
    )
    for name in ("ci_safety", "ci_safety_rationale", "surfaces", "adjudication"):
        if doc.get(name) is not None:
            state[name] = doc[name]
    plan["state"] = state
    return plan


# --------------------------------------------------------------------------
# Summary plan
# --------------------------------------------------------------------------


def effective(rec, promoted):
    return "must fix" if rec["k"] in promoted else rec["tag"]


def _plain(text):
    return " ".join(str(text).replace("`", "").replace("*", "").lower().split())


def _rationale(rec, by_cid):
    """Everything the finding itself says: the text a promotion may quote."""
    p = by_cid.get(rec.get("cid"))
    body = p["thread"]["comments"][0]["body"] if p else ""
    return _plain(" ".join([body] + [rec.get(n, "") for n in ("title", "why", "fix")]))


def check_promotions(items, states, by_cid):
    """A promotion names its table row and quotes the finding; nothing else passes."""
    owner = {
        rec["k"]: (state["agent"], rec) for state in states for rec in state["records"]
    }
    errs, out = [], {}
    for item in items:
        where = "promotion %s" % item.get("key")
        lens, rec = owner.get(item.get("key"), (None, None))
        if not rec or not rec["open"] or rec["tag"] != "could fix":
            errs.append("%s: `key` must be an open could-fix finding" % where)
            continue
        if item.get("row") not in PROMOTION_ROWS:
            errs.append(
                "%s: `row` must be one of %s" % (where, ", ".join(PROMOTION_ROWS))
            )
        _one_line(errs, where, "consequence", item.get("consequence"), SENTENCE_MAX)
        quotes = [("evidence", rec)]
        if item.get("row") == CROSS_REVIEWER:
            other_lens, other = owner.get(item.get("with"), (None, None))
            if not other or not other["open"] or other_lens == lens:
                errs.append(
                    "%s: `with` must be an open finding of another reviewer" % where
                )
            else:
                quotes.append(("with_evidence", other))
        for name, source in quotes:
            before = len(errs)
            _one_line(errs, where, name, item.get(name), SENTENCE_MAX)
            text = _rationale(source, by_cid)
            if len(errs) == before and text and _plain(item[name]) not in text:
                errs.append(
                    "%s: `%s` must be quoted word for word from the finding"
                    % (where, name)
                )
        out[item["key"]] = item.get("consequence")
    if errs:
        raise InputError("\n".join(errs))
    return out


def plan_summary(doc, threads, reviews, registry, maintainers=()):
    """Pure decision step for the one summary review."""
    if not re.fullmatch(r"[0-9a-f]{40}", str(doc.get("head", ""))):
        raise InputError("`head` must be the full 40-character head SHA")
    parsed, by_cid = index_threads(threads)
    old_states, old_summary = prior_states(reviews)
    given = {}
    for state in doc.get("lens_states", []):
        if state.get("sum") != checksum(state):
            raise InputError(
                "lens-state of %s is altered or truncated; pass the line "
                "the lens run printed, verbatim" % state.get("agent")
            )
        given[state["agent"]] = state
    statuses = doc.get("statuses", {})
    promoted = dict(old_summary.get("promoted", {}))
    for p in parsed:  # promotions recorded as thread replies by earlier versions
        if "severity-promotion" in p["kinds"]:
            promoted.setdefault(short(p["key"]), "promoted on an earlier run")

    rows, states, resolve, failed_urls = [], [], [], []
    for entry in registry:
        lens = entry["lens"]
        status = statuses.get(lens, "did not run")
        state = given.get(lens) if status == "completed" else None
        if status == "completed" and state is None:
            status = "FAILED: no lens-state reported"
        state = state or old_states.get(lens) or legacy_state(lens, parsed, reviews)
        row = dict(entry, status=status, state=state, open=dict.fromkeys(TAGS, 0))
        rows.append(row)
        if not state:
            continue
        states.append(state)
        failed_urls += state.get("resolve_failed", [])
    fixed_cids = {
        rec["cid"]
        for state in states
        for rec in state["records"]
        if rec.get("closed") == "fixed"
        and rec["ch"] in ("inline", "rollup")
        and rec.get("cid")
    }
    for state in states:
        for rec in state["records"]:
            p = by_cid.get(rec.get("cid"))
            if not (rec["open"] and p):
                continue
            if rec["ch"] == "concur" and rec["cid"] in fixed_cids:
                # The thread's own finding is fixed; this lens's concern goes on as a note.
                rec["ch"] = "note"
                del rec["cid"]
            elif p["thread"]["resolved"]:
                rec["open"] = False
                rec.setdefault("closed", "other")

    # Same site and class from two lenses is one issue: keep the earliest thread.
    owners = defaultdict(list)
    for state in states:
        for rec in state["records"]:
            if (
                rec["open"]
                and rec["ch"] == "inline"
                and rec.get("cls")
                and rec.get("cid")
            ):
                owners[(rec["s"], rec["cls"])].append(rec)
    merges = [
        (g[0], dup)
        for g in (sorted(v, key=lambda r: r["cid"]) for v in owners.values())
        for dup in g[1:]
    ]
    all_recs = {rec["k"]: rec for state in states for rec in state["records"]}
    promoted.update(check_promotions(doc.get("promotions", []), states, by_cid))
    # A promotion lasts while its finding is open and the aggregator still holds it.
    withdrawn = {item["key"] for item in doc.get("non_promotions", [])}
    promoted = {
        k: v
        for k, v in promoted.items()
        if k not in withdrawn and all_recs.get(k, {}).get("open")
    }
    merged = {
        k: v
        for k, v in old_summary.get("merged", {}).items()
        if k in all_recs and v in all_recs
    }
    for item in doc.get("duplicates", []):
        keep, dup = all_recs.get(item["into"]), all_recs.get(item["key"])
        if not (keep and dup and keep is not dup and keep["open"] and dup["open"]):
            raise InputError(
                "duplicate %s -> %s: both must be open findings"
                % (item.get("key"), item.get("into"))
            )
        if dup["ch"] == "note":  # no thread to close: list the two as one issue
            merged[dup["k"]] = keep["k"]
        elif not (keep.get("cid") and dup["ch"] == "inline" and keep["s"] == dup["s"]):
            raise InputError(
                "duplicate %s -> %s: a thread is closed only into an open "
                "thread at the same site" % (item["key"], item["into"])
            )
        else:
            merges.append((keep, dup))
    # A note at a site and class another lens already reported is the same issue.
    first_at = {}
    for state in states:
        for rec in state["records"]:
            if (
                rec["open"]
                and rec["ch"] in ("inline", "note")
                and rec["k"] not in merged
            ):
                first_at.setdefault((rec["s"], rec.get("cls")), (state["agent"], rec))
    for state in states:
        for rec in state["records"]:
            agent, first = first_at.get((rec["s"], rec.get("cls")), (None, None))
            if (
                rec["open"]
                and rec["ch"] == "note"
                and first
                and first is not rec
                and agent != state["agent"]
            ):
                merged.setdefault(rec["k"], first["k"])
    duplicates = 0
    for keep, dup in merges:
        if dup["ch"] != "inline" or dup["cid"] == keep["cid"]:
            continue
        p = by_cid.get(dup["cid"])
        if p and not p["thread"]["resolved"]:
            resolve.append(p["thread"]["id"])
        dup.update(ch="concur", cid=keep["cid"])
        duplicates += 1

    # Sweep: a thread whose every record is fixed is resolved, without a reply.
    on_thread = defaultdict(list)
    for state in states:
        for rec in state["records"]:
            if rec.get("cid"):
                on_thread[rec["cid"]].append(rec)
    for cid, recs in sorted(on_thread.items()):
        p = by_cid.get(cid)
        if (
            p
            and not p["thread"]["resolved"]
            and p["thread"]["id"] not in resolve
            and all(r.get("closed") == "fixed" for r in recs)
        ):
            resolve.append(p["thread"]["id"])

    issues = {}
    for row in rows:
        for rec in (row["state"] or {}).get("records", []):
            if not rec["open"]:
                continue
            tag = effective(rec, promoted)
            row["open"][tag] += 1
            head_rec, seen = rec, set()
            while head_rec["k"] in merged and head_rec["k"] not in seen:
                seen.add(head_rec["k"])
                head_rec = all_recs[merged[head_rec["k"]]]
            ident = head_rec.get("cid") or head_rec["k"]
            p = by_cid.get(rec.get("cid"))
            p = p or by_cid.get(head_rec.get("cid"))
            issue = issues.setdefault(
                ident,
                dict(
                    tag=tag,
                    labels=[],
                    title=head_rec.get("title", ""),
                    path=head_rec.get("path", ""),
                    line=head_rec.get("line", 0),
                    url=p["url"] if p else "",
                    fix=head_rec.get("fix", ""),
                    note=head_rec["ch"] == "note",
                    owner=None,
                    promoted=None,
                    sites=0,
                    why=head_rec.get("why", ""),
                    sug=head_rec.get("sug", ""),
                ),
            )
            issue["sites"] += 1
            if RANK[tag] < RANK[issue["tag"]]:
                issue["tag"] = tag
            if rec["k"] in promoted:
                issue["promoted"] = (rec["tag"], promoted[rec["k"]])
            if rec["ch"] != "concur" and rec is head_rec and issue["owner"] is None:
                issue.update(
                    owner=row["label"],
                    title=rec.get("title", issue["title"]),
                    path=rec.get("path", issue["path"]),
                    line=rec.get("line", issue["line"]),
                )
            elif row["label"] not in issue["labels"]:
                issue["labels"].append(row["label"])
    for issue in issues.values():
        if issue["owner"] is None:
            issue["owner"] = issue["labels"].pop(0)
        issue["labels"] = sorted(set(issue["labels"]) - {issue["owner"]})
    order = {r["label"]: i for i, r in enumerate(rows)}
    ranked = sorted(
        issues.values(),
        key=lambda i: (
            RANK[i["tag"]],
            order[i["owner"]],
            i["path"],
            i["line"],
            i["title"],
        ),
    )

    close = doc.get("recommend_close")
    not_ok = [
        r
        for r in rows
        if not (r["status"] == "completed" or r["status"].startswith("skipped"))
    ]
    must = [i for i in ranked if i["tag"] == "must fix"]
    ci_reasons = []
    for row in rows:
        if not row["ci_safety"]:
            continue
        if row in not_ok:
            ci_reasons.append("%s %s" % (row["label"], row["status"]))
        elif (row["state"] or {}).get("ci_safety", "Go") != "Go":
            ci_reasons.append(
                "%s: %s"
                % (
                    row["label"],
                    row["state"].get(
                        "ci_safety_rationale", "must-fix in CI-safety scope"
                    ),
                )
            )
    ci_reasons += [
        "promoted: " + i["consequence"]
        for i in doc.get("promotions", [])
        if i.get("ci_safety")
    ]
    if close:
        ci_reasons = ["PR recommended for closure"]
    ci_go = not ci_reasons
    merge_go = not (must or not_ok or close)
    event = "APPROVE" if ci_go and merge_go else "REQUEST_CHANGES"

    prior = find_summary(reviews)
    m = re.search(r"<!-- run: (\d+) -->", prior["body"]) if prior else None
    run = int(m.group(1)) + 1 if m else 1
    m = (
        re.search(r"<!-- maintainers_requested: (.*?) -->", prior["body"])
        if prior
        else None
    )
    requested = [
        x.strip()
        for x in (m.group(1) if m else "").split(",")
        if x.strip() and x.strip() != "none"
    ]
    request = []
    if event == "APPROVE" and not requested:
        request = [x for x in maintainers if x != doc.get("author")]

    return dict(
        head=doc["head"],
        run=run,
        event=event,
        ci_go=ci_go,
        merge_go=merge_go,
        ci_reasons=ci_reasons,
        rows=rows,
        issues=ranked,
        must=must,
        resolve=resolve,
        resolve_failed=sorted(set(failed_urls)),
        duplicates=duplicates,
        promoted=promoted,
        merged=merged,
        requested=requested,
        request=request,
        prior=prior,
        doc=doc,
    )


def _details(title, lines):
    return (
        ["<details>", "<summary>%s</summary>" % title, ""]
        + lines
        + ["", "</details>", ""]
    )


def _fenced(text, indent):
    if not text:
        return []
    return [indent + line for line in ["```"] + text.rstrip("\n").split("\n") + ["```"]]


def _where(issue):
    return "`%s:%s`" % (issue["path"], issue["line"]) if issue["path"] else ""


def render_summary(plan):
    """The summary review body: blockers first, everything else collapsed."""
    doc, rows, must = plan["doc"], plan["rows"], plan["must"]
    out = [
        SUMMARY_MARKER,
        "<!-- reviewed_head: %s -->" % plan["head"],
        "<!-- run: %d -->" % plan["run"],
        "<!-- maintainers_requested: %s -->"
        % (", ".join(plan["requested"] + plan["request"]) or "none"),
        "## Automated review summary (run %d)" % plan["run"],
        "",
    ]
    if plan["resolve_failed"]:
        out += [
            "⚠️ **%d fixed thread(s) could not be resolved by the bot** — resolve "
            "by hand: %s"
            % (len(plan["resolve_failed"]), " ".join(plan["resolve_failed"])),
            "",
        ]
    close = doc.get("recommend_close")
    if close:
        out += [
            "### Recommend: Close",
            "**Recommend: Close** — %s" % close["summary"],
            "",
        ]
        out += ["- %s" % i for i in close.get("indicators", [])]
        if close.get("maintainers"):
            out += [
                "",
                "cc %s — please confirm close."
                % " ".join("@" + m for m in close["maintainers"]),
            ]
        out.append("")
    pre = doc.get("precheck") or {}
    if pre.get("verdict") in ("flagged", "error"):
        out += ["### Pre-run prompt-injection alert"]
        if pre["verdict"] == "flagged":
            out += [
                "⚠️ The pre-run scan flagged potential prompt-injection in "
                "PR-authored content; every reviewer was warned."
            ]
            out += ["- %s" % s for s in pre.get("surfaces", [])]
        else:
            out += [
                "⚠️ The pre-run prompt-injection scan did not complete: %s"
                % pre.get("reason", "unknown error")
            ]
        out.append("")

    not_ok = [
        r
        for r in rows
        if not (r["status"] == "completed" or r["status"].startswith("skipped"))
    ]
    if plan["merge_go"]:
        merge = "🟢 **Merge: Go** — no open must-fix"
    else:
        why = ["%d must-fix open" % len(must)] if must else []
        why += ["%d lens(es) failed or did not run" % len(not_ok)] if not_ok else []
        why += ["recommended for closure"] if close else []
        merge = "🔴 **Merge: No-Go** — " + ", ".join(why)
    ci = (
        "🟢 **CI safety: Go**"
        if plan["ci_go"]
        else "🔴 **CI safety: No-Go** — " + "; ".join(plan["ci_reasons"])
    )
    out += [merge + "  ", ci, ""]
    for n, issue in enumerate(must, 1):
        line = "%d. [%s] %s — %s" % (n, issue["owner"], issue["title"], _where(issue))
        if issue["url"]:
            line += " · [thread](%s)" % issue["url"]
        if issue["labels"]:
            line += " · also: " + ", ".join(issue["labels"])
        if issue["promoted"]:
            line += " · promoted from %s: %s" % issue["promoted"]
        out.append(line)
        if not issue["url"]:  # no thread (the file is outside the diff): say it here
            out += [
                "   %s: %s" % (name, issue[key])
                for name, key in (("Why", "why"), ("Fix", "fix"))
                if issue[key]
            ]
            out += _fenced(issue["sug"], "   ")
    if must:
        out.append("")
    for row in not_ok:
        out.append("- **%s** — %s" % (row["label"], row["status"]))
    if not_ok:
        out.append("")

    notes = [i for i in plan["issues"] if i["note"] and i["tag"] != "must fix"]
    if notes:
        lines = []
        for i in notes:
            lines.append(
                "- [%s] **%s** %s — %s — Fix: %s%s"
                % (
                    i["owner"],
                    i["tag"],
                    i["title"],
                    _where(i),
                    i["fix"],
                    " · also: " + ", ".join(i["labels"]) if i["labels"] else "",
                )
            )
            lines += _fenced(i["sug"], "  ")
        out += _details("Notes (%d) — no thread" % len(notes), lines)
    threads = [i for i in plan["issues"] if not i["note"] and i["tag"] != "must fix"]
    if threads:
        out += _details(
            "Other open threads (%d)" % len(threads),
            [
                "- [%s] **%s** %s — %s%s%s"
                % (
                    i["owner"],
                    i["tag"],
                    i["title"],
                    _where(i),
                    " (%d sites)" % i["sites"]
                    if i["sites"] > 1 and not i["labels"]
                    else "",
                    " · [thread](%s)" % i["url"] if i["url"] else "",
                )
                for i in threads
            ],
        )

    table = [
        "| Lens | must fix | could fix | future work | open | raised (all runs) "
        "| resolved | new this run | Verdict |",
        "|---|---:|---:|---:|---:|---:|---:|---:|---|",
    ]
    for row in rows:
        state = row["state"] or {}
        if row["status"].startswith("skipped"):
            verdict = "skipped"
        elif row in not_ok:
            verdict = "ERROR"
        else:
            verdict = "No-Go" if row["open"]["must fix"] else "Go"
        recs = state.get("records", [])
        since = state.get("since", {})
        new = since.get("newly_added", 0) + since.get("incorrect_fix", 0)
        table.append(
            "| %s | %d | %d | %d | %d | %d | %d | %d | %s |"
            % (
                row["label"],
                row["open"]["must fix"],
                row["open"]["could fix"],
                row["open"]["future work"],
                sum(row["open"].values()),
                len(recs),
                sum(1 for r in recs if not r["open"]),
                new if row["status"] == "completed" else 0,
                verdict,
            )
        )
    counts = [sum(1 for i in plan["issues"] if i["tag"] == t) for t in TAGS]
    table += [
        "",
        "Issues open, each counted once: %d must fix, %d could fix, "
        "%d future work. A lens row counts every finding of that lens, so one "
        "issue raised by two lenses appears in both rows." % tuple(counts),
    ]
    extras = []
    for name, text in (
        ("improperly_resolved", "threads re-opened after an improper resolve"),
        ("disagreements", "disagreements escalated to maintainers"),
        ("held_zero_commit", "new minor findings held: no new commits"),
    ):
        total = sum(
            (r["state"] or {}).get("since", {}).get(name, 0)
            for r in rows
            if r["status"] == "completed"
        )
        if total:
            extras.append("%d %s" % (total, text))
    if plan["duplicates"]:
        extras.append("%d duplicate thread(s) consolidated" % plan["duplicates"])
    unexplored = sum((r["state"] or {}).get("unexplored", 0) for r in rows)
    if unexplored:
        extras.append(
            "%d minor candidate site(s) left unexplored under the effort budget"
            % unexplored
        )
    if extras:
        table += ["", "This run: " + "; ".join(extras) + "."]
    for row in rows:
        adj = (row["state"] or {}).get("adjudication")
        if adj:
            table += [
                "",
                "Human design adjudication: %s — %s"
                % ("needed" if adj["needed"] else "not needed", adj["reason"]),
            ]
    out += _details("All findings by lens", table)

    surfaces = next(
        (
            (r["state"] or {}).get("surfaces")
            for r in rows
            if (r["state"] or {}).get("surfaces")
        ),
        None,
    )
    if surfaces:
        out += _details(
            "Supply-chain surfaces",
            ["| Surface | Outstanding |", "|---|---|"]
            + [
                "| %s | %s |" % (k, surfaces[k])
                for k in list(SURFACES) + sorted(set(surfaces) - set(SURFACES))
                if k in surfaces
            ],
        )
    log = ["| Finding | Reviewer tag | Summary tag | Reason |", "|---|---|---|---|"]
    known = {
        rec["k"]: rec for r in rows for rec in (r["state"] or {}).get("records", [])
    }
    for key, why in sorted(plan["promoted"].items()):
        rec = known.get(key, {})
        log.append(
            "| %s | %s | **must fix** | %s |"
            % (rec.get("title", key), rec.get("tag", "?"), why)
        )
    for key, rec in sorted(known.items()):
        if rec["open"] and rec.get("below") and key not in plan["promoted"]:
            log.append(
                "| %s | %s | %s (below the rule's default) | %s |"
                % (rec.get("title", key), rec["tag"], rec["tag"], rec["below"])
            )
    for item in doc.get("non_promotions", []):
        rec = known.get(item["key"], {})
        log.append(
            "| %s | %s | %s (not promoted) | %s |"
            % (
                rec.get("title", item["key"]),
                rec.get("tag", "?"),
                rec.get("tag", "?"),
                item["reason"],
            )
        )
    if len(log) > 2:
        out += _details(
            "Severity reconciliation (%d promoted)" % len(plan["promoted"]), log
        )
    skipped = [r for r in rows if r["status"].startswith("skipped")]
    if skipped:
        out += [
            "Lenses skipped on this PR: %s." % ", ".join(r["label"] for r in skipped),
            "",
        ]
        out += _details(
            "Why they were skipped",
            [
                "- **%s** — %s"
                % (
                    r["label"],
                    r["status"].partition(":")[2].strip() or "no touched surface",
                )
                for r in skipped
            ],
        )
    if doc.get("size_reasons"):
        out += ["Large PR (%s)." % "; ".join(doc["size_reasons"]), ""]
    if plan.get("request_failed"):
        out += [
            "Could not request maintainer review (%s)." % plan["request_failed"],
            "",
        ]
    if doc.get("closing_line"):
        out += ["---", "", doc["closing_line"].splitlines()[0], ""]
    for row in rows:
        if row["state"]:
            out.append("<!-- lens-state: %s -->" % pack(seal(dict(row["state"]))))
    out.append(
        "<!-- summary-state: %s -->"
        % json.dumps(
            {"promoted": plan["promoted"], "merged": plan["merged"]},
            sort_keys=True,
            separators=(",", ":"),
        )
    )
    body = "\n".join(out) + "\n"
    if len(body) > BODY_MAX:
        raise InputError(
            "summary body is %d chars, over the %d limit" % (len(body), BODY_MAX)
        )
    return body


# --------------------------------------------------------------------------
# GitHub I/O
# --------------------------------------------------------------------------

THREADS_QUERY = """
query($owner: String!, $repo: String!, $pr: Int!, $after: String) {
  repository(owner: $owner, name: $repo) { pullRequest(number: $pr) {
    reviewThreads(first: 100, after: $after) {
      pageInfo { hasNextPage endCursor }
      nodes { id isResolved resolvedBy { login } path line originalLine
        comments(first: 100) { nodes { databaseId author { login } body url } } } } } }
}"""


class GitHub:
    """Minimal REST + GraphQL client. Reads `TOKEN`, then `GH_TOKEN`, `GITHUB_TOKEN`."""

    def __init__(self, repo, pr):
        self.owner, self.name = repo.split("/")
        self.pr = int(pr)
        self.token = (
            os.environ.get("TOKEN")
            or os.environ.get("GH_TOKEN")
            or os.environ.get("GITHUB_TOKEN")
        )
        if not self.token:
            raise InputError("no TOKEN in the environment")
        self.api = os.environ.get("GITHUB_API_URL", "https://api.github.com")

    def call(self, method, path, body=None):
        url = (
            path
            if path.startswith("http")
            else "%s/repos/%s/%s%s" % (self.api, self.owner, self.name, path)
        )
        req = urllib.request.Request(
            url,
            method=method,
            data=json.dumps(body).encode() if body is not None else None,
            headers={
                "Authorization": "Bearer " + self.token,
                "Accept": "application/vnd.github+json",
                "X-GitHub-Api-Version": "2022-11-28",
                "Content-Type": "application/json",
            },
        )
        try:
            with urllib.request.urlopen(req, timeout=60) as resp:
                raw = resp.read()
                return (json.loads(raw) if raw else None), resp.headers.get("Link", "")
        except urllib.error.HTTPError as err:
            text = err.read().decode(errors="replace")
            if err.code == 429 or (
                err.code == 403 and "secondary rate limit" in text.lower()
            ):
                raise RateLimited(text) from err
            err.msg = "%s: %s" % (err.msg, text[:500])
            raise

    def get_all(self, path):
        items, url = [], path + ("&" if "?" in path else "?") + "per_page=100"
        while url:
            page, link = self.call("GET", url)
            items += page
            m = re.search(r'<([^>]+)>; rel="next"', link)
            url = m.group(1) if m else None
        return items

    def graphql(self, query, variables):
        data, _ = self.call(
            "POST", self.api + "/graphql", {"query": query, "variables": variables}
        )
        if data.get("errors"):
            raise RuntimeError(json.dumps(data["errors"]))
        return data["data"]

    def threads(self):
        nodes, after = [], None
        while True:
            page = self.graphql(
                THREADS_QUERY,
                dict(owner=self.owner, repo=self.name, pr=self.pr, after=after),
            )
            page = page["repository"]["pullRequest"]["reviewThreads"]
            nodes += page["nodes"]
            if not page["pageInfo"]["hasNextPage"]:
                return load_threads(nodes)
            after = page["pageInfo"]["endCursor"]

    def reviews(self):
        return self.get_all("/pulls/%d/reviews" % self.pr)

    def set_resolved(self, thread_id, resolved):
        name = "resolveReviewThread" if resolved else "unresolveReviewThread"
        try:
            self.graphql(
                "mutation($id: ID!) { %s(input: {threadId: $id}) "
                "{ thread { isResolved } } }" % name,
                {"id": thread_id},
            )
            return True
        except RateLimited:
            raise
        except Exception:  # permission or stale thread: reported, never fatal
            return False

    def post_comments(self, head, comments):
        """One review for all comments; falls back to one each if GitHub rejects it.

        Returns {finding-key prefix: comment id} and the comments GitHub refused.
        Never posts a review without comments.
        """
        if not comments:
            return {}, []
        payload = [self._inline(c) for c in comments]
        posted, refused = [], []
        try:
            review, _ = self.call(
                "POST",
                "/pulls/%d/reviews" % self.pr,
                dict(commit_id=head, event="COMMENT", body="", comments=payload),
            )
            posted = self.get_all(
                "/pulls/%d/reviews/%d/comments" % (self.pr, review["id"])
            )
        except urllib.error.HTTPError as err:
            if err.code != 422:
                raise
            for comment, item in zip(comments, payload):
                try:
                    one, _ = self.call(
                        "POST",
                        "/pulls/%d/comments" % self.pr,
                        dict(item, commit_id=head),
                    )
                    posted.append(one)
                except urllib.error.HTTPError as inner:
                    if inner.code != 422:
                        raise
                    one = self._file_level(head, comment)
                    if one:
                        posted.append(one)
                    else:
                        refused.append(comment)
        ids = {}
        for c in posted:
            foot = FOOTER.search(c["body"])
            if foot:
                ids[short(foot.group(2))] = c["id"]
        return ids, refused

    def _file_level(self, head, comment):
        """A line outside the diff: comment on the file instead, naming the line."""
        f = comment["finding"]
        body = (
            comment["body"]
            .replace("```suggestion", "```", 1)
            .replace(
                "\nWhy: ",
                "\nWhere: line %d (outside the changed lines)\nWhy: " % f["line"],
                1,
            )
        )
        try:
            one, _ = self.call(
                "POST",
                "/pulls/%d/comments" % self.pr,
                dict(path=f["path"], subject_type="file", commit_id=head, body=body),
            )
            return one
        except urllib.error.HTTPError as err:
            if err.code != 422:
                raise
            return None  # the file is not in the diff at all

    @staticmethod
    def _inline(comment):
        f = comment["finding"]
        item = dict(
            path=f["path"],
            line=f["line"],
            side=f.get("side", "RIGHT"),
            body=comment["body"],
        )
        if f.get("start_line") and f["start_line"] < f["line"]:
            item.update(start_line=f["start_line"], start_side=f.get("side", "RIGHT"))
        return item

    def reply(self, comment_id, body):
        self.call(
            "POST",
            "/pulls/%d/comments/%d/replies" % (self.pr, comment_id),
            {"body": body},
        )


def apply_lens(plan, gh, threads):
    """Carry out a lens plan; returns the sealed lens state."""
    state = plan["state"]
    urls = {t["id"]: t["comments"][0]["url"] for t in threads}
    for thread_id in plan["resolve"]:
        if not gh.set_resolved(thread_id, True):
            state["resolve_failed"].append(urls.get(thread_id, thread_id))
    for thread_id in plan["unresolve"]:
        gh.set_resolved(thread_id, False)
    ids, refused = gh.post_comments(state["reviewed_head"], plan["comments"])
    lost = {k for c in refused for k in c["keys"]}
    for rec in state["records"]:
        if rec["k"] in ids:
            rec["cid"] = ids[rec["k"]]
        elif rec["k"] in lost:  # line outside the diff: keep the finding as a note
            f = next(c["finding"] for c in refused if rec["k"] in c["keys"])
            rec.update(ch="note", fix=f["fix"], why=f["why"])
            if f.get("suggestion"):
                rec["sug"] = f["suggestion"][:NOTE_SUGGESTION_MAX]
    for comment in plan["comments"]:  # every site of a rollup shares its thread
        for key in comment["keys"][1:]:
            for rec in state["records"]:
                if rec["k"] == key and comment["keys"][0] in ids:
                    rec["cid"] = ids[comment["keys"][0]]
    for reply in plan["replies"]:
        gh.reply(reply["cid"], reply["body"])
    return seal(state)


def apply_summary(plan, gh, threads):
    """Resolve swept threads, request maintainers once, post or update the summary."""
    urls = {t["id"]: t["comments"][0]["url"] for t in threads}
    failed = set(plan["resolve_failed"])
    for thread_id in plan["resolve"]:
        if not gh.set_resolved(thread_id, True):
            failed.add(urls.get(thread_id, thread_id))
    plan["resolve_failed"] = sorted(failed)
    if plan["request"]:
        try:
            gh.call(
                "POST",
                "/pulls/%d/requested_reviewers" % gh.pr,
                {"reviewers": plan["request"]},
            )
        except urllib.error.HTTPError as err:
            plan["request"], plan["request_failed"] = [], str(err.code)
    body = render_summary(plan)
    prior = plan["prior"]
    live = {"APPROVE": "APPROVED", "REQUEST_CHANGES": "CHANGES_REQUESTED"}[
        plan["event"]
    ]
    if prior and prior.get("state") in (live, "COMMENTED"):
        gh.call("PUT", "/pulls/%d/reviews/%d" % (gh.pr, prior["id"]), {"body": body})
        return prior.get("html_url", "")
    if prior and prior.get("state") in ("APPROVED", "CHANGES_REQUESTED"):
        try:
            gh.call(
                "PUT",
                "/pulls/%d/reviews/%d/dismissals" % (gh.pr, prior["id"]),
                {"message": "Superseded by re-review run %d." % plan["run"]},
            )
        except urllib.error.HTTPError:
            pass
    payload = dict(commit_id=plan["head"], event=plan["event"], body=body)
    try:
        review, _ = gh.call("POST", "/pulls/%d/reviews" % gh.pr, payload)
    except urllib.error.HTTPError as err:
        if err.code != 422:
            raise
        # GitHub refuses APPROVE / REQUEST_CHANGES on the token owner's own PR.
        print(
            "review_post: GitHub refused %s on this PR; summary posted as a comment "
            "review" % plan["event"],
            file=sys.stderr,
        )
        review, _ = gh.call(
            "POST", "/pulls/%d/reviews" % gh.pr, dict(payload, event="COMMENT")
        )
    return review.get("html_url", "")


# --------------------------------------------------------------------------
# Command line
# --------------------------------------------------------------------------


def _read(path):
    try:
        return json.loads(Path(path).read_text(encoding="utf-8"))
    except (OSError, ValueError) as err:
        raise InputError("%s: %s" % (path, err)) from err


def _plan_view(plan):
    return dict(
        post=[c["body"] for c in plan["comments"]],
        resolve=plan["resolve"],
        unresolve=plan["unresolve"],
        replies=plan["replies"],
        held=plan["held"],
        state=plan["state"],
    )


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("command", choices=("inventory", "lint", "lens", "summary"))
    parser.add_argument("--repo")
    parser.add_argument("--pr", type=int)
    parser.add_argument("--lens")
    parser.add_argument("--findings")
    parser.add_argument("--input")
    parser.add_argument(
        "--maintainers", default="", help="comma-separated core-maintainer logins"
    )
    parser.add_argument("--threads", help="thread dump to use instead of GitHub")
    parser.add_argument("--reviews", help="review list to use instead of GitHub")
    parser.add_argument("--registry", default=str(REGISTRY))
    parser.add_argument("--dry-run", action="store_true")
    args = parser.parse_args(argv)
    maintainers = [
        m.strip().lstrip("@") for m in args.maintainers.split(",") if m.strip()
    ]
    try:
        if args.command == "lint":
            errs = lint_doc(_read(args.findings))
            if errs:
                raise InputError("\n".join(errs))
            print("findings are valid")
            return 0
        registry = load_registry(args.registry)
        offline = bool(args.threads)
        gh = None if offline else GitHub(args.repo, args.pr)
        threads = load_threads(_read(args.threads)) if offline else gh.threads()
        reviews = (
            (_read(args.reviews) if args.reviews else []) if offline else gh.reviews()
        )
        dry = args.dry_run or offline
        if args.command == "inventory":
            print(json.dumps(inventory(args.lens, threads, reviews), indent=1))
        elif args.command == "lens":
            plan = plan_lens(
                _read(args.findings), threads, reviews, registry, maintainers
            )
            if dry:
                print(json.dumps(_plan_view(plan), indent=1))
            else:
                state = apply_lens(plan, gh, threads)
                print(
                    "lens-state: "
                    + json.dumps(state, sort_keys=True, separators=(",", ":"))
                )
        else:
            plan = plan_summary(
                _read(args.input), threads, reviews, registry, maintainers
            )
            if dry:
                print(render_summary(plan))
            else:
                print(apply_summary(plan, gh, threads))
        return 0
    except InputError as err:
        print("review_post: invalid input, nothing posted:\n%s" % err, file=sys.stderr)
        return 2
    except RateLimited as err:
        print(
            "review_post: GitHub secondary rate limit, aborting: %s" % err,
            file=sys.stderr,
        )
        return 3
    except urllib.error.HTTPError as err:
        print("review_post: GitHub refused %s: %s" % (err.url, err), file=sys.stderr)
        return 1


if __name__ == "__main__":
    sys.exit(main())
