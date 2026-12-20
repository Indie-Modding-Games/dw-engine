#!/usr/bin/env python3
"""The game packages main's merge queue builds (ci.yml) and release.yml promotes (apps/docs/modules/apps/launcher.md).

  source                    the name a package built from HEAD carries (VERSION, bug reports):
                            tree-<12 hex digits of HEAD's tree>
  record --platform P --tarball F [--pr N] [--head SHA] --out source.json
                            writes what a package is: its computer, the tree it was built from,
                            the pull request and its head commit, the file's name, size and SHA-256
  matrix --platform P ...    prints the GitHub Actions matrix of the package jobs of those computers
                            (ci.yml's package, release.yml's game)
  plan --repo R --tree T [--wait S] [--full] [--platform P ...]
                            prints, as GITHUB_OUTPUT lines, which packages of tree T a release promotes
                            and which it builds: run (the ci.yml run they come from, or empty),
                            promoted, build and matrix (every computer built), early and
                            early-matrix (the Linux runners' ones, which publish first), late and
                            late-matrix (the macOS ones, which join the release later), mac (the
                            macOS computers the release ships) and caches; it asks again for up to S
                            seconds while a package is still on its way. --full builds every package.
                            --platform names the computers the release ships (default all)
  verify --folder D --tree T --platform P ...
                            checks that D/game-<P>/ holds one package of T with its source.json,
                            for every P

The merge queue tests a pull request squashed onto main and then moves main to that commit: the
tree, not the commit, says the packages are main's (an older pull request run built from the same
tree counts too). The queue builds the Apple silicon package only when the pull request touches the
macOS build and never the Intel Mac one (ci.yml), so a release promotes the computers the queue built
and builds the others. `plan` reads GitHub's API through
`gh api` (GH_TOKEN).
"""

from __future__ import annotations

import argparse
import hashlib
import json
import subprocess
import sys
import time
from collections.abc import Callable
from pathlib import Path
from typing import NamedTuple

ROOT = Path(__file__).resolve().parents[3]
PLATFORMS = ("linux-x86_64", "windows-x86_64", "darwin-aarch64", "darwin-x86_64")
CI_WORKFLOW = ".github/workflows/ci.yml"
SOURCE_FILE = "source.json"
# Where each computer's package job runs. The Windows package is cross-compiled on Linux and the
# Intel Mac one on Apple silicon (.github/actions/macos-tools). A macOS build with its caches
# evicted compiles every vcpkg port and the whole game: about 95 minutes (timeout, in minutes;
# ci.yml's package job reads it).
JOBS = {
    "linux-x86_64": {"runner": "ubuntu-24.04"},
    "windows-x86_64": {"runner": "ubuntu-24.04"},
    "darwin-aarch64": {"runner": "macos-15", "arch": "arm64", "timeout": 150},
    "darwin-x86_64": {"runner": "macos-15", "arch": "x64", "timeout": 150},
}
# A job GitHub has not finished yet: its package may still come.
UNFINISHED = {"queued", "in_progress", "waiting", "pending", "requested"}


def artifact_name(platform: str, tree: str) -> str:
    return f"package-{platform}-{tree}"


def job_name(platform: str) -> str:
    """ci.yml's package job of a computer (its `name:`)."""
    return f"package ({platform})"


def source_name(tree: str) -> str:
    return f"tree-{tree[:12]}"


def git(*args: str) -> str:
    return subprocess.run(["git", "-C", str(ROOT), *args], check=True, capture_output=True,
                          text=True).stdout.strip()


def head_tree() -> str:
    return git("rev-parse", "HEAD^{tree}")


def sha256(path: Path) -> str:
    digest = hashlib.sha256()
    with path.open("rb") as file:
        for block in iter(lambda: file.read(1 << 20), b""):
            digest.update(block)
    return digest.hexdigest()


def record(platform: str, tarball: Path, tree: str, pr: int | None, head: str) -> dict:
    return {"schema": 1, "platform": platform, "tree": tree, "source": source_name(tree), "pr": pr,
            "head_sha": head, "package": tarball.name, "size": tarball.stat().st_size,
            "sha256": sha256(tarball)}


# gh api <path> as JSON; the tests replace it.
Api = Callable[[str], dict]


def gh_api(path: str) -> dict:
    out = subprocess.run(["gh", "api", path], check=True, capture_output=True, text=True).stdout
    return json.loads(out)


def matrix(platforms) -> dict:
    """The package jobs of these computers, in PLATFORMS' order."""
    return {"include": [{"platform": p, **JOBS[p]} for p in PLATFORMS if p in platforms]}


class Promotion(NamedTuple):
    """The packages of one ci.yml run that a release takes, and the package jobs of that run that
    have not finished yet."""
    run: int
    platforms: tuple[str, ...]
    pending: tuple[str, ...] = ()


def run_problem(api: Api, repo: str, run_id: int) -> str | None:
    """Why a run's packages cannot be promoted, or None: a ci.yml run of main's merge queue, or of a pull
    request from this repository (a fork's run has no say in a release)."""
    run = api(f"repos/{repo}/actions/runs/{run_id}")
    if run.get("path") != CI_WORKFLOW:
        return f"run {run_id} is {run.get('path')}, not {CI_WORKFLOW}"
    if run.get("event") not in ("merge_group", "pull_request"):
        return f"run {run_id} ran on {run.get('event')}, not the merge queue or a pull request"
    if (run.get("head_repository") or {}).get("full_name") != repo:
        return f"run {run_id} is a fork's"
    return None


def runs_with_packages(api: Api, repo: str, tree: str, platforms) -> dict[int, tuple[str, set[str]]]:
    """The runs of this repository with packages of the tree that have not expired: when each
    uploaded its newest and which computers they are."""
    runs: dict[int, tuple[str, set[str]]] = {}
    for platform in platforms:
        found = api(f"repos/{repo}/actions/artifacts?name={artifact_name(platform, tree)}&per_page=100")
        for artifact in found.get("artifacts", []):
            run = artifact.get("workflow_run") or {}
            # A fork's pull request runs in this repository but from the fork's head.
            if artifact.get("expired") or run.get("id") is None \
                    or run.get("head_repository_id") != run.get("repository_id"):
                continue
            created, have = runs.get(run["id"], ("", set()))
            runs[run["id"]] = (max(created, artifact.get("created_at", "")), have | {platform})
    return runs


def promotion(api: Api, repo: str, run_id: int, have: set[str], platforms, log) -> Promotion | None:
    """What a run can promote: its packages whose package job succeeded, and its package jobs
    still running."""
    jobs = api(f"repos/{repo}/actions/runs/{run_id}/jobs?filter=latest&per_page=100").get("jobs", [])
    by_name = {job.get("name"): job for job in jobs}

    def job(platform: str) -> dict:
        return by_name.get(job_name(platform)) or {}

    good = tuple(p for p in platforms if p in have and job(p).get("conclusion") == "success")
    failed = [p for p in platforms if p in have and p not in good]
    if failed:
        log(f"run {run_id}: the package job of {', '.join(failed)} did not succeed")
    pending = tuple(p for p in platforms if p not in good and job(p).get("status") in UNFINISHED)
    return Promotion(run_id, good, pending) if good else None


def find_run(api: Api, repo: str, tree: str, platforms=PLATFORMS, log=print) -> Promotion | None:
    """The run whose packages of the tree promote the most computers (the newest of equals), or
    None. A computer counts only when its package job in that run succeeded; the packages of two
    runs are never mixed."""
    runs = runs_with_packages(api, repo, tree, platforms)
    best = None
    for run_id in sorted(runs, key=lambda r: (runs[r][0], r), reverse=True):
        problem = run_problem(api, repo, run_id)
        if problem is not None:
            log(problem)
            continue
        found = promotion(api, repo, run_id, runs[run_id][1], platforms, log)
        if found is not None and (best is None or len(found.platforms) > len(best.platforms)):
            best = found
    if best is not None and len(best.platforms) < len(platforms):
        missing = [p for p in platforms if p not in best.platforms]
        log(f"run {best.run} has no package of {', '.join(missing)}: built here")
    return best


def find_with_wait(api: Api, repo: str, tree: str, wait: float, every: float = 15,
                   sleep=time.sleep, clock=time.monotonic, log=print, platforms=PLATFORMS) -> Promotion | None:
    """find_run, asked again until `wait` seconds have passed while it finds nothing or a package
    job of the run it found is still running: a package that is still uploading when main's run
    starts is worth a short wait, not a build. A computer the pull request did not build is not
    waited for."""
    deadline = clock() + wait
    while True:
        try:
            found = find_run(api, repo, tree, platforms, log=log)
        except (subprocess.CalledProcessError, ValueError, KeyError, TypeError) as error:
            # GitHub's API failing is no reason to stop a release: it is built instead.
            log(f"cannot ask GitHub ({error})")
            found = None
        if (found is not None and not found.pending) or clock() + every > deadline:
            return found
        waiting = ", ".join(found.pending) if found is not None else "any package"
        log(f"waiting for {waiting} of tree {tree[:12]}; asking again in {every:.0f} s")
        sleep(every)


def on_mac(platform: str) -> bool:
    return JOBS[platform]["runner"].startswith("macos")


def plan_outputs(found: Promotion | None, platforms=PLATFORMS) -> dict[str, str]:
    """What release.yml's plan says about the game packages of the computers it ships (GITHUB_OUTPUT values)."""
    promoted = tuple(p for p in (found.platforms if found is not None else ()) if p in platforms)
    build = [p for p in PLATFORMS if p in platforms and p not in promoted]
    early = [p for p in build if not on_mac(p)]
    late = [p for p in build if on_mac(p)]
    # release-caches brings back the missing vcpkg and xwin caches of the promoted packages built on Linux.
    caches = [p for p in promoted if not on_mac(p)]

    def jobs(names):
        return json.dumps(matrix(names), separators=(",", ":"))

    return {"run": str(found.run) if found is not None and promoted else "", "promoted": " ".join(promoted),
            "build": " ".join(build), "matrix": jobs(build), "early": " ".join(early), "early-matrix": jobs(early),
            "late": " ".join(late), "late-matrix": jobs(late),
            "mac": " ".join(p for p in PLATFORMS if p in platforms and on_mac(p)),
            "caches": json.dumps(caches, separators=(",", ":"))}


def verify(folder: Path, tree: str, platforms) -> list[str]:
    """Why the packages in folder/game-<platform>/ are not the tree's, or [] when they all are."""
    problems = []
    for platform in platforms:
        where = folder / f"game-{platform}"
        tarballs = sorted(where.glob(f"dwe-beta-*-{platform}.tar.xz"))
        if len(tarballs) != 1:
            problems.append(f"{platform}: expected one package in {where}, found {len(tarballs)}")
            continue
        try:
            source = json.loads((where / SOURCE_FILE).read_text(encoding="utf-8"))
        except (OSError, ValueError) as error:
            problems.append(f"{platform}: no readable {SOURCE_FILE} ({error})")
            continue
        tarball = tarballs[0]
        if source.get("platform") != platform:
            problems.append(f"{platform}: {SOURCE_FILE} is {source.get('platform')}'s")
        if source.get("tree") != tree:
            problems.append(f"{platform}: built from tree {source.get('tree')}, not {tree}")
        if source.get("package") != tarball.name:
            problems.append(f"{platform}: {SOURCE_FILE} names {source.get('package')}, not {tarball.name}")
        elif source.get("sha256") != sha256(tarball):
            problems.append(f"{platform}: {tarball.name} is not the file that was built (SHA-256)")
    return problems


def main(argv: list[str]) -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    commands = parser.add_subparsers(dest="command", required=True)
    commands.add_parser("source")
    rec = commands.add_parser("record")
    rec.add_argument("--platform", choices=PLATFORMS, required=True)
    rec.add_argument("--tarball", type=Path, required=True)
    rec.add_argument("--pr", type=int)
    rec.add_argument("--head", default="")
    rec.add_argument("--out", type=Path, required=True)
    jobs = commands.add_parser("matrix")
    jobs.add_argument("--platform", action="append", choices=PLATFORMS, required=True)
    plan = commands.add_parser("plan")
    plan.add_argument("--repo", required=True)
    plan.add_argument("--tree", required=True)
    plan.add_argument("--wait", type=float, default=0)
    plan.add_argument("--full", action="store_true")
    plan.add_argument("--platform", action="append", choices=PLATFORMS)
    check = commands.add_parser("verify")
    check.add_argument("--folder", type=Path, required=True)
    check.add_argument("--tree", required=True)
    check.add_argument("--platform", action="append", choices=PLATFORMS, required=True)
    args = parser.parse_args(argv)

    if args.command == "source":
        print(source_name(head_tree()))
        return 0
    if args.command == "record":
        data = record(args.platform, args.tarball, head_tree(), args.pr, args.head or git("rev-parse", "HEAD"))
        args.out.write_text(json.dumps(data, indent=2) + "\n", encoding="utf-8")
        print(f"packages: {args.tarball.name} is tree {data['tree'][:12]} ({args.platform})")
        return 0
    if args.command == "matrix":
        print(json.dumps(matrix(args.platform), separators=(",", ":")))
        return 0
    if args.command == "plan":
        def log(text: str) -> None:
            print(f"packages: {text}", file=sys.stderr)

        platforms = tuple(p for p in PLATFORMS if p in (args.platform or PLATFORMS))
        found = None if args.full else find_with_wait(gh_api, args.repo, args.tree, args.wait, log=log,
                                                      platforms=platforms)
        for key, value in plan_outputs(found, platforms).items():
            print(f"{key}={value}")
        return 0
    problems = verify(args.folder, args.tree, args.platform)
    if problems:
        print("packages: not the tree's packages:\n  " + "\n  ".join(problems), file=sys.stderr)
        return 1
    print(f"packages: {', '.join(args.platform)} built from tree {args.tree[:12]}")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
