"""The files a change adds or moves (apps/docs/architecture/modules.md#new-or-moved-code).

A file is new or moved when its path is added and no file of the same name left: a file renamed when its module
moves (D8) or split out of a big one is new code, while a folder that only changes place keeps its files' names and
leaves them as they were.
"""

from __future__ import annotations

import subprocess
from pathlib import Path


def git_lines(root: Path, *args: str) -> list[str]:
    result = subprocess.run(["git", "-C", str(root), "-c", "core.quotePath=false", *args],
                            capture_output=True, text=True, check=True)
    return [line for line in result.stdout.splitlines() if line]


def added_and_deleted(root: Path, since: str | None) -> tuple[list[str], list[str]]:
    """The paths added and deleted since the commit, or in the index when since is None."""
    against = ["--cached"] if since is None else [since]
    added, deleted = [], []
    for line in git_lines(root, "diff", "--no-renames", "--name-status", *against):
        status, path = line.split("\t", 1)
        (added if status == "A" else deleted if status == "D" else []).append(path)
    if since is not None:
        added += git_lines(root, "ls-files", "--others", "--exclude-standard")
    return added, deleted


def new_or_moved(root: Path, since: str | None = None) -> set[str]:
    """The new or moved files since the commit, or among the staged ones when since is None."""
    added, deleted = added_and_deleted(root, since)
    left = {Path(path).name for path in deleted}
    return {path for path in added if Path(path).name not in left and (root / path).is_file()}


def edited(root: Path, since: str | None = None) -> set[str]:
    """The files that stay in place and change since the commit, or among the staged ones when since is None."""
    against = ["--cached"] if since is None else [since]
    paths = git_lines(root, "diff", "--no-renames", "--name-only", "--diff-filter=M", *against)
    return {path for path in paths if (root / path).is_file()}


def new_packages(root: Path, since: str | None, folders: list[str]) -> set[str]:
    """The package folders whose build file is new: a new package, or one that moved."""
    added, _ = added_and_deleted(root, since)
    build_files = ("CMakeLists.txt", "Cargo.toml", "package.json")
    return {folder for folder in folders if any(f"{folder}/{name}" in added for name in build_files)}
