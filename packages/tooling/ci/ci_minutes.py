#!/usr/bin/env python3
"""How long the CI and release workflows take, from GitHub's run history (apps/docs/contributing.md#workflow).

    ci_minutes.py [--repo OWNER/NAME] [--workflow ci.yml ...] [--since YYYY-MM-DD] [--until YYYY-MM-DD]
                  [--limit 200] [--event pull_request ...] [--json]

For each workflow, over the runs created in [since, until): the runs by conclusion; for the successful ones the wall
minutes (the first job's start to the last job's end, p50 and p90; a re-run attempt's jobs stretch it), the minutes
to the end of the publish job, which job ended last (the critical path) and how
often, each job's minutes (p50, p90, max) and the runner minutes per run (the sum of its jobs, by runner kind).
Only the newest attempt of a run counts. Reads GitHub through `gh` (GH_TOKEN or gh's login).
"""

from __future__ import annotations

import argparse
import json
import math
import re
import subprocess
import sys
from collections import Counter, defaultdict
from collections.abc import Callable
from datetime import datetime, timezone

Api = Callable[[list[str]], object]
# A matrix job's name without its matrix values: "game (linux-x86_64, ubuntu-24.04)" -> "game (linux-x86_64)".
MATRIX_TAIL = re.compile(r",\s*(ubuntu|macos|windows)[^)]*\)$")


def gh(args: list[str]) -> object:
    out = subprocess.run(["gh", *args], check=True, capture_output=True, text=True).stdout
    return json.loads(out) if out.strip() else None


def when(text: str | None) -> datetime | None:
    if not text:
        return None
    return datetime.strptime(text, "%Y-%m-%dT%H:%M:%SZ").replace(tzinfo=timezone.utc)


def minutes(start: str | None, end: str | None) -> float | None:
    a, b = when(start), when(end)
    if a is None or b is None or b < a:
        return None
    return (b - a).total_seconds() / 60


def percentile(values: list[float], fraction: float) -> float:
    """The nearest-rank percentile; 0 for no values."""
    if not values:
        return 0.0
    ordered = sorted(values)
    rank = max(1, min(len(ordered), math.ceil(fraction * len(ordered))))
    return ordered[rank - 1]


def job_label(name: str) -> str:
    return MATRIX_TAIL.sub(")", name)


def runner_kind(job: dict) -> str:
    labels = " ".join(job.get("labels") or []).lower()
    for kind in ("macos", "windows"):
        if kind in labels:
            return kind
    return "linux"


def run_summary(jobs: list[dict]) -> dict | None:
    """Wall minutes, the job that ended last and the runner minutes of one run's jobs (None: no job ran)."""
    ran = [j for j in jobs if j.get("started_at") and j.get("completed_at") and j.get("conclusion") != "skipped"]
    timed = [(j, minutes(j["started_at"], j["completed_at"])) for j in ran]
    timed = [(j, m) for j, m in timed if m is not None]
    if not timed:
        return None
    first = min(when(j["started_at"]) for j, _ in timed)
    last_job = max(timed, key=lambda item: when(item[0]["completed_at"]))[0]
    wall = (when(last_job["completed_at"]) - first).total_seconds() / 60
    runner = Counter()
    per_job = {}
    for job, length in timed:
        runner[runner_kind(job)] += length
        per_job[job_label(job["name"])] = per_job.get(job_label(job["name"]), 0.0) + length
    ends = {job_label(j["name"]): (when(j["completed_at"]) - first).total_seconds() / 60 for j, _ in timed}
    return {"wall": wall, "last": job_label(last_job["name"]), "runner": dict(runner), "jobs": per_job, "ends": ends}


def workflow_report(api: Api, repo: str, workflow: str, since: str, until: str, limit: int,
                    events: list[str]) -> dict:
    runs = api(["run", "list", "-R", repo, "-w", workflow, "-L", str(limit), "--json",
                "databaseId,conclusion,status,createdAt,event,attempt"]) or []
    runs = [r for r in runs if since <= r["createdAt"][:10] < until and (not events or r["event"] in events)]
    conclusions = Counter((r.get("conclusion") or r.get("status") or "unknown") for r in runs)
    summaries = []
    for r in runs:
        if r.get("conclusion") != "success":
            continue
        data = api(["api", f"repos/{repo}/actions/runs/{r['databaseId']}/jobs?filter=latest&per_page=100"]) or {}
        summary = run_summary(data.get("jobs", []))
        if summary is not None:
            summary["id"] = r["databaseId"]
            summaries.append(summary)
    return {"workflow": workflow, "runs": len(runs), "conclusions": dict(conclusions), "success": summaries,
            "milestones": ["publish"]}


def describe(report: dict) -> list[str]:
    lines = [f"== {report['workflow']}: {report['runs']} runs ("
             + ", ".join(f"{k} {v}" for k, v in sorted(report["conclusions"].items())) + ")"]
    ok = report["success"]
    if not ok:
        return lines + ["   no successful run with jobs"]
    walls = [s["wall"] for s in ok]
    lines.append(f"   wall minutes of {len(ok)} successful runs: p50 {percentile(walls, .5):.1f}, "
                 f"p90 {percentile(walls, .9):.1f}, max {max(walls):.1f}")
    for milestone in report.get("milestones", []):
        ends = [s["ends"][milestone] for s in ok if milestone in s["ends"]]
        if ends:
            lines.append(f"   minutes to the end of {milestone}: p50 {percentile(ends, .5):.1f}, p90 {percentile(ends, .9):.1f}")
    last = Counter(s["last"] for s in ok)
    lines.append("   ended last (critical path): " + ", ".join(f"{name} {n}x" for name, n in last.most_common(5)))
    kinds = sorted({k for s in ok for k in s["runner"]})
    for kind in kinds:
        values = [s["runner"].get(kind, 0.0) for s in ok]
        lines.append(f"   {kind} runner minutes per run: p50 {percentile(values, .5):.1f}, "
                     f"p90 {percentile(values, .9):.1f}, total {sum(values):.0f}")
    per_job: dict[str, list[float]] = defaultdict(list)
    for s in ok:
        for name, length in s["jobs"].items():
            per_job[name].append(length)
    lines.append("   per job (runs, p50, p90, max minutes):")
    for name, values in sorted(per_job.items(), key=lambda item: -percentile(item[1], .5)):
        lines.append(f"     {name:<48} {len(values):>3}  {percentile(values, .5):6.1f} {percentile(values, .9):6.1f} "
                     f"{max(values):6.1f}")
    return lines


def main(argv: list[str], api: Api = gh) -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--repo", default="Indie-Modding-Games/dw-engine")
    parser.add_argument("--workflow", action="append")
    parser.add_argument("--since", default="1970-01-01")
    parser.add_argument("--until", default="9999-12-31")
    parser.add_argument("--limit", type=int, default=200)
    parser.add_argument("--event", action="append", default=[])
    parser.add_argument("--json", action="store_true")
    args = parser.parse_args(argv)
    reports = [workflow_report(api, args.repo, w, args.since, args.until, args.limit, args.event)
               for w in args.workflow or ["ci.yml", "release.yml"]]
    if args.json:
        print(json.dumps(reports, indent=1))
        return 0
    print(f"{args.repo}, runs created {args.since} .. {args.until} (exclusive)")
    for report in reports:
        print("\n".join(describe(report)))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
