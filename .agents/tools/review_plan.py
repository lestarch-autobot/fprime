#!/usr/bin/env python3
"""Plan a PR review from the changed-file list alone.

Reads `.github/agents/_shared/agent-registry.yml` and a changed-file
list, and prints which review lenses run, how they pack into sessions,
the fixed reading order (review contract 13f) and the PR size class
(review contract 13g). The review orchestrator runs this once and obeys
the output, so the same file list always yields the same plan.

Input, one changed file per line, on stdin or from `--files PATH`:

    <path>                          or
    <additions>\t<deletions>\t<path>    (`git diff --numstat` layout)

Binary files (`-` counts) count zero lines. Standard library only.
"""

import argparse
import fnmatch
import json
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
REGISTRY = ROOT / ".github" / "agents" / "_shared" / "agent-registry.yml"

FIXED_GROUP_ORDER = ("security", "supply-chain", "system")
SOURCE_SUFFIXES = (".c", ".cc", ".cpp", ".cxx", ".h", ".hpp", ".fpp", ".fppi")
HEADER_SUFFIXES = (".h", ".hpp")
DOC_SUFFIXES = (".md", ".rst", ".txt")
BUILD_SUFFIXES = (".cmake", ".yml", ".yaml", ".toml", ".cfg", ".ini", ".json")
TEST_SEGMENTS = {"test", "tests", "ut"}
NON_COMPONENT_SEGMENTS = {"test", "tests", "docs"}


def _scalar(block, key):
    found = re.search(rf"^\s+{key}:\s*(\S.*)$", block, re.M)
    return found.group(1).strip().strip("\"'") if found else None


def _list(block, key):
    found = re.search(rf"^(\s+){key}:\s*\n((?:\1\s+- .*\n)+)", block, re.M)
    if not found:
        return None
    return [
        item.strip()[2:].strip().strip("\"'")
        for item in found.group(2).splitlines()
    ]


def load_registry(text):
    head, _, body = text.partition("\nagents:\n")
    routing = head.partition("\nrouting:\n")[2]
    large = {
        key: int(_scalar(routing, key))
        for key in (
            "max_files",
            "max_changed_lines",
            "cross_cutting_components",
            "cross_cutting_min_files",
        )
    }
    config = {
        "inert": _list(routing, "inert") or [],
        "affected_roots": _list(routing, "affected_roots") or [],
        "large": large,
    }
    lenses = []
    for block in re.split(r"\n(?=  - name: )", "\n" + body):
        if _scalar(block, "role") != "reviewer":
            continue
        lenses.append(
            {
                "lens": _scalar(block, "short_name"),
                "lens_kind": _scalar(block, "lens_kind"),
                "review_group": _scalar(block, "review_group"),
                "model_tier": _scalar(block, "model_tier") or "high",
                "safety": _scalar(block, "contributes_to_ci_safety") == "true",
                "routes_on": _list(block, "routes_on"),
            }
        )
    return config, lenses


def matches(path, patterns):
    """A pattern with no `/` matches the file name; any other, the path."""
    name = path.rsplit("/", 1)[-1]
    for pattern in patterns:
        if fnmatch.fnmatchcase(path if "/" in pattern else name, pattern):
            return pattern
    return None


def read_files(lines):
    files = []
    for line in lines:
        line = line.rstrip("\n")
        if not line.strip():
            continue
        parts = line.split("\t")
        if len(parts) >= 3:
            counts = [int(n) if n.isdigit() else 0 for n in parts[:2]]
            files.append((parts[-1], sum(counts)))
        else:
            files.append((line.strip(), 0))
    return sorted(set(files))


def file_class(path):
    """Reading-order class, review contract 13f."""
    segments = path.split("/")
    lower = path.lower()
    if lower.endswith((".fpp", ".fppi")):
        return "fpp"
    if lower.endswith(DOC_SUFFIXES) and segments[-1] != "CMakeLists.txt":
        return "docs"
    if TEST_SEGMENTS & set(segments[:-1]):
        return "test"
    if lower.endswith(HEADER_SUFFIXES):
        return "header"
    if lower.endswith((".c", ".cc", ".cpp", ".cxx", ".py", ".sh")):
        return "source"
    if (
        segments[-1] == "CMakeLists.txt"
        or lower.endswith(BUILD_SUFFIXES)
        or segments[0] in (".github", "cmake", "ci")
    ):
        return "build"
    return "other"


CLASS_ORDER = ("fpp", "docs", "header", "source", "test", "build", "other")


def component_of(path, affected_roots):
    """Directory of a changed model or C/C++ file, cut before test/docs.

    Topologies, subtopologies and deployments are *affected* by a
    component change rather than components themselves, so they are
    counted apart and do not make a PR cross-cutting.
    """
    if not path.lower().endswith(SOURCE_SUFFIXES):
        return None, None
    directory = path.split("/")[:-1]
    for index, segment in enumerate(directory):
        if segment in NON_COMPONENT_SEGMENTS:
            directory = directory[:index]
            break
    if not directory:
        return None, None
    name = "/".join(directory)
    if matches(path, affected_roots):
        return None, name
    return name, None


def size_class(files, config):
    limit = config["large"]
    components, affected = set(), set()
    for path, _ in files:
        component, touched = component_of(path, config["affected_roots"])
        if component:
            components.add(component)
        if touched:
            affected.add(touched)
    changed_lines = sum(lines for _, lines in files)
    reasons = []
    if len(files) > limit["max_files"]:
        reasons.append(f"{len(files)} files > {limit['max_files']}")
    if changed_lines > limit["max_changed_lines"]:
        reasons.append(
            f"{changed_lines} changed lines > {limit['max_changed_lines']}"
        )
    if (
        len(components) >= limit["cross_cutting_components"]
        and len(files) > limit["cross_cutting_min_files"]
    ):
        reasons.append(
            f"cross-cutting: {len(components)} components >= "
            f"{limit['cross_cutting_components']} and {len(files)} files > "
            f"{limit['cross_cutting_min_files']}"
        )
    return {
        "size": "large" if reasons else "normal",
        "reasons": reasons,
        "files": len(files),
        "changed_lines": changed_lines,
        "components": sorted(components),
        "affected": sorted(affected),
    }


def plan(files, config, lenses):
    paths = [path for path, _ in files]
    patterns = [p for lens in lenses for p in (lens["routes_on"] or [])]
    unknown = [
        path
        for path in paths
        if not matches(path, patterns) and not matches(path, config["inert"])
    ]
    size = size_class(files, config)
    decisions = []
    for lens in lenses:
        decision = {
            "lens": lens["lens"],
            "review_group": lens["review_group"],
            "model_tier": lens["model_tier"],
            "ledger": "full",
        }
        hit = next(
            (p for p in paths if matches(p, lens["routes_on"] or [])), None
        )
        if lens["safety"] or lens["routes_on"] is None:
            decision.update(status="run", reason="always runs")
        elif hit:
            pattern = matches(hit, lens["routes_on"])
            decision.update(status="run", reason=f"{hit} matches {pattern}")
        elif unknown or not paths:
            why = f"unrecognized file {unknown[0]}" if unknown else "no files"
            decision.update(status="run", reason=why)
        else:
            decision.update(
                status="skipped: no touched surface",
                reason="no changed file matches "
                + " ".join(lens["routes_on"]),
            )
        if size["size"] == "large" and not lens["safety"]:
            decision["ledger"] = "must-fix-capable"
        decisions.append(decision)

    groups = {}
    for lens, decision in zip(lenses, decisions):
        group = lens["review_group"] or lens["lens"]
        groups.setdefault(group, []).append((lens, decision))
    sessions = []
    for group, members in groups.items():
        packable = len(members) <= 2 and all(
            lens["lens_kind"] == "judgement" for lens, _ in members
        )
        buckets = [members] if packable else [[m] for m in members]
        for index, bucket in enumerate(buckets, 1):
            running = [d for _, d in bucket if d["status"] == "run"]
            if not running:
                continue
            label = group if len(buckets) == 1 else f"{group} ({index}/{len(buckets)})"
            tiers = {d["model_tier"] for d in running}
            sessions.append(
                {
                    "session": label,
                    "group": group,
                    "lenses": [d["lens"] for d in running],
                    "model_tier": "high" if "high" in tiers else "standard",
                }
            )
    order = {group: rank for rank, group in enumerate(FIXED_GROUP_ORDER)}
    sessions.sort(key=lambda s: order.get(s["group"], len(order)))
    for session in sessions:
        del session["group"]

    reading = sorted(
        ({"path": p, "class": file_class(p)} for p in paths),
        key=lambda f: (CLASS_ORDER.index(f["class"]), f["path"]),
    )
    return {
        "size": size,
        "lenses": decisions,
        "sessions": sessions,
        "unrecognized_files": unknown,
        "reading_order": reading,
    }


def check(lenses):
    """Registry rules the planner depends on; returns the violations."""
    problems = []
    for lens in lenses:
        name = lens["lens"]
        if lens["model_tier"] not in ("standard", "high"):
            problems.append(f"{name}: model_tier must be standard or high")
        if lens["lens_kind"] not in ("judgement", "checklist"):
            problems.append(f"{name}: lens_kind must be judgement or checklist")
        if lens["safety"] and lens["routes_on"] is not None:
            problems.append(f"{name}: a safety lens must not have routes_on")
        if lens["safety"] and lens["model_tier"] != "high":
            problems.append(f"{name}: a safety lens must be model_tier high")
        if lens["routes_on"] == []:
            problems.append(f"{name}: routes_on must list a pattern")
    if not any(lens["safety"] for lens in lenses):
        problems.append("no reviewer has contributes_to_ci_safety: true")
    return problems


def main():
    parser = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    parser.add_argument("--files", help="changed-file list (default: stdin)")
    parser.add_argument("--registry", default=str(REGISTRY))
    parser.add_argument(
        "--check", action="store_true", help="validate the registry and exit"
    )
    args = parser.parse_args()
    config, lenses = load_registry(Path(args.registry).read_text("utf-8"))
    if args.check:
        problems = check(lenses)
        for problem in problems:
            print(f"agent-registry.yml: {problem}", file=sys.stderr)
        if not problems:
            print(f"{len(lenses)} reviewer entries are plannable.")
        return 1 if problems else 0
    if args.files:
        lines = Path(args.files).read_text("utf-8").splitlines()
    else:
        lines = sys.stdin.read().splitlines()
    json.dump(plan(read_files(lines), config, lenses), sys.stdout, indent=2)
    print()
    return 0


if __name__ == "__main__":
    sys.exit(main())
