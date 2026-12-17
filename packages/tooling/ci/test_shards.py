#!/usr/bin/env python3
"""Splits the ctest entries of one build into parts that CI runs on separate machines (.github/workflows/ci.yml).

    test_shards.py plan --listing tests.json --parts N --out DIR [--timings FILE] [--smoke SUITE ...]
                        [--exclude NAME ...]
    test_shards.py check --listing tests.json --dir DIR [--smoke SUITE ...] [--exclude NAME ...]
    test_shards.py timings [--into FILE] [--junit FILE ...] [--ctest-log FILE ...] > new.json

plan: reads `ctest --show-only=json-v1` (the entries the build selected) and writes DIR/part-<n>.txt, the names of
each part's entries one per line (ctest --tests-from-file), and DIR/plan.json. The entries are dealt longest first to
the part with the least time so far, by the seconds the timings file measured on a CI runner; an entry it does not know
takes the median. --smoke SUITE runs only the first slice of a suite split in slices (<suite>.1, with <suite>.shards
and its other entries) instead of all of them. --exclude leaves an entry out (one CI runs in a step of its own).
check: every selected entry is in exactly one part.
timings: the seconds each entry took, from ctest's JUnit files or its printed log, over the timings file given;
print the merged file. CI keeps every part's JUnit file; apps/docs/contributing.md#workflow says how to refresh it.
"""

from __future__ import annotations

import argparse
import json
import re
import statistics
import sys
import xml.etree.ElementTree as ElementTree
from pathlib import Path

TIMINGS = Path(__file__).with_name("test_timings.json")
SLICE = re.compile(r"^(?P<suite>.+)\.(?P<index>\d+)$")
CTEST_LINE = re.compile(r"Test +#\d+: (?P<name>.+?) \.+\s*\**[\w ]+?\s+(?P<seconds>[\d.]+) sec")
# The disc's cases pass at once without the player's disc, so they are left to the median.
UNTIMED = "the user's disc"
DEFAULT_SECONDS = 30.0


def listed(listing: dict) -> list[str]:
    return [test["name"] for test in listing.get("tests", [])]


def selected(names: list[str], smoke: set[str], exclude: set[str]) -> list[str]:
    """The entries to run: all but the excluded ones and, for a smoke suite, its slices after the first."""
    keep = []
    for name in names:
        match = SLICE.match(name)
        if name in exclude or (match and match["suite"] in smoke and match["index"] != "1"):
            continue
        keep.append(name)
    return keep


def estimate(names: list[str], timings: dict[str, float]) -> dict[str, float]:
    known = [timings[n] for n in names if n in timings]
    fallback = statistics.median(known) if known else DEFAULT_SECONDS
    return {n: float(timings.get(n, fallback)) for n in names}


def partition(seconds: dict[str, float], parts: int) -> list[list[str]]:
    """Longest first, each to the part with the least time; ties go to the lower part. Deterministic."""
    loads = [0.0] * parts
    chosen: list[list[str]] = [[] for _ in range(parts)]
    for name in sorted(seconds, key=lambda n: (-seconds[n], n)):
        part = min(range(parts), key=lambda p: (loads[p], p))
        chosen[part].append(name)
        loads[part] += seconds[name]
    return chosen


def load_timings(path: Path) -> dict[str, float]:
    if not path.is_file():
        return {}
    return {k: float(v) for k, v in json.loads(path.read_text(encoding="utf-8")).get("tests", {}).items()}


def plan(listing: dict, parts: int, out: Path, timings: dict[str, float], smoke: set[str],
         exclude: set[str]) -> list[dict]:
    seconds = estimate(selected(listed(listing), smoke, exclude), timings)
    chosen = partition(seconds, parts)
    out.mkdir(parents=True, exist_ok=True)
    summary = []
    for index, names in enumerate(chosen, start=1):
        (out / f"part-{index}.txt").write_text("".join(f"{n}\n" for n in names), encoding="utf-8")
        summary.append({"part": index, "tests": len(names), "seconds": round(sum(seconds[n] for n in names), 1),
                        "longest": max((seconds[n] for n in names), default=0.0)})
    (out / "plan.json").write_text(json.dumps(summary, indent=1) + "\n", encoding="utf-8")
    return summary


def check(listing: dict, folder: Path, smoke: set[str], exclude: set[str]) -> list[str]:
    wanted = selected(listed(listing), smoke, exclude)
    seen: dict[str, int] = {}
    for part in sorted(folder.glob("part-*.txt")):
        for name in part.read_text(encoding="utf-8").splitlines():
            seen[name] = seen.get(name, 0) + 1
    problems = [f"{n}: in {seen.get(n, 0)} parts" for n in wanted if seen.get(n, 0) != 1]
    problems += [f"{n}: not selected" for n in seen if n not in set(wanted)]
    return problems


def measured(junit: list[Path], logs: list[Path]) -> dict[str, float]:
    found: dict[str, float] = {}
    for path in junit:
        for case in ElementTree.parse(path).getroot().iter("testcase"):
            if case.get("name") and case.get("time") and UNTIMED not in case.get("name"):
                found[case.get("name")] = float(case.get("time"))
    for path in logs:
        for match in CTEST_LINE.finditer(path.read_text(encoding="utf-8", errors="replace")):
            if UNTIMED not in match["name"]:
                found[match["name"].strip()] = float(match["seconds"])
    return found


def main(argv: list[str]) -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    commands = parser.add_subparsers(dest="command", required=True)
    for name in ("plan", "check"):
        command = commands.add_parser(name)
        command.add_argument("--listing", type=Path, required=True)
        command.add_argument("--smoke", action="append", default=[])
        command.add_argument("--exclude", action="append", default=[])
        if name == "plan":
            command.add_argument("--parts", type=int, required=True)
            command.add_argument("--out", type=Path, required=True)
            command.add_argument("--timings", type=Path, default=TIMINGS)
        else:
            command.add_argument("--dir", type=Path, required=True)
    merge = commands.add_parser("timings")
    merge.add_argument("--into", type=Path, default=TIMINGS)
    merge.add_argument("--junit", type=Path, action="append", default=[])
    merge.add_argument("--ctest-log", type=Path, action="append", default=[])
    args = parser.parse_args(argv)

    if args.command == "timings":
        tests = load_timings(args.into) | measured(args.junit, args.ctest_log)
        data = {"runner": "ubuntu-24.04, 4 cores, ctest -j4, preset ci",
                "tests": {k: round(v, 1) for k, v in sorted(tests.items())}}
        print(json.dumps(data, indent=1))
        return 0
    listing = json.loads(args.listing.read_text(encoding="utf-8"))
    smoke, exclude = set(args.smoke), set(args.exclude)
    if args.command == "check":
        problems = check(listing, args.dir, smoke, exclude)
        for problem in problems:
            print(f"test_shards: {problem}", file=sys.stderr)
        return 1 if problems else 0
    summary = plan(listing, args.parts, args.out, load_timings(args.timings), smoke, exclude)
    for part in summary:
        print(f"test_shards: part {part['part']}: {part['tests']} entries, ~{part['seconds'] / 60:.1f} min serial, "
              f"longest {part['longest'] / 60:.1f} min")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
