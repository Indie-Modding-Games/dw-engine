#!/usr/bin/env python3
"""Re-runs a failed workflow run whose only failures are jobs GitHub never started (.github/workflows/rerun.yml).

    rerun_unstarted.py --repo OWNER/NAME --run ID [--max-attempts 3] [--delay 300] [--poll 120] [--wait 19800]
                       [--dry-run]

A hosted runner that is never acquired fails its job with the annotation "The job was not acquired by Runner";
release.yml's publish then fails its check that every computer was built. Neither is a fault of the code, so the run
gets "Re-run failed jobs" after a pause, up to --max-attempts attempts in all, waiting for each attempt to end. A run
with any other failure is never re-run. apps/docs/contributing.md#workflow explains it.
"""

from __future__ import annotations

import argparse
import json
import subprocess
import sys
import time

UNSTARTED = "not acquired by Runner"
FAILED = {"failure", "cancelled", "timed_out", "startup_failure"}
# A job that only failed because an unstarted job left it nothing to work on: its job name, and the steps that may
# fail for that reason.
BUILT = {"Check that every computer was built"}
DOWNSTREAM = {"publish": BUILT, "publish-mac": BUILT, "publish-android": BUILT}


def decide(jobs: list[dict], annotations: dict[int, list[str]]) -> tuple[bool, str]:
    """Whether to re-run the attempt these jobs (the API's jobs of one attempt) and their annotations come from."""
    unstarted, real = [], []
    for job in jobs:
        if job.get("conclusion") not in FAILED:
            continue
        name = job.get("name", "")
        failed_steps = {s.get("name") for s in job.get("steps") or [] if s.get("conclusion") in FAILED}
        if any(UNSTARTED in message for message in annotations.get(job["id"], [])):
            unstarted.append(name)
        elif name in DOWNSTREAM and failed_steps and failed_steps <= DOWNSTREAM[name]:
            continue
        else:
            real.append(name)
    if real:
        return False, f"real failures: {', '.join(real)}"
    if not unstarted:
        return False, "no job failed for want of a runner"
    return True, f"never started: {', '.join(unstarted)}"


def api(path: str) -> dict | list:
    out = subprocess.run(["gh", "api", path], check=True, capture_output=True, text=True).stdout
    return json.loads(out)


def attempt_jobs(repo: str, run: int, attempt: int) -> list[dict]:
    jobs, page = [], 1
    while True:
        batch = api(f"repos/{repo}/actions/runs/{run}/attempts/{attempt}/jobs?per_page=100&page={page}")
        jobs += batch["jobs"]
        if len(jobs) >= batch["total_count"] or not batch["jobs"]:
            return jobs
        page += 1


def job_annotations(repo: str, jobs: list[dict]) -> dict[int, list[str]]:
    return {job["id"]: [a.get("message", "") for a in api(f"repos/{repo}/check-runs/{job['id']}/annotations")]
            for job in jobs if job.get("conclusion") in FAILED}


def finished(repo: str, run: int, after: int, poll: int, deadline: float) -> dict | None:
    """The run once an attempt later than `after` has completed, or None at the deadline."""
    while True:
        state = api(f"repos/{repo}/actions/runs/{run}")
        if state["status"] == "completed" and state["run_attempt"] > after:
            return state
        if time.monotonic() > deadline:
            return None
        time.sleep(poll)


def main(argv: list[str]) -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--repo", required=True)
    parser.add_argument("--run", type=int, required=True)
    parser.add_argument("--max-attempts", type=int, default=3)
    parser.add_argument("--delay", type=int, default=300)
    parser.add_argument("--poll", type=int, default=120)
    parser.add_argument("--wait", type=int, default=19800)
    parser.add_argument("--dry-run", action="store_true")
    args = parser.parse_args(argv)
    deadline = time.monotonic() + args.wait

    state = finished(args.repo, args.run, 0, args.poll, deadline)
    while state is not None:
        attempt = state["run_attempt"]
        if state["conclusion"] != "failure":
            print(f"Attempt {attempt} ended {state['conclusion']}: nothing to do")
            return 0
        jobs = attempt_jobs(args.repo, args.run, attempt)
        rerun, reason = decide(jobs, job_annotations(args.repo, jobs))
        print(f"Attempt {attempt}: {reason}")
        if not rerun:
            return 0
        if attempt >= args.max_attempts:
            print(f"Already tried {attempt} times; left for a person")
            return 0
        if args.dry_run:
            print("Would re-run its failed jobs")
            return 0
        time.sleep(args.delay)
        subprocess.run(["gh", "run", "rerun", str(args.run), "--failed", "-R", args.repo], check=True)
        print(f"Re-ran the failed jobs of attempt {attempt}")
        state = finished(args.repo, args.run, attempt, args.poll, deadline)
    print("Stopped waiting for the run")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
