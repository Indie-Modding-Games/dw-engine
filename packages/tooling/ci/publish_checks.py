#!/usr/bin/env python3
"""The checks of release.yml's publish job, kept here so a pull request tests them before a merge relies on them.

  built --artifacts DIR [--game P ...] [--launcher S ...]
                              the files of every computer named (default all; --game none: no game package) are in DIR (<kind>-<name>/): writes the
                              step summary and, when nothing is missing, platforms=<those game platforms> to
                              GITHUB_OUTPUT; fails otherwise. release.yml publishes Linux and Windows first and adds
                              the others to the release later, each group checked on its own
  apk-files --apk F --abi A   the APK holds the game for its ABI: the game and dwx libraries, the team's packs and the
                              extractor version
  apk-signers --certs F --expected SHA [--exit N]
                              apksigner verify --print-certs printed F and exited with N: the APK is signed with the
                              release key's certificate (SHA-256) and no other

The built check reads TAG, PACKAGES_RUN, PROMOTED, PREVIOUS, LAUNCHER, ANDROID, GITHUB_SERVER_URL, GITHUB_REPOSITORY,
GITHUB_STEP_SUMMARY and GITHUB_OUTPUT. apps/docs/contributing.md#workflow says where each runs.
"""

from __future__ import annotations

import argparse
import os
import re
import sys
import zipfile
from pathlib import Path

GAME_PLATFORMS = ("linux-x86_64", "windows-x86_64", "darwin-aarch64", "darwin-x86_64")
LAUNCHERS = ("linux", "windows", "macos", "android")
APK_FILES = ("lib/{abi}/libdwe-game.so", "lib/{abi}/libdwx.so", "assets/packs/game.pak", "assets/EXTRACTOR_VERSION")
# Every apksigner names a signer's certificate this way, whatever comes before it ("Signer #1", "V3.0 Signer:"...).
SIGNER_DIGEST = re.compile(r"certificate SHA-256 digest: ([0-9a-f]+)\s*$", re.MULTILINE)


def wanted(games=GAME_PLATFORMS, launchers=LAUNCHERS) -> list[tuple[str, str]]:
    return [("game", p) for p in GAME_PLATFORMS if p in games] + [("launcher", s) for s in LAUNCHERS if s in launchers]


def built(artifacts: Path, env: dict[str, str], games=GAME_PLATFORMS,
          launchers=LAUNCHERS) -> tuple[list[str], list[str], list[str]]:
    """The step summary, what is missing and the game's platforms, for the computers named."""
    rows, missing = [], []
    every = tuple(games) == GAME_PLATFORMS and tuple(launchers) == LAUNCHERS
    run = env.get("PACKAGES_RUN", "")
    promoted = env.get("PROMOTED", "").split() if run else []
    for kind, name in wanted(games, launchers):
        folder = artifacts / f"{kind}-{name}"
        files = sorted(p.name for p in folder.glob("*") if p.is_file()) if folder.is_dir() else []
        if not files:
            missing.append(f"{kind} {name}")
        how = "promoted" if kind == "game" and name in promoted else "built"
        rows.append(f"| {kind} | {name} | {how + ': ' + ', '.join(files) if files else '**MISSING**'} |")
    server, repo = env.get("GITHUB_SERVER_URL", ""), env.get("GITHUB_REPOSITORY", "")
    game = "built in this run"
    if promoted:
        game = f"promoted from the pull request's CI run [{run}]({server}/{repo}/actions/runs/{run})"
        if len([p for p in promoted if p in games]) < len(games):
            game += f" for {', '.join(promoted)}, the others built in this run"
    launcher, android = (f"reused from {env.get('PREVIOUS', '')}" if env.get(kind) == "reuse" else "built in this run"
                         for kind in ("LAUNCHER", "ANDROID"))
    title = "## Release " + env.get("TAG", "") + ("" if every else ": " + ", ".join(n for _, n in wanted(games, launchers)))
    summary = [title, "",
               f"Game packages {game}; launcher {launcher}; Android APKs {android}.", "",
               "| What | Computer | Files |", "|---|---|---|", *rows, ""]
    if missing:
        summary += [f"**Not published**: {', '.join(missing)} did not build. The other files are kept as this run's "
                    "artifacts; fix the cause and use *Re-run failed jobs*.", ""]
    platforms = [name for kind, name in wanted(games, launchers) if kind == "game"]
    return summary, missing, platforms


def apk_missing(names: list[str], abi: str) -> list[str]:
    present = set(names)
    return [f for f in (pattern.format(abi=abi) for pattern in APK_FILES) if f not in present]


def signer_digests(text: str) -> set[str]:
    return set(SIGNER_DIGEST.findall(text))


def signers_problem(text: str, exit_code: int, expected: str) -> str | None:
    if exit_code != 0:
        return f"apksigner verify exited with {exit_code}"
    found = signer_digests(text)
    if found != {expected}:
        return f"signed with {', '.join(sorted(found)) or 'no certificate'} instead of the release key alone"
    return None


def append(path: str | None, text: str) -> None:
    if path:
        with open(path, "a", encoding="utf-8") as out:
            out.write(text)


def main(argv: list[str]) -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    commands = parser.add_subparsers(dest="command", required=True)
    check_built = commands.add_parser("built")
    check_built.add_argument("--artifacts", type=Path, required=True)
    check_built.add_argument("--game", action="append", choices=(*GAME_PLATFORMS, "none"))
    check_built.add_argument("--launcher", action="append", choices=LAUNCHERS)
    files = commands.add_parser("apk-files")
    files.add_argument("--apk", type=Path, required=True)
    files.add_argument("--abi", required=True)
    signers = commands.add_parser("apk-signers")
    signers.add_argument("--certs", type=Path, required=True)
    signers.add_argument("--expected", required=True)
    signers.add_argument("--exit", type=int, default=0)
    args = parser.parse_args(argv)

    if args.command == "built":
        games = tuple(p for p in GAME_PLATFORMS if p in (args.game or GAME_PLATFORMS))
        launchers = tuple(s for s in LAUNCHERS if s in (args.launcher or LAUNCHERS))
        summary, missing, platforms = built(args.artifacts, dict(os.environ), games, launchers)
        append(os.environ.get("GITHUB_STEP_SUMMARY"), "\n".join(summary) + "\n")
        if missing:
            print(f"Missing: {', '.join(missing)}; nothing of {', '.join(platforms + list(launchers))} is published",
                  file=sys.stderr)
            return 1
        append(os.environ.get("GITHUB_OUTPUT"), f"platforms={' '.join(platforms)}\n")
        return 0
    if args.command == "apk-files":
        with zipfile.ZipFile(args.apk) as apk:
            missing = apk_missing(apk.namelist(), args.abi)
        for name in missing:
            print(f"{args.apk} has no {name}", file=sys.stderr)
        return 1 if missing else 0
    text = args.certs.read_text(encoding="utf-8", errors="replace")
    problem = signers_problem(text, args.exit, args.expected)
    if problem:
        print(f"{args.certs.name}: {problem} (release key SHA-256 {args.expected})", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
