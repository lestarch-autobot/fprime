#!/usr/bin/env python3
"""Unit tests for review_post.py. Run: python3 -m unittest test_review_post -v"""

import copy
import json
import random
import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import review_post as rp  # noqa: E402

HEAD1 = "1" * 40
HEAD2 = "2" * 40
REGISTRY = [dict(lens="security-review", label="Security", ci_safety=True),
            dict(lens="supply-chain-review", label="Supply Chain", ci_safety=True),
            dict(lens="correctness-review", label="Correctness", ci_safety=False)]
MAINTAINERS = ["lead"]


def finding(n=1, **over):
    f = dict(path="Svc/A/A.cpp", line=10 * n, symbol="A::run", line_text="x = %d;" % n,
             **{"class": "unchecked-status"}, tag="could fix", title="Status %d ignored" % n,
             why="A failed write is reported as success.", fix="Check the status.")
    f.update(over)
    return f


def doc(findings, lens="security-review", head=HEAD1, **over):
    return dict(lens=lens, head=head, findings=findings, **over)


class FakeGitHub:
    """Records writes; mimics the GitHub objects the script reads back."""

    def __init__(self, refuse_resolve=False, refuse_lines=(), own_pr=False):
        self.own_pr = own_pr
        self.threads, self.reviews, self.log = [], [], []
        self.refuse_resolve, self.refuse_lines = refuse_resolve, refuse_lines
        self.pr, self.next_id = 1, 100

    def _id(self):
        self.next_id += 1
        return self.next_id

    def set_resolved(self, thread_id, resolved):
        self.log.append(("resolve" if resolved else "unresolve", thread_id))
        if self.refuse_resolve:
            return False
        next(t for t in self.threads if t["id"] == thread_id)["resolved"] = resolved
        return True

    def post_comments(self, head, comments):
        if not comments:
            return {}, []
        self.log.append(("review", len(comments)))
        ids, refused = {}, []
        for c in comments:
            if c["finding"]["line"] in self.refuse_lines:
                refused.append(c)
                continue
            cid = self._id()
            self.threads.append(dict(
                id="T%d" % cid, resolved=False, resolved_by=None, path=c["finding"]["path"],
                line=c["finding"]["line"], comments=[dict(
                    id=cid, author="bot", body=c["body"], url="https://gh/c/%d" % cid)]))
            ids[c["keys"][0]] = cid
        return ids, refused

    def reply(self, comment_id, body):
        self.log.append(("reply", comment_id))
        thread = next(t for t in self.threads if t["comments"][0]["id"] == comment_id)
        thread["comments"].append(dict(id=self._id(), author="bot", body=body, url=""))

    def call(self, method, path, body=None):
        self.log.append((method, path.rsplit("/", 1)[-1]))
        if path.endswith("/reviews"):
            if self.own_pr and body["event"] != "COMMENT":
                raise rp.urllib.error.HTTPError(path, 422, "Unprocessable Entity", {}, None)
            state = {"APPROVE": "APPROVED", "REQUEST_CHANGES": "CHANGES_REQUESTED",
                     "COMMENT": "COMMENTED"}
            review = dict(id=self._id(), body=body["body"], state=state[body["event"]],
                          html_url="https://gh/r")
            self.reviews.append(review)
            return review, ""
        if method == "PUT" and path.endswith("/dismissals"):
            self.reviews[-1]["state"] = "DISMISSED"
        elif method == "PUT":
            self.reviews[-1]["body"] = body["body"]
        return {}, ""

    def lens(self, document):
        plan = rp.plan_lens(document, self.threads, self.reviews, REGISTRY, MAINTAINERS)
        return rp.apply_lens(plan, self, list(self.threads)), plan

    def summary(self, states, head=HEAD1, **over):
        statuses = {r["lens"]: "skipped: no touched surface" for r in REGISTRY}
        statuses.update({s["agent"]: "completed" for s in states})
        statuses.update(over.pop("statuses", {}))
        document = dict(head=head, statuses=statuses, lens_states=states, **over)
        plan = rp.plan_summary(document, self.threads, self.reviews, REGISTRY, MAINTAINERS)
        rp.apply_summary(plan, self, list(self.threads))
        return self.reviews[-1]["body"], plan

    def count(self, kind):
        return sum(1 for entry in self.log if entry[0] == kind)


class Keys(unittest.TestCase):
    def test_keys_ignore_line_number_and_whitespace(self):
        a = rp.finding_key("l", "p", "S::f", "  x  =  1;", "c")
        self.assertEqual(a, rp.finding_key("l", "p", "S::f", "x = 1;", "c"))
        self.assertNotEqual(a, rp.finding_key("l2", "p", "S::f", "x = 1;", "c"))
        self.assertEqual(rp.site_key("p", "S::f", "x = 1;"), rp.site_key("p", "S::f", " x = 1; "))

    def test_legacy_suggestion_tag_reads_as_could_fix(self):
        self.assertEqual(rp.norm_tag("suggestion"), "could fix")
        self.assertEqual(rp.lint_finding(finding(tag="suggestion")), [])

    def test_registry_lists_reviewers_in_order(self):
        registry = rp.load_registry()
        self.assertEqual(registry[0]["lens"], "security-review")
        self.assertTrue(registry[0]["ci_safety"])
        self.assertTrue(all(r["label"] for r in registry))


class Lint(unittest.TestCase):
    def test_long_or_multiline_fields_are_rejected(self):
        self.assertTrue(rp.lint_finding(finding(why="x" * 241)))
        self.assertTrue(rp.lint_finding(finding(fix="a\nb")))
        self.assertTrue(rp.lint_finding(finding(title="t" * 101)))
        self.assertTrue(rp.lint_finding(finding(tag="blocker")))
        self.assertTrue(rp.lint_finding(finding(suggestion="```cpp\nx\n```")))

    def test_invalid_input_posts_nothing(self):
        gh = FakeGitHub()
        with self.assertRaises(rp.InputError):
            gh.lens(doc([finding(why="x" * 300)]))
        with self.assertRaises(rp.InputError):
            gh.lens(doc([finding(), finding()]))
        with self.assertRaises(rp.InputError):
            gh.lens(doc([finding()], lens="unknown-review"))
        self.assertEqual(gh.log, [])


class Layout(unittest.TestCase):
    def test_fixed_field_body(self):
        f = dict(finding(tag="must fix", suggestion="x = 2;", evidence="Seen in A.cpp."),
                 lens="security-review", label="Security", finding_key="k" * 64,
                 site_key="s" * 64)
        self.assertEqual(rp.comment_body(f).splitlines(), [
            "[Security] **must fix** Status 1 ignored",
            "Why: A failed write is reported as success.",
            "Fix: Check the status.",
            "Evidence: Seen in A.cpp.",
            "", "```suggestion", "x = 2;", "```", "",
            "<!-- fprime-agent: security-review; finding-key: %s; site-key: %s; v2 -->"
            % ("k" * 64, "s" * 64)])


class Routing(unittest.TestCase):
    def test_channels(self):
        routed = rp.route([
            finding(1, tag="must fix"), finding(2, suggestion="x;"), finding(3, needs_code=True),
            finding(4), finding(5, remedy="check"), finding(6, remedy="check"),
            finding(7, remedy="check"), finding(8, remedy="other")])
        self.assertEqual([f["channel"] for f in routed],
                         ["inline"] * 3 + ["note"] + ["rollup"] * 3 + ["note"])

    def test_rollup_is_one_comment_and_notes_post_nothing(self):
        gh = FakeGitHub()
        state, plan = gh.lens(doc([finding(n, remedy="check") for n in (1, 2, 3)] + [finding(4)]))
        self.assertEqual(len(plan["comments"]), 1)
        self.assertIn("Sites: `Svc/A/A.cpp:10`, `Svc/A/A.cpp:20`, `Svc/A/A.cpp:30`",
                      plan["comments"][0]["body"])
        self.assertEqual(sorted(r["ch"] for r in state["records"]),
                         ["note", "rollup", "rollup", "rollup"])
        self.assertEqual(len({r["cid"] for r in state["records"] if r["ch"] == "rollup"}), 1)

    def test_line_outside_diff_becomes_a_note(self):
        gh = FakeGitHub(refuse_lines=(10,))
        state, _ = gh.lens(doc([finding(1, tag="must fix")]))
        self.assertEqual(state["records"][0]["ch"], "note")
        body, plan = gh.summary([state])
        self.assertEqual(len(plan["must"]), 1)


    def test_blocker_without_a_thread_is_listed_once_with_its_text(self):
        gh = FakeGitHub(refuse_lines=(10, 20))
        one, _ = gh.lens(doc([finding(1, tag="must fix", suggestion="x = 2;")]))
        two, _ = gh.lens(doc([finding(1, tag="must fix")], lens=REGISTRY[1]["lens"]))
        body, plan = gh.summary([one, two])
        self.assertEqual(len(plan["must"]), 1)
        self.assertIn("1 must-fix open", body)
        self.assertIn("   Why: A failed write is reported as success.", body)
        self.assertIn("   x = 2;", body)
        self.assertIn("also: " + REGISTRY[1]["label"], body)
        other, _ = gh.lens(doc([finding(1, tag="must fix", **{"class": "stale-doc"})],
                               lens=REGISTRY[2]["lens"]))
        _, plan = gh.summary([one, two, other])
        self.assertEqual(len(plan["must"]), 2)  # another class at the site stays apart

    def test_aggregator_merges_notes_at_different_sites_and_it_persists(self):
        gh = FakeGitHub(refuse_lines=(10, 20))
        one, _ = gh.lens(doc([finding(1, tag="must fix")]))
        two, _ = gh.lens(doc([finding(2, tag="must fix")], lens=REGISTRY[1]["lens"]))
        pair = [dict(key=one["records"][0]["k"], into=two["records"][0]["k"])]
        _, plan = gh.summary([one, two], duplicates=pair)
        self.assertEqual(len(plan["must"]), 1)
        self.assertEqual((plan["must"][0]["owner"], plan["must"][0]["line"]), ("Supply Chain", 20))
        _, plan = gh.summary([one, two])
        self.assertEqual(len(plan["must"]), 1)


class Rerun(unittest.TestCase):
    def setUp(self):
        self.gh = FakeGitHub()
        self.state, _ = self.gh.lens(doc([finding(1, tag="must fix"), finding(2, needs_code=True),
                                          finding(3)]))
        self.gh.summary([self.state])
        self.keys = {r["title"]: r["k"] for r in self.state["records"]}
        self.gh.log.clear()

    def prior(self, **verdicts):
        base = {k: "still_applies" for k in self.keys.values()}
        base.update({self.keys["Status %s ignored" % n[1:]]: v for n, v in verdicts.items()})
        return base

    def test_empty_run_never_posts_a_review(self):
        gh = FakeGitHub()
        gh.lens(doc([]))
        self.assertEqual(gh.count("review"), 0)

    def test_every_open_finding_needs_a_verdict(self):
        with self.assertRaises(rp.InputError):
            self.gh.lens(doc([], head=HEAD2))

    def test_fixed_thread_resolves_without_a_reply(self):
        state, _ = self.gh.lens(doc([], head=HEAD2, prior=self.prior(n1="fixed", n3="fixed")))
        self.assertEqual(self.gh.log, [("resolve", "T101")])
        self.assertEqual(state["since"]["resolved"], 2)
        self.assertEqual(state["run"], 2)
        body, plan = self.gh.summary([state], head=HEAD2)
        self.assertTrue(plan["merge_go"])
        self.assertIn("| Security | 0 | 1 | 0 | 1 | 3 | 2 |", body)

    def test_resolve_failure_is_shown_at_the_top(self):
        self.gh.refuse_resolve = True
        state, _ = self.gh.lens(doc([], head=HEAD2, prior=self.prior(n1="fixed")))
        self.assertEqual(self.gh.count("reply"), 0)
        body, _ = self.gh.summary([state], head=HEAD2)
        self.assertIn("1 fixed thread(s) could not be resolved", body.split("Merge")[0])

    def test_zero_commit_holds_new_minor_findings_only(self):
        state, plan = self.gh.lens(doc([finding(8), finding(9, tag="must fix")],
                                       prior=self.prior()))
        self.assertEqual([c["finding"]["title"] for c in plan["comments"]], ["Status 9 ignored"])
        self.assertEqual(state["since"]["held_zero_commit"], 1)
        self.assertEqual(len(state["records"]), 4)

    def test_same_finding_is_never_reposted(self):
        state, plan = self.gh.lens(doc([finding(1, tag="must fix")], head=HEAD2,
                                       prior=self.prior()))
        self.assertEqual(plan["comments"], [])
        self.assertEqual(self.gh.log, [])
        self.assertEqual(state["since"]["still_open"], 3)

    def test_improper_resolution_reopens_and_replies_once(self):
        self.gh.threads[0].update(resolved=True, resolved_by="contributor")
        for _ in range(2):
            state, _ = self.gh.lens(doc([], head=HEAD2, prior=self.prior()))
            self.gh.threads[0].update(resolved=True, resolved_by="contributor")
        self.assertEqual(self.gh.count("unresolve"), 2)
        self.assertEqual(self.gh.count("reply"), 1)
        self.assertIn("cc @lead", self.gh.threads[0]["comments"][1]["body"])

    def test_maintainer_resolution_is_final(self):
        self.gh.threads[0].update(resolved=True, resolved_by="lead")
        state, _ = self.gh.lens(doc([], head=HEAD2, prior=self.prior()))
        self.assertEqual(self.gh.log, [])
        _, plan = self.gh.summary([state], head=HEAD2)
        self.assertTrue(plan["merge_go"])

    def test_contributor_pushback_escalates_once(self):
        self.gh.threads[0]["comments"].append(dict(id=1, author="dev", body="No.", url=""))
        for _ in range(2):
            self.gh.lens(doc([], head=HEAD2, prior=self.prior()))
        self.assertEqual(self.gh.count("reply"), 1)

    def test_reintroduced_finding_gets_a_new_thread(self):
        state, _ = self.gh.lens(doc([], head=HEAD2, prior=self.prior(n1="fixed")))
        self.gh.summary([state], head=HEAD2)
        state, plan = self.gh.lens(doc([finding(1, tag="must fix")], head="3" * 40,
                                       prior=self.prior(n1="fixed")))
        self.assertIn("Re-introduced after an earlier fix.", plan["comments"][0]["body"])
        self.assertEqual(len(state["records"]), 3)

    def test_summary_on_the_bots_own_pr_falls_back_to_a_comment_review(self):
        gh = FakeGitHub(own_pr=True)
        state, _ = gh.lens(doc([]))
        gh.summary([state])
        self.assertEqual([r["state"] for r in gh.reviews], ["COMMENTED"])
        gh.log.clear()
        state, _ = gh.lens(doc([]))
        gh.summary([state])
        self.assertEqual(len(gh.reviews), 1)  # updated in place, not posted again

    def test_threads_of_a_run_that_never_reported_are_not_reposted(self):
        lost, _ = self.gh.lens(doc([finding(5, tag="must fix")], head=HEAD2,
                                   prior=self.prior()))
        self.gh.log.clear()  # `lost` never reaches a summary
        state, plan = self.gh.lens(doc([finding(5, tag="must fix")], head=HEAD2,
                                       prior=self.prior()))
        self.assertEqual(self.gh.log, [])
        self.assertEqual(len(state["records"]), 4)

    def test_legacy_threads_without_lens_state_are_adopted(self):
        gh = FakeGitHub()
        key, site = "a" * 64, "b" * 64
        gh.threads.append(dict(id="T1", resolved=False, resolved_by=None, path="p.cpp", line=4,
                               comments=[dict(id=7, author="bot", url="u", body=(
                                   "[Security] **suggestion** Old shape\n\nprose\n\n"
                                   "<!-- fprime-agent: security-review; finding-key: %s; "
                                   "site-key: %s; v2 -->" % (key, site)))]))
        gh.reviews.append(dict(id=1, commit_id=HEAD1, body=(
            "<!-- fprime-agent: security-review v1 -->\n<!-- run: 4 -->")))
        inv = rp.inventory("security-review", gh.threads, gh.reviews)
        self.assertEqual((inv["run"], inv["last_reviewed_head"]), (5, HEAD1))
        self.assertEqual(inv["own_open"][0]["tag"], "could fix")
        gh.threads[0]["comments"].append(dict(id=8, author="bot", url="", body=(
            "[Summary] **Promoted to must fix** — x.\n\n<!-- fprime-review-summary; "
            "site-key: %s; v2; reply-kind: severity-promotion -->" % site)))
        _, plan = gh.summary([], head=HEAD2, statuses={"security-review": "FAILED: x"})
        self.assertEqual(len(plan["must"]), 1)
        gh.log.clear()
        state, _ = gh.lens(doc([], head=HEAD2, prior={key[:16]: "fixed"}))
        self.assertEqual(gh.log, [("resolve", "T1")])


class Pings(unittest.TestCase):
    def test_design_adjudication_pings_maintainers_in_its_own_words(self):
        f = finding(1, tag="must fix", **{"class": rp.ADJUDICATION})
        _, plan = FakeGitHub().lens(doc([f]))
        body = plan["comments"][0]["body"]
        self.assertIn("— design needs human adjudication", body)
        self.assertIn("cc @" + MAINTAINERS[0], body)
        self.assertNotIn("low-confidence", body)


class CrossLens(unittest.TestCase):
    def setUp(self):
        self.gh = FakeGitHub()
        self.sec, _ = self.gh.lens(doc([finding(1, needs_code=True)]))
        self.cid = self.sec["records"][0]["cid"]
        self.gh.log.clear()

    def test_concurrence_is_silent_and_counted_once(self):
        cor, plan = self.gh.lens(doc([finding(1, concur_with=self.cid)],
                                     lens="correctness-review"))
        self.assertEqual(self.gh.log, [])
        self.assertEqual(cor["records"][0]["ch"], "concur")
        body, plan = self.gh.summary([self.sec, cor])
        self.assertEqual(len(plan["issues"]), 1)
        self.assertEqual(plan["issues"][0]["labels"], ["Correctness"])
        self.assertIn("each counted once: 0 must fix, 1 could fix", body)

    def test_stricter_concurrence_replies_and_blocks_merge(self):
        cor, _ = self.gh.lens(doc([finding(1, tag="must fix", concur_with=self.cid)],
                                  lens="correctness-review"))
        self.assertEqual(self.gh.count("reply"), 1)
        body, plan = self.gh.summary([self.sec, cor])
        self.assertFalse(plan["merge_go"])
        self.assertIn("1. [Security] Status 1 ignored", body)
        self.assertIn("also: Correctness", body)

    def test_unknown_concur_target_is_rejected(self):
        with self.assertRaises(rp.InputError):
            self.gh.lens(doc([finding(1, concur_with=999)], lens="correctness-review"))

    def test_same_site_and_class_threads_are_consolidated_silently(self):
        cor, _ = self.gh.lens(doc([finding(1, needs_code=True)], lens="correctness-review"))
        self.gh.log.clear()
        body, plan = self.gh.summary([self.sec, cor])
        self.assertEqual(plan["duplicates"], 1)
        self.assertEqual(self.gh.count("resolve"), 1)
        self.assertEqual(self.gh.count("reply"), 0)
        self.assertEqual(len(plan["issues"]), 1)
        # next run: the consolidated lens concurs up front instead of re-posting
        self.gh.log.clear()
        cor2, plan = self.gh.lens(doc([finding(1, needs_code=True)], lens="correctness-review",
                                      head=HEAD2))
        self.assertEqual(plan["comments"], [])

    def test_fixed_thread_closes_and_a_remaining_concurrence_goes_on_as_a_note(self):
        cor, _ = self.gh.lens(doc([finding(1, concur_with=self.cid)],
                                  lens="correctness-review"))
        self.gh.summary([self.sec, cor])
        self.gh.log.clear()
        key, cor_key = self.sec["records"][0]["k"], cor["records"][0]["k"]
        sec2, _ = self.gh.lens(doc([], head=HEAD2, prior={key: "fixed"}))
        self.assertEqual(self.gh.count("resolve"), 1)
        cor2, _ = self.gh.lens(doc([], head=HEAD2, lens="correctness-review",
                                   prior={cor_key: "still_applies"}))
        body, plan = self.gh.summary([sec2, cor2], head=HEAD2)
        self.assertEqual([(i["owner"], i["note"]) for i in plan["issues"]],
                         [("Correctness", True)])
        self.assertIn("Fix: Check the status.", body)
        self.assertEqual(self.gh.count("reply"), 0)
        cor3, _ = self.gh.lens(doc([], head=HEAD2, lens="correctness-review",
                                   prior={cor_key: "fixed"}))
        _, plan = self.gh.summary([sec2, cor3], head=HEAD2)
        self.assertEqual(plan["issues"], [])


class Summary(unittest.TestCase):
    def setUp(self):
        self.gh = FakeGitHub()
        self.sec, _ = self.gh.lens(doc([finding(1, tag="must fix"), finding(2)],
                                       ci_safety="Go"))
        self.sup, _ = self.gh.lens(doc([], lens="supply-chain-review", ci_safety="Go",
                                       surfaces={"Dependencies": "clean"}))
        self.cor, _ = self.gh.lens(doc([finding(3, needs_code=True)],
                                       lens="correctness-review"))
        self.states = [self.sec, self.sup, self.cor]

    def test_blockers_first_everything_else_collapsed(self):
        body, plan = self.gh.summary(self.states)
        visible = body.split("<details>")[0]
        self.assertIn("🔴 **Merge: No-Go** — 1 must-fix open", visible)
        self.assertIn("🟢 **CI safety: Go**", visible)
        self.assertIn("1. [Security] Status 1 ignored — `Svc/A/A.cpp:10` · [thread]", visible)
        self.assertNotIn("Status 2 ignored", visible)
        self.assertIn("Notes (1)", body)
        self.assertIn("Other open threads (1)", body)
        self.assertIn("| Dependencies | clean |", body)
        self.assertEqual(plan["event"], "REQUEST_CHANGES")

    def test_output_is_independent_of_input_order(self):
        base = None
        for seed in range(25):
            gh = copy.deepcopy(self.gh)
            rng = random.Random(seed)
            states = copy.deepcopy(self.states)
            rng.shuffle(states)
            rng.shuffle(gh.threads)
            for state in states:
                rng.shuffle(state["records"])
                rp.seal(state)
            body, _ = gh.summary(states)
            body = "\n".join(l for l in body.splitlines() if "lens-state" not in l)
            base = base or body
            self.assertEqual(body, base)

    def test_altered_lens_state_is_rejected(self):
        self.sec["records"][0]["title"] = "Edited in transit"
        with self.assertRaises(rp.InputError):
            self.gh.summary(self.states)

    def test_failed_lens_blocks_and_ci_lens_blocks_ci(self):
        body, plan = self.gh.summary(self.states[1:], statuses={
            "security-review": "FAILED: token missing"})
        self.assertFalse(plan["ci_go"])
        self.assertIn("- **Security** — FAILED: token missing", body)
        self.assertIn("| Security | 1 | 0 | 0 | 1 | 1 | 0 | 0 | ERROR |", body)

    def test_ci_no_go_quotes_the_lens_rationale(self):
        sec, _ = FakeGitHub().lens(doc([], ci_safety="No-Go",
                                       ci_safety_rationale="unpinned action"))
        body, plan = self.gh.summary([sec, self.sup])
        self.assertIn("🔴 **CI safety: No-Go** — Security: unpinned action", body)

    def test_promotion_blocks_merge_without_a_reply_and_persists(self):
        key = self.cor["records"][0]["k"]
        self.gh.summary(self.states, promotions=[
            dict(key=key, consequence="reachable FW_ASSERT from ground")])
        body, plan = self.gh.summary(self.states)
        self.assertEqual(len(plan["must"]), 2)
        self.assertIn("promoted from could fix: reachable FW_ASSERT from ground", body)
        self.assertEqual(self.gh.count("reply"), 0)
        _, plan = self.gh.summary(self.states, non_promotions=[
            dict(key=key, reason="the cited sentence was corrected")])
        self.assertEqual(len(plan["must"]), 1)
        _, plan = self.gh.summary(self.states)
        self.assertEqual(len(plan["must"]), 1)  # the withdrawal persists

    def test_quiet_run_edits_in_place_and_flip_resubmits(self):
        self.gh.summary(self.states)
        self.gh.summary(self.states)
        self.assertEqual(len(self.gh.reviews), 1)
        sec2, _ = self.gh.lens(doc([], head=HEAD2, ci_safety="Go", prior={
            r["k"]: "fixed" if r["tag"] == "must fix" else "still_applies"
            for r in self.sec["records"]}))
        body, plan = self.gh.summary([sec2, self.sup, self.cor], head=HEAD2, author="dev")
        self.assertEqual((plan["event"], plan["ci_reasons"], plan["must"]), ("APPROVE", [], []))
        self.assertEqual(len(self.gh.reviews), 2)
        self.assertEqual(self.gh.reviews[0]["state"], "DISMISSED")
        self.assertIn("<!-- run: 3 -->", body)
        self.assertIn("<!-- maintainers_requested: lead -->", body)
        self.assertIn("🟢 **Merge: Go**", body)
        self.gh.log.clear()
        self.gh.summary([sec2, self.sup, self.cor], head=HEAD2)
        self.assertEqual(self.gh.count("POST"), 0)  # maintainers are requested once per PR

    def test_large_pr_is_stated_only_when_reported(self):
        body, _ = self.gh.summary(self.states, size_reasons=["31 changed files", "2,400 lines"])
        self.assertIn("Large PR (31 changed files; 2,400 lines).", body)
        body, _ = self.gh.summary(self.states)
        self.assertNotIn("Large PR", body)

    def test_state_round_trips_through_the_summary_body(self):
        body, _ = self.gh.summary(self.states)
        states, _ = rp.prior_states(self.gh.reviews)
        self.assertEqual(states["security-review"], self.sec)
        self.assertEqual(json.loads(json.dumps(self.sec))["sum"], rp.checksum(self.sec))


if __name__ == "__main__":
    unittest.main()
