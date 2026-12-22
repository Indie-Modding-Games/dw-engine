#!/usr/bin/env python3
"""Fetches the files a release.yml publish job reuses, and deletes the tags of runs that never published.

    release_files.py promoted --platforms "P ..." --dir DIR
    release_files.py launcher --systems "linux windows macos android" --dir DIR [--repo R --tag T]
    release_files.py orphan-tags --before TAG [--keep 50] [--delete]

promoted: the game packages of those computers the merge queue built from this tree (PACKAGES_RUN, PROMOTED, TREE),
into DIR/game-<platform>/, all at once. A computer of PLATFORMS that was not promoted is left to the build.
launcher: the previous release's (PREVIOUS) launcher files of those systems, with their signatures, into
DIR/launcher-<system>/; with --repo and --tag, that release's instead (dw-launcher's, unsigned).
orphan-tags: the version tags below TAG among the last --keep versions that have no release: plan tags a commit before
its builds, and a run that never published leaves its tag. Prints them; --delete deletes them.
Reads GitHub through `gh` (GH_TOKEN, GITHUB_REPOSITORY).
"""

from __future__ import annotations

import argparse
import os
import re
import subprocess
import sys
from collections.abc import Callable
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

# The previous release's launcher files of each system, as `gh release download` patterns.
LAUNCHER_FILES = {
    "linux": ("dwe-launcher*.AppImage*", "dwe-launcher*.deb*"),
    "windows": ("dwe-launcher*-setup.exe*",),
    "macos": ("dwe-launcher*.dmg*", "dwe-launcher*.app.tar.gz*"),
    "android": ("dwe-launcher_*_android-*.apk*",),
}
BUILD_TAG = re.compile(r"^v(?P<series>\d+\.\d+\.\d+-(?:beta|preview|release))\.(?P<n>\d+)$")

Gh = Callable[[list[str]], str]


def gh(args: list[str]) -> str:
    return subprocess.run(["gh", *args], check=True, capture_output=True, text=True).stdout


def promoted(run: Gh, env: dict[str, str], platforms: list[str], folder: Path) -> list[str]:
    wanted = [p for p in env.get("PROMOTED", "").split() if p in platforms]
    repo, packages_run, tree = env["GITHUB_REPOSITORY"], env["PACKAGES_RUN"], env["TREE"]

    def download(platform: str) -> None:
        run(["run", "download", packages_run, "-R", repo, "-n", f"package-{platform}-{tree}",
             "-D", str(folder / f"game-{platform}")])

    with ThreadPoolExecutor(max_workers=4) as pool:
        list(pool.map(download, wanted))
    return wanted


def launcher(run: Gh, repo: str, tag: str, systems: list[str], folder: Path) -> None:
    for system in systems:
        patterns = [arg for pattern in LAUNCHER_FILES[system] for arg in ("-p", pattern)]
        run(["release", "download", tag, "-R", repo, "-D", str(folder / f"launcher-{system}"), *patterns])


def orphan_tags(run: Gh, repo: str, before: str, keep: int) -> list[str]:
    """The tags of before's series, below it and within keep versions of it, without a release."""
    match = BUILD_TAG.match(before)
    if match is None:
        sys.exit(f"release_files: {before} is not a version tag")
    newest = int(match["n"])
    refs = run(["api", f"repos/{repo}/git/matching-refs/tags/v{match['series']}.", "--paginate",
                "--jq", ".[].ref"]).split()
    candidates = []
    for ref in refs:
        tag = ref.removeprefix("refs/tags/")
        found = BUILD_TAG.match(tag)
        if found and found["series"] == match["series"] and newest - keep <= int(found["n"]) < newest:
            candidates.append(tag)
    releases = set(run(["release", "list", "-R", repo, "--limit", str(keep + 100), "--json", "tagName",
                        "--jq", ".[].tagName"]).split())
    return sorted((t for t in candidates if t not in releases), key=lambda t: int(BUILD_TAG.match(t)["n"]))


def main(argv: list[str], run: Gh = gh, env: dict[str, str] | None = None) -> int:
    env = dict(os.environ) if env is None else env
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    commands = parser.add_subparsers(dest="command", required=True)
    promote = commands.add_parser("promoted")
    promote.add_argument("--platforms", required=True)
    promote.add_argument("--dir", type=Path, required=True)
    files = commands.add_parser("launcher")
    files.add_argument("--systems", required=True)
    files.add_argument("--dir", type=Path, required=True)
    files.add_argument("--repo")
    files.add_argument("--tag")
    orphans = commands.add_parser("orphan-tags")
    orphans.add_argument("--before", required=True)
    orphans.add_argument("--keep", type=int, default=50)
    orphans.add_argument("--delete", action="store_true")
    args = parser.parse_args(argv)

    if args.command == "promoted":
        got = promoted(run, env, args.platforms.split(), args.dir)
        print(f"release_files: promoted {', '.join(got) or 'nothing'} from run {env.get('PACKAGES_RUN')}")
        return 0
    if args.command == "launcher":
        systems = args.systems.split()
        unknown = [s for s in systems if s not in LAUNCHER_FILES]
        if unknown:
            parser.error(f"unknown systems: {', '.join(unknown)}")
        if (args.repo is None) != (args.tag is None):
            parser.error("--repo and --tag go together")
        repo, tag = (args.repo, args.tag) if args.repo else (env["GITHUB_REPOSITORY"], env["PREVIOUS"])
        launcher(run, repo, tag, systems, args.dir)
        print(f"release_files: {repo} {tag}'s launcher files of {', '.join(systems)}")
        return 0
    repo = env["GITHUB_REPOSITORY"]
    tags = orphan_tags(run, repo, args.before, args.keep)
    for tag in tags:
        print(f"release_files: {tag} has no release")
        if args.delete:
            run(["api", "-X", "DELETE", f"repos/{repo}/git/refs/tags/{tag}"])
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
