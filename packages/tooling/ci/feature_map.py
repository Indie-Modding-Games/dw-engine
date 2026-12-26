#!/usr/bin/env python3
"""The check of the feature map, features.yaml beside it (docs/architecture/modules.md#feature-map).

    feature_map.py [--root DIR] [--map FILE]

Each entry needs a unique id, a module that exists, how to reach it, its proof (unit and e2e test files that exist) and
the evidence a pull request shows. A broken entry is an error; a feature without any proof is a gap, printed as a
warning with the count.
"""

from __future__ import annotations

import argparse
import re
import sys
from pathlib import Path

import yaml

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))

import packages as package_map  # noqa: E402

DOC = "https://docs.project-folder.com/architecture/modules#feature-map"
MAP = Path("packages/tooling/ci/features.yaml")
FIELDS = ("id", "module", "reach", "proof", "evidence")
PROOF_KINDS = ("unit", "e2e")
TEXT_FIELDS = ("reach", "evidence")
FEATURE_ID = re.compile(r"^[a-z][a-z0-9-]*(\.[a-z][a-z0-9-]*)+$")


def problems_of(entry: object, modules: set[str], root: Path) -> list[str]:
    if not isinstance(entry, dict):
        return ["an entry is not a mapping"]
    found = [f"misses {name}" for name in FIELDS if name not in entry]
    found += [f"has the unknown field {name}" for name in entry if name not in FIELDS]
    if "id" in entry and not FEATURE_ID.match(str(entry["id"])):
        found.append("its id is not <module>.<feature> in lowercase")
    if "module" in entry and entry["module"] not in modules:
        found.append(f"its module {entry['module']} is not a package (packages/tooling/dev.sh packages)")
    found += [f"its {name} is empty" for name in TEXT_FIELDS if name in entry and not str(entry[name]).strip()]
    proof = entry.get("proof")
    if "proof" in entry and (not isinstance(proof, dict) or set(proof) != set(PROOF_KINDS)):
        found.append(f"its proof is not a mapping of {' and '.join(PROOF_KINDS)}")
    elif isinstance(proof, dict):
        found += [f"its proof {path} does not exist" for kind in PROOF_KINDS for path in proof[kind] or []
                  if not (root / path).is_file()]
    return found


def has_proof(entry: dict) -> bool:
    proof = entry.get("proof") or {}
    return any(proof.get(kind) for kind in PROOF_KINDS)


def check(root: Path, path: Path) -> int:
    entries = yaml.safe_load((root / path).read_text(encoding="utf-8")) or []
    modules = {name for name, package in package_map.find_packages(root).items() if package.cmake}
    errors = []
    seen: set[str] = set()
    for index, entry in enumerate(entries):
        name = entry.get("id", f"entry {index + 1}") if isinstance(entry, dict) else f"entry {index + 1}"
        errors += [f"error: {path}: {name} {problem}" for problem in problems_of(entry, modules, root)]
        if name in seen:
            errors.append(f"error: {path}: {name} is listed twice")
        seen.add(name)
    gaps = [entry["id"] for entry in entries if isinstance(entry, dict) and "id" in entry and not has_proof(entry)]
    print("\n".join(errors) or f"{path}: {len(entries)} features")
    if gaps:
        print(f"warning: {len(gaps)} features have no test yet: {', '.join(gaps)}. See {DOC}")
    return 1 if errors else 0


def main(argv: list[str]) -> int:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--root", type=Path, default=Path(__file__).resolve().parents[3])
    parser.add_argument("--map", type=Path, default=MAP)
    args = parser.parse_args(argv)
    return check(args.root, args.map)


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
