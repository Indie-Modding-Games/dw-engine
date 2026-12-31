#!/usr/bin/env python3
"""Adds computers to a published release (release.yml's publish-mac, intel-mac.yml).

    release_join.py fetch --tag T --dir D --released FILE
    release_join.py upload --tag T --dir D

A release is published with Linux and Windows; the others join it when they are built. fetch puts the release's
game-manifest.json and latest.json in D (and a copy of each in D/.fetched/) and the names of its files in FILE, so
package_release.sh and release_manifest.py add the new computers to them. upload sends every other file of D first
(again when a re-run sends it again), then latest.json when it changed, then game-manifest.json: a launcher only
takes a computer once the manifest names it, and by then its files are there. A manifest is replaced by uploading it
under a temporary name, deleting the old one and renaming the new one, so a failed upload leaves the old one, and a
launcher that asks in between finds no manifest and keeps to an older release (dw-launcher's releases.rs). GitHub may
answer a call it did carry out with an error, so each step looks at the release again before it gives up.
Reads GitHub through `gh` (GH_TOKEN, GITHUB_REPOSITORY).
"""

from __future__ import annotations

import argparse
import json
import os
import shutil
import subprocess
import sys
import tempfile
import time
from collections.abc import Callable
from pathlib import Path

GAME_MANIFEST = "game-manifest.json"
LAUNCHER_MANIFEST = "latest.json"
MANIFESTS = (LAUNCHER_MANIFEST, GAME_MANIFEST)
FETCHED = ".fetched"
NEXT = ".next"
TRIES = 5
WAIT_SECONDS = 10

Gh = Callable[[list[str]], str]


def gh(args: list[str]) -> str:
    return subprocess.run(["gh", *args], check=True, capture_output=True, text=True).stdout


def assets(run: Gh, repo: str, tag: str) -> dict[str, str]:
    """The release's files: name -> API URL."""
    release = json.loads(run(["api", f"repos/{repo}/releases/tags/{tag}"]))
    return {a["name"]: a["url"] for a in release.get("assets", [])}


def fetch(run: Gh, repo: str, tag: str, folder: Path, released: Path) -> list[str]:
    folder.mkdir(parents=True, exist_ok=True)
    (folder / FETCHED).mkdir(exist_ok=True)
    names = sorted(assets(run, repo, tag))
    missing = [m for m in MANIFESTS if m not in names]
    if missing:
        sys.exit(f"release_join: {tag} has no {', '.join(missing)}")
    run(["release", "download", tag, "-R", repo, "-D", str(folder), "--clobber",
         *(arg for m in MANIFESTS for arg in ("-p", m))])
    for name in MANIFESTS:
        shutil.copy2(folder / name, folder / FETCHED / name)
    released.write_text("".join(f"{n}\n" for n in names), encoding="utf-8")
    return names


def change(run: Gh, repo: str, tag: str, name: str, call: list[str]) -> None:
    """Runs a call that takes the name away from the release's files, until the release says so."""
    for left in reversed(range(TRIES)):
        url = assets(run, repo, tag).get(name)
        if url is None:
            return
        try:
            run(["api", "-X", call[0], url, *call[1:]])
            return
        except subprocess.CalledProcessError as error:
            print(f"release_join: {call[0]} {name}: {(error.stderr or '').strip()}", file=sys.stderr)
            if not left:
                raise
            time.sleep(WAIT_SECONDS)


def replace(run: Gh, repo: str, tag: str, path: Path) -> None:
    """Uploads path as the release's file of that name with no moment where the release has a half-written one."""
    name = path.name
    temporary = name + NEXT
    change(run, repo, tag, temporary, ["DELETE"])
    with tempfile.TemporaryDirectory() as work:
        shutil.copy2(path, Path(work) / temporary)
        run(["release", "upload", tag, "-R", repo, str(Path(work) / temporary)])
    change(run, repo, tag, name, ["DELETE"])
    change(run, repo, tag, temporary, ["PATCH", "-f", f"name={name}"])


def upload(run: Gh, repo: str, tag: str, folder: Path) -> list[str]:
    """Sends the new files, then the manifests that changed, the game manifest last. Returns what it sent."""
    files = sorted(p for p in folder.iterdir() if p.is_file() and p.name not in MANIFESTS)
    for path in files:
        run(["release", "upload", tag, "-R", repo, "--clobber", str(path)])
    sent = [p.name for p in files]
    for name in MANIFESTS:
        before = folder / FETCHED / name
        if before.is_file() and before.read_bytes() == (folder / name).read_bytes():
            continue
        replace(run, repo, tag, folder / name)
        sent.append(name)
    return sent


def main(argv: list[str], run: Gh = gh) -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    commands = parser.add_subparsers(dest="command", required=True)
    for name in ("fetch", "upload"):
        command = commands.add_parser(name)
        command.add_argument("--tag", required=True)
        command.add_argument("--dir", type=Path, required=True)
        command.add_argument("--repo", default=os.environ.get("GITHUB_REPOSITORY", ""))
        if name == "fetch":
            command.add_argument("--released", type=Path, required=True)
    args = parser.parse_args(argv)
    if not args.repo:
        parser.error("set GITHUB_REPOSITORY or pass --repo")
    if args.command == "fetch":
        names = fetch(run, args.repo, args.tag, args.dir, args.released)
        print(f"release_join: {args.tag} has {len(names)} files")
        return 0
    sent = upload(run, args.repo, args.tag, args.dir)
    print(f"release_join: sent to {args.tag}: {', '.join(sent) or 'nothing'}")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
