#!/usr/bin/env python3
"""What changed in a pull request since one of its jobs last passed (.github/workflows/ci.yml).

    since_green.py save FILE                                     writes the list of the checkout's files, each with
                                                                 its contents' hash: a passed job keeps it as the
                                                                 artifact ci-green-<job>-<pull request>
    since_green.py changed --repo OWNER/NAME --pr N --job NAME   the files that differ from the newest such list, one
                                                                 per line; exit code 3 when there is none

A push to a pull request then repeats only the jobs, and only the packages' tests, that what it changed can affect.
The lists of forks do not count. apps/docs/contributing.md#workflow explains it.
"""

from __future__ import annotations

import argparse
import io
import json
import subprocess
import sys
import zipfile
from pathlib import Path
from typing import Callable

CI_WORKFLOW = ".github/workflows/ci.yml"
LIST_NAME = "files.txt"
NOTHING_PASSED = 3

Files = dict[str, str]
Api = Callable[[str], bytes]


def gh_api(path: str) -> bytes:
    return subprocess.run(["gh", "api", path], check=True, capture_output=True).stdout


def artifact_name(job: str, pull_request: int) -> str:
    return f"ci-green-{job}-{pull_request}"


def files_of_checkout(root: Path) -> str:
    return subprocess.run(["git", "-C", str(root), "-c", "core.quotePath=false", "ls-tree", "-r",
                           "--format=%(objectname) %(objectmode) %(path)", "HEAD"],
                          check=True, capture_output=True, text=True).stdout


def parse(listing: str) -> Files:
    """Each path with its hash and mode: a file made executable has changed too."""
    files = {}
    for line in listing.splitlines():
        hash_, mode, path = line.split(" ", 2)
        files[path] = f"{hash_} {mode}"
    return files


def differing(before: Files, now: Files) -> list[str]:
    return sorted(path for path in before.keys() | now.keys() if before.get(path) != now.get(path))


def newest_green(api: Api, repo: str, name: str) -> Files | None:
    """The newest list with this name that a run of ci.yml from the repository itself kept."""
    found = json.loads(api(f"repos/{repo}/actions/artifacts?name={name}&per_page=50"))["artifacts"]
    for artifact in sorted(found, key=lambda entry: entry["created_at"], reverse=True):
        source = artifact["workflow_run"]
        if artifact["expired"] or source["head_repository_id"] != source["repository_id"]:
            continue
        if json.loads(api(f"repos/{repo}/actions/runs/{source['id']}")).get("path") != CI_WORKFLOW:
            continue
        with zipfile.ZipFile(io.BytesIO(api(f"repos/{repo}/actions/artifacts/{artifact['id']}/zip"))) as kept:
            return parse(kept.read(LIST_NAME).decode())
    return None


def main(argv: list[str], api: Api = gh_api) -> int:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--root", type=Path, default=Path(__file__).resolve().parents[3])
    commands = parser.add_subparsers(dest="command", required=True)
    commands.add_parser("save").add_argument("file", type=Path)
    changed = commands.add_parser("changed")
    changed.add_argument("--repo", required=True)
    changed.add_argument("--pr", type=int, required=True)
    changed.add_argument("--job", required=True)
    args = parser.parse_args(argv)

    listing = files_of_checkout(args.root)
    if args.command == "save":
        args.file.write_text(listing)
        return 0
    green = newest_green(api, args.repo, artifact_name(args.job, args.pr))
    if green is None:
        return NOTHING_PASSED
    print("\n".join(differing(green, parse(listing))))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
