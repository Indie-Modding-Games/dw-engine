#!/usr/bin/env python3
"""Keeps the repository's Actions caches under a budget, by priority.

GitHub keeps 10 GB of caches per repository and past that evicts the least recently used ones,
whatever they hold: on 2026-12-09 a merge's Android caches (5 GB, saved last) evicted the linux
check's vcpkg and ccache caches, and the pull requests' linux jobs built everything and ran out of
time. So every save goes through .github/actions/save-cache, which asks here first: a cache is
saved only when it fits in the budget, after deleting the caches that matter less than it, and the
space never reaches GitHub's limit. cleanup.yml sweeps once a day.

Usage: cache_budget.py room <key> <prefix>   fits=true or fits=false, for $GITHUB_OUTPUT
         (the paths to save in CACHE_PATH, one per line, as actions/cache's path)
       cache_budget.py sweep                 deletes the caches that do not fit
       cache_budget.py report                the caches by tier, in Markdown
"""

from __future__ import annotations

import glob
import json
import os
import subprocess
import sys
from datetime import datetime

MB = 1024 * 1024
GB = 1024 * MB
BUDGET = 9 * GB
# The Mac and Android caches are saved by several jobs at once: filling only up to here, two of
# them saved together never take the space past GitHub's 10 GB.
SHARED_BUDGET = 7 * GB
SHARED_FROM_TIER = 4

# (key prefix, tier, size kept free for it on main while it is missing). The first prefix that
# matches gives a key its tier; a lower tier matters more. The space kept free stops a cache that
# matters less from taking the place of one that is being saved again in the same run.
TIERS = [
    # The pull requests' linux and windows checks.
    ("vcpkg-ci-linux-x86_64-", 0, 1300 * MB),
    ("ccache-ci-linux-", 0, 1400 * MB),
    ("xwin-", 0, 100 * MB),
    ("vcpkg-release-windows-x86_64-", 0, 1700 * MB),
    ("ccache-ci-windows-", 0, 900 * MB),
    # Their perf job and their Linux and Windows package jobs.
    ("vcpkg-release-linux-x86_64-", 1, 1500 * MB),
    ("ccache-perf-linux-", 1, 450 * MB),
    ("ccache-release-linux-x86_64-", 1, 500 * MB),
    ("ccache-release-windows-x86_64-", 1, 500 * MB),
    # A pull request's own compiler cache entries (.github/actions/pr-ccache).
    ("ccache-pr-", 2, 0),
    ("launcher-", 3, 0),
    ("tauri-cli-", 3, 0),
    ("mapper-", 3, 0),
    ("macos-cross-", 3, 0),
    ("vcpkg-release-darwin-", 4, 0),
    ("ccache-release-darwin-", 4, 0),
    # Android is only built when it changed, and on Mondays.
    ("vcpkg-android-", 5, 0),
    ("ccache-android-", 5, 0),
    ("gradle-android-", 5, 0),
]
# The weekly platform check's and any other.
OTHER_TIER = 6
MAIN = "refs/heads/main"


def tier_of(key: str) -> int:
    return next((tier for prefix, tier, _ in TIERS if key.startswith(prefix)), OTHER_TIER)


def budget_of(tier: int) -> int:
    return SHARED_BUDGET if tier >= SHARED_FROM_TIER else BUDGET


def reservations(caches: list[dict]) -> list[dict]:
    """The space kept for each cache of main that is missing."""
    present = [c["key"] for c in caches if c["ref"] == MAIN]
    return [
        {"id": None, "key": prefix, "ref": MAIN, "size": size, "accessed": float("inf"), "tier": tier}
        for prefix, tier, size in TIERS
        if size and not any(key.startswith(prefix) for key in present)
    ]


def plan(caches: list[dict]) -> tuple[list[dict], list[dict]]:
    """Which caches fit (kept) and which do not (dropped), the ones that matter more first: by
    tier, then the most recently used. Reservations take space but are never dropped."""
    used = 0
    kept: list[dict] = []
    dropped: list[dict] = []
    for cache in sorted(caches + reservations(caches), key=lambda c: (c["tier"], -c["accessed"])):
        if used + cache["size"] <= budget_of(cache["tier"]):
            used += cache["size"]
            kept.append(cache)
        elif cache["id"] is not None:
            dropped.append(cache)
    return kept, dropped


def parse_time(text: str) -> float:
    return datetime.fromisoformat(text.replace("Z", "+00:00")).timestamp()


def repository() -> str:
    return os.environ["GITHUB_REPOSITORY"]


def list_caches() -> list[dict]:
    out = subprocess.run(
        ["gh", "api", "--paginate", f"repos/{repository()}/actions/caches?per_page=100",
         "--jq", ".actions_caches[]"],
        check=True, capture_output=True, text=True,
    ).stdout
    caches = []
    for line in out.splitlines():
        raw = json.loads(line)
        caches.append({
            "id": raw["id"], "key": raw["key"], "ref": raw["ref"], "size": raw["size_in_bytes"],
            "accessed": parse_time(raw["last_accessed_at"]), "tier": tier_of(raw["key"]),
        })
    return caches


def delete(cache: dict) -> bool:
    print(f"cache_budget: deleting {cache['key']} ({cache['ref']}, {cache['size'] // MB} MB)", file=sys.stderr)
    return subprocess.run(
        ["gh", "api", "-X", "DELETE", f"repos/{repository()}/actions/caches/{cache['id']}"],
        capture_output=True,
    ).returncode == 0


def size_on_disk(patterns: list[str]) -> int:
    total = 0
    for pattern in patterns:
        for top in glob.glob(os.path.expanduser(pattern)):
            if os.path.isfile(top):
                total += os.lstat(top).st_size
            for folder, _, files in os.walk(top):
                total += sum(os.lstat(os.path.join(folder, name)).st_size for name in files)
    return total


def room(key: str, prefix: str, patterns: list[str]) -> bool:
    """Whether the cache fits, after deleting what matters less to make room for it. Its older
    copies on this ref do not count: .github/actions/save-cache deletes them before saving it."""
    ref = os.environ.get("GITHUB_REF", MAIN)
    caches = list_caches()
    older = [c for c in caches if c["ref"] == ref and c["key"].startswith(prefix) and c["key"] != key]
    others = [c for c in caches if c not in older]
    # The previous copy's size, compressed as GitHub keeps it; the folder's when there is none.
    newest = max(older, key=lambda c: c["accessed"], default=None)
    size = newest["size"] if newest else size_on_disk(patterns)
    new = {"id": "new", "key": key, "ref": ref, "size": size, "accessed": float("inf"), "tier": tier_of(key)}
    _, dropped = plan(others + [new])
    if new in dropped:
        print(f"cache_budget: {key} ({size // MB} MB) does not fit in the budget: not saved", file=sys.stderr)
        return False
    # Every deletion must go through (a fork's token cannot delete), or saving would overfill the space.
    return all([delete(cache) for cache in dropped])


def sweep() -> None:
    _, dropped = plan(list_caches())
    for cache in dropped:
        delete(cache)


def report() -> str:
    caches = list_caches()
    kept, dropped = plan(caches)
    lines = ["| Tier | Key | Ref | MB | Fits |", "|---|---|---|---|---|"]
    for cache in sorted(caches, key=lambda c: (c["tier"], -c["accessed"])):
        fits = "yes" if cache in kept else "no"
        lines.append(f"| {cache['tier']} | `{cache['key'][:60]}` | {cache['ref']} | {cache['size'] // MB} | {fits} |")
    for reserved in reservations(caches):
        lines.append(f"| {reserved['tier']} | `{reserved['key']}` (missing, kept free) | main | {reserved['size'] // MB} | |")
    total = sum(c["size"] for c in caches)
    lines.append("")
    lines.append(f"{len(caches)} caches, {total / GB:.2f} GB of the {BUDGET / GB:.0f} GB budget"
                 f" ({len(dropped)} over it).")
    return "\n".join(lines)


def main(argv: list[str]) -> int:
    if argv[:1] == ["room"] and len(argv) == 3:
        patterns = [p.strip() for p in os.environ.get("CACHE_PATH", "").splitlines()]
        fits = room(argv[1], argv[2], [p for p in patterns if p and not p.startswith("!")])
        print(f"fits={'true' if fits else 'false'}")
    elif argv == ["sweep"]:
        sweep()
    elif argv == ["report"]:
        print(report())
    else:
        print(__doc__, file=sys.stderr)
        return 2
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
