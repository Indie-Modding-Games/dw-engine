#!/usr/bin/env python3
"""The names check of the UI contract (apps/docs/modding/ui-api.md#ids-and-tiers): every setting the game publishes and
every name the documents read or send has a row in packages/content/packs/ui/contract/*.yaml.

    contract_names.py [--root DIR] [--list]

A name with no row has no id: a backend that is not the documents' never gets it. The names come from the sources, with
`*` for the parts only the running game knows (name_expressions.py). contract_names.yaml lists the names that stay out
of the contract, each with its reason. --list names every place of a missing name instead of the first three.
"""

from __future__ import annotations

import argparse
import re
import subprocess
import sys
from collections import defaultdict
from functools import lru_cache
from pathlib import Path

import yaml

sys.path.insert(0, str(Path(__file__).resolve().parent))
sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "codegen"))

import name_expressions  # noqa: E402
import ui_contract  # noqa: E402
from name_expressions import ANY, Scope, Sources, closing, is_declaration, split  # noqa: E402

CONTRACT = Path("packages/content/packs/ui/contract.yaml")
LEFT_OUT = Path("packages/tooling/ci/contract_names.yaml")
CLASSIC_UI = Path("packages/ui_classic/packs")
CPP_FILES = ("apps/game/src/**/*.cpp", "apps/game/src/**/*.hpp", "packages/**/*.cpp", "packages/**/*.hpp")
LUA_FILES = ("packages/content/packs/**/*.lua", "packages/ui_classic/packs/**/*.lua")
# The files that can hold a setting's name: the ones that publish and the ones with a text constant or a name's helper.
CPP_MENTIONS = re.compile(r"setSetting|ScreenSetting|countUp|string_view \w+ ?[={]|std::string \w+\([^;]*\) \{\s*return std::format")
NOT_SCANNED = ("/tests/", "/vendors/", "packages/engine/ui/src/", "packages/engine/ui_rmlui/", "packages/ui_backend/")
# A call that takes a setting's name, and which of its arguments the name is.
CPP_CALLS = {"setSetting": 0, "publish": 2, "countUp": 1}
LUA_CALLS = {"ui.setting": 0, "ui.report": 0, "ui.send": 0}
CPP_SETTINGS = re.compile(r"setSetting|ScreenSetting")
CPP_FIELD = re.compile(r"\{\s*\.name\s*=\s*")
KINDS = ("Setting", "Option", "Command", "Report", "Argument", "Event")
HOLE = "\1"
# A text argument has the same fields as a setting.
TEXT_ARGUMENT = re.compile(r"(TextArgument\b[^;]*|\barguments\.push_back\()\s*\{?$")
PLACEHOLDER = re.compile(r"<[a-z]+>")


def listed(root: Path, patterns: tuple[str, ...], mentions: re.Pattern | None = None) -> list[str]:
    found = sorted({path.relative_to(root).as_posix() for pattern in patterns for path in root.glob(pattern)})
    found = [path for path in found if not any(part in f"/{path}" for part in NOT_SCANNED)]
    return [path for path in found if not mentions or mentions.search((root / path).read_text(encoding="utf-8"))]


def rows(entry: ui_contract.Entry, sets: dict) -> set[str]:
    """The entry's name, once per value of its closed sets and with HOLE for its other placeholders."""
    names = {entry.name}
    indices = entry.fields.index or ("any",) * len(PLACEHOLDER.findall(entry.name))
    for item in indices:
        values = sets[item].values if item in sets and sets[item].closed else (HOLE,)
        names = {PLACEHOLDER.sub(value, name, count=1) for name in names for value in values}
    return names


def covers(row: str, name: str) -> bool:
    """Whether some text is both: ANY is any text, HOLE any text without a dot."""

    @lru_cache(maxsize=None)
    def meet(i: int, j: int) -> bool:
        if i == len(row) or j == len(name):
            return i == len(row) and j == len(name)
        if name[j] == ANY:
            return meet(i + 1, j + 1) or meet(i + 1, j) or (row[i] == HOLE and meet(i, j + 1))
        if row[i] == HOLE:
            return name[j] != "." and (meet(i + 1, j + 1) or meet(i, j + 1))
        return row[i] == name[j] and meet(i + 1, j + 1)

    return meet(0, 0)


def in_contract(name: str, known: dict[str, set[str]]) -> bool:
    first = name.split(".")[0]
    near = known.get(first, set()) if ANY not in first else set().union(*known.values())
    return name in near or any(covers(row, name) for row in near)


def cpp_sites(sources: Sources) -> list[tuple[str, int, str, Scope]]:
    found = []
    for source in sources.sources:
        for match in CPP_FIELD.finditer(source.text) if CPP_SETTINGS.search(source.text) else ():
            parts = split(source.text[match.end():closing(source.text, match.start())], ",")
            argument = TEXT_ARGUMENT.search(source.text[max(0, match.start() - 200):match.start()])
            if len(parts) > 1 and parts[1].startswith(".value") and not argument:
                found.append((source, match.start(), parts[0]))
    return found + called(sources, CPP_CALLS)


def called(sources: Sources, calls: dict[str, int]) -> list:
    found = []
    for name, index in calls.items():
        for source, position, arguments in sources.calls(name.split(".")[-1]):
            whole = source.text[position:position + len(name)] == name or "." not in name
            if whole and index < len(arguments) and not is_declaration(source, position):
                found.append((source, position, arguments[index]))
    return found


def names_of(sources: Sources, sites: list) -> dict[str, set[str]]:
    """Each name of the sites with the places that use it."""
    found: dict[str, set[str]] = {}
    for source, position, expression in sites:
        place = f"{source.path}:{source.text.count(chr(10), 0, position) + 1}"
        for name in sources.every_text(expression, Scope(source, position)):
            found.setdefault(name, set()).add(place)
    return found


def shown(name: str) -> str:
    return name.replace(ANY, "*")


def read_left_out(path: Path) -> list[str]:
    entries = yaml.safe_load(path.read_text(encoding="utf-8")) or []
    for entry in entries:
        if set(entry) != {"name", "reason"} or not str(entry["reason"]).strip():
            raise SystemExit(f"error: {path}: an entry holds a name and a reason: {entry}")
    return [entry["name"].replace("*", ANY) for entry in entries]


def missing_names(root: Path, left_out: list[str]) -> dict[str, set[str]]:
    contract = ui_contract.read_whole_contract(root / CONTRACT)
    known: dict[str, set[str]] = defaultdict(set)
    for row in (row for entry in contract.entries if entry.kind in KINDS for row in rows(entry, contract.sets)):
        known[row.split(".")[0]].add(row)
    cpp = name_expressions.read_sources(root, listed(root, CPP_FILES, CPP_MENTIONS))
    lua = name_expressions.read_sources(root, listed(root, LUA_FILES))
    used = names_of(cpp, cpp_sites(cpp))
    for name, places in names_of(lua, called(lua, LUA_CALLS)).items():
        used.setdefault(name, set()).update(places)
    left = {name: places for name, places in used.items()
            if not name.startswith(ANY) and not in_contract(name, known)}
    unused = [name for name in left_out if not any(covers_left_out(name, one) for one in left)]
    if unused and (root / CLASSIC_UI).is_dir():
        raise SystemExit(f"error: {LEFT_OUT}: nothing uses {', '.join(map(shown, unused))}: take the line out")
    return {name: places for name, places in left.items()
            if not any(covers_left_out(pattern, name) for pattern in left_out)}


def covers_left_out(pattern: str, name: str) -> bool:
    expression = ".*".join(re.escape(part) for part in pattern.split(ANY))
    return re.fullmatch(expression, name, re.S) is not None


def main(argv: list[str]) -> int:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--root", type=Path, default=Path(__file__).resolve().parents[3])
    parser.add_argument("--list", action="store_true")
    arguments = parser.parse_args(argv)
    missing = missing_names(arguments.root, read_left_out(arguments.root / LEFT_OUT))
    for name, places in sorted(missing.items()):
        shown_places = ", ".join(sorted(places) if arguments.list else sorted(places)[:3])
        print(f"error: {shown(name)}: no row in the UI contract ({shown_places})")
    if missing:
        print(f"{len(missing)} names have no row in {CONTRACT.parent}/contract/*.yaml: add them there and run "
              "ui_contract.py ids")
    return 1 if missing else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
