#!/usr/bin/env python3
"""The limits the CI watches (apps/docs/architecture/modules.md#limits): the size, nesting and complexity of files,
functions and classes, the includes of headers, the folder and name rules and the tests that check nothing.

    arch_limits.py [--root DIR] [--strict]        the whole tree: each metric, its limits and its worst places
    arch_limits.py [--root DIR] --since COMMIT    the files added, moved or edited since the commit
    arch_limits.py [--root DIR] --staged          the staged files added, moved or edited

Over a warning limit is a warning. Over an error limit is an error in the files a change touches, in
packages/features/, packages/engine/modules/ and packages/engine/routing/, and anywhere with --strict, which the CI
runs; elsewhere it is a warning. The C++ files not in PascalCase fail only when new or moved (changed_files.py). The packs' Lua is held to the file and function lengths everywhere. Some rules hold everywhere: only apps/, packages/ and vendors/ at the root,
no dependency cycles, no flat public header name twice, no take*() into another feature, no test that checks nothing.
"""

from __future__ import annotations

import argparse
import re
import sys
from collections import Counter
from dataclasses import dataclass
from pathlib import Path
from typing import Callable

sys.path.insert(0, str(Path(__file__).resolve().parent))

import changed_files  # noqa: E402
import cpp_shape  # noqa: E402
import empty_tests  # noqa: E402
import lua_shape  # noqa: E402
import layout_rules  # noqa: E402
import module_lint  # noqa: E402
import python_shape  # noqa: E402

DOC = "https://docs.project-folder.com/architecture/modules#limits"
CODE_SUFFIXES = (".cpp", ".hpp", ".h", ".lua", ".rs", ".ts", ".tsx", ".py")
CPP_SUFFIXES = (".cpp", ".hpp", ".h")
CHECKED_ROOTS = ("packages/", "apps/")
NOT_CHECKED = ("vendors/", "apps/docs/")
STRICT_ROOTS = ("packages/features/", "packages/engine/modules/", "packages/engine/routing/")
STRICT_LUA_ROOT = "packages/content/packs/"
STRICT_LUA_CHECKS = ("file", "function")
GENERATED = re.compile(r"generated|do not edit", re.I)
C_HEADER = re.compile(r'^\s*extern\s+"C"\s*\{', re.M)
LOCAL_INCLUDE = re.compile(r'^\s*#\s*include\s*(?:"[^"]+"|<dwe/[^>]+>|<[A-Z]\w*\.hpp>)', re.M)
PLATFORM = "/platform/"
DOCTEST_REGISTRY = "DOCTEST_REGISTER_"
SHOWN = 3


@dataclass(frozen=True)
class Limit:
    label: str
    warn: int | None
    error: int | None
    # A count adds up its places; otherwise the metric is its worst place.
    count: bool = False
    # An error wherever it is, not only in new or moved code.
    everywhere: bool = False


LIMITS = {
    "file": Limit("longest file (lines)", 300, 500),
    "function": Limit("longest function (lines)", 40, 80),
    "nesting": Limit("deepest nesting in a function", 3, 3),
    "cognitive": Limit("cognitive complexity of a function", 15, None),
    "members": Limit("members of a class", 20, 20),
    "includes": Limit("local includes of a header", 10, 10),
    "statics": Limit("mutable globals and statics outside platform", 0, 0, count=True),
    "tables": Limit("literal tables of more than 20 rows", 0, None, count=True),
    "banned-name": Limit("files named Manager, Helper, Util or Misc", 0, 0, count=True),
    "naming": Limit("new or moved C++ files not in PascalCase", 0, 0, count=True),
    "include-dwe": Limit("files under include/dwe/", 0, 0, count=True),
    "nested-src": Limit("files under a src/ inside src/", 0, 0, count=True),
    "public-api": Limit("public headers of a package", 12, None),
    "duplicate-header": Limit("public header names two packages share", 0, None, count=True),
    "duplicate-flat-header": Limit("flat public header names two packages share", 0, 0, True, True),
    "readme": Limit("packages without the README form", 0, 0, count=True),
    "root": Limit("root entries besides apps, packages, vendors and configuration", 0, 0, True, True),
    "cycle": Limit("dependency cycles between packages", 0, 0, True, True),
    "dwx-only": Limit("modules the dwx-only build adds before their dependencies", 0, 0, True, True),
    "take": Limit("take*() calls in apps/game and the features", 0, None, count=True),
    "take-crossing": Limit("take*() calls into another feature", 0, 0, True, True),
    "private-include": Limit("includes of another package's private files", 0, 0, count=True),
    "engine-to-game": Limit("game includes in packages/engine", 0, 0, count=True),
    "empty-test": Limit("tests that pass without checking anything", 0, 0, True, True),
    "big-production": Limit("production files of more than 500 lines", None, None, count=True),
    "folder": Limit("C++ files in a folder", None, None),
    "game-files": Limit("files in apps/game", None, None, count=True),
}


@dataclass(frozen=True)
class Place:
    check: str
    value: int
    where: str
    file: str


def is_test(file: str) -> bool:
    return file.startswith("packages/testing/") or "/tests/" in file


def code_files(root: Path) -> list[str]:
    listed = changed_files.git_lines(root, "ls-files", "--cached", "--others", "--exclude-standard", "--",
                                     *(f"*{suffix}" for suffix in CODE_SUFFIXES))
    return [file for file in listed if file.startswith(CHECKED_ROOTS) and not file.startswith(NOT_CHECKED)
            and (root / file).is_file()]


def read_code(root: Path, files: list[str]) -> dict[str, str]:
    """The texts of the files that are not generated."""
    texts = {file: (root / file).read_text(encoding="utf-8", errors="replace") for file in files}
    return {file: text for file, text in texts.items() if not GENERATED.search("\n".join(text.splitlines()[:5]))}


def shares_statics(file: str, text: str) -> bool:
    """platform/ holds the process's own state; a file that registers a doctest reporter or listener shares its
    state with main through a static, since doctest builds them itself."""
    return PLATFORM in file or DOCTEST_REGISTRY in text


def shape_places(file: str, text: str, shape: cpp_shape.Shape) -> list[Place]:
    places = []
    for function in shape.functions:
        where = f"{file}:{function.line} {function.name}"
        places += [Place("function", function.length, where, file), Place("nesting", function.nesting, where, file),
                   Place("cognitive", function.cognitive, where, file)]
    places += [Place("members", members, f"{file}:{line} {name}", file) for name, line, members in shape.classes]
    if not shares_statics(file, text):
        places += [Place("statics", 1, f"{file}:{line}", file) for line in shape.statics]
    places += [Place("tables", 1, f"{file}:{line} ({rows} rows)", file) for line, rows in shape.tables]
    return places


def lua_places(file: str, shape: cpp_shape.Shape) -> list[Place]:
    """A Lua function's length and nesting; its cognitive complexity is not measured."""
    places = []
    for function in shape.functions:
        where = f"{file}:{function.line} {function.name}"
        places += [Place("function", function.length, where, file), Place("nesting", function.nesting, where, file)]
    return places


def file_places(file: str, text: str) -> list[Place]:
    lines = text.count("\n") + (not text.endswith("\n"))
    places = [Place("file", lines, file, file)]
    if lines > 500 and not is_test(file):
        places.append(Place("big-production", 1, file, file))
    if file.endswith(CPP_SUFFIXES):
        places += shape_places(file, text, cpp_shape.shape_of(text))
    elif file.endswith(".py"):
        places += shape_places(file, text, python_shape.shape_of(text))
    elif file.endswith(".lua"):
        places += lua_places(file, lua_shape.shape_of(text))
    if file.endswith((".hpp", ".h")):
        places.append(Place("includes", len(LOCAL_INCLUDE.findall(text)), file, file))
    return places


def finding_places(findings: list[layout_rules.Finding]) -> list[Place]:
    return [Place(finding.check, int(finding.detail.split()[0]) if finding.check in ("public-api", "take") else 1,
                  f"{finding.path}: {finding.detail}", finding.path) for finding in findings]


def layout_places(root: Path, texts: dict[str, str], readme_folders: set[str] | None) -> list[Place]:
    packages = layout_rules.package_map.find_packages(root)
    findings = layout_rules.root_findings([path.split("/", 1)[0] for path in changed_files.git_lines(root, "ls-files")])
    findings += layout_rules.nested_findings(list(texts), packages)
    findings += layout_rules.banned_findings(list(texts))
    findings += layout_rules.duplicate_findings(root, packages) + layout_rules.cycle_findings(packages)
    findings += layout_rules.dwx_only_findings(root)
    findings += layout_rules.take_findings({f: t for f, t in texts.items() if f.endswith(CPP_SUFFIXES)},
                                           layout_rules.flat_header_owners(root, packages))
    readmes = layout_rules.readme_findings(root, packages)
    if readme_folders is not None:
        readmes = [finding for finding in readmes if finding.path.rsplit("/", 1)[0] in readme_folders]
    return finding_places(findings + readmes)


def tree_places(root: Path, texts: dict[str, str]) -> list[Place]:
    """What only the whole tree measures: the module lint's includes, empty tests and the folders."""
    packages = layout_rules.package_map.find_packages(root)
    places = finding_places(layout_rules.api_findings(root, packages))
    cpp = [file for file in texts if file.endswith(CPP_SUFFIXES)]
    for violation in module_lint.every_violation(root, cpp):
        check = "engine-to-game" if violation.file.startswith("packages/engine/") and violation.rule == "upward" \
            else "private-include" if violation.rule == "private-header" else ""
        places += [Place(check, 1, f"{violation.file}:{violation.line}", violation.file)] if check else []
    tests = {file: cpp_shape.code_of(texts[file]) for file in cpp if is_test(file)}
    places += [Place("empty-test", 1, where, where.split(":")[0]) for where in empty_tests.empty_tests(tests)]
    folders = Counter(str(Path(file).parent) for file in cpp)
    places += [Place("folder", count, folder, folder) for folder, count in folders.items()]
    places += [Place("game-files", 1, file, file) for file in texts if file.startswith("apps/game/")]
    return places


def is_c_header(file: str, text: str) -> bool:
    """A C header (a .h that opens an extern "C" block for C++) is named the C way, as its ABI fixes it."""
    return file.endswith(".h") and bool(C_HEADER.search(text))


def is_strict_lua(file: str) -> bool:
    return file.startswith(STRICT_LUA_ROOT) and file.endswith(".lua")


def strict_for(place: Place, strict: Callable[[str], bool]) -> bool:
    return strict(place.file) or (place.check in STRICT_LUA_CHECKS and is_strict_lua(place.file))


def level_of(place: Place, strict: Callable[[str], bool]) -> str | None:
    limit = LIMITS[place.check]
    if limit.warn is None or place.value <= limit.warn:
        return None
    over_error = limit.error is not None and place.value > limit.error
    return "error" if over_error and (limit.everywhere or strict_for(place, strict)) else "warning"


def worst_level(limit: Limit, levels: list[str | None]) -> str:
    if limit.warn is None:
        return "info"
    return next((level for level in ("error", "warning") if level in levels), "ok")


def limits_text(limit: Limit) -> str:
    if limit.warn is None:
        return "no limit"
    return f"warn above {limit.warn}, {'never an error' if limit.error is None else f'error above {limit.error}'}"


def summary(check: str, places: list[Place], strict: Callable[[str], bool]) -> tuple[str, bool]:
    limit = LIMITS[check]
    values = sorted((place for place in places if place.check == check), key=lambda place: -place.value)
    metric = sum(place.value for place in values) if limit.count else values[0].value if values else 0
    levels = [level_of(place, strict) for place in values]
    level = worst_level(limit, levels)
    over = [place for place, place_level in zip(values, levels) if place_level or limit.warn is None]
    shown = "; ".join(place.where if limit.count else f"{place.value} {place.where}" for place in over[:SHOWN])
    counts = f"; {len(over)} over" if limit.warn is not None and not limit.count else ""
    text = f"{level}: {limit.label}: {metric} ({limits_text(limit)}{counts}){': ' + shown if shown else ''}"
    return text, level == "error"


def report(places: list[Place], strict: Callable[[str], bool]) -> int:
    failed = False
    for check in LIMITS:
        line, error = summary(check, places, strict)
        print(line)
        failed = failed or error
    for place in places:
        if level_of(place, strict) == "error":
            print(f"error: {place.where}: {LIMITS[place.check].label} {place.value} (error above "
                  f"{LIMITS[place.check].error})")
    print(f"See {DOC}")
    return 1 if failed else 0


def whole_tree(root: Path, strict: bool) -> int:
    texts = read_code(root, code_files(root))
    places = [place for file, text in texts.items() for place in file_places(file, text)]
    places += layout_places(root, texts, None) + tree_places(root, texts)
    return report(places, lambda file: strict or file.startswith(STRICT_ROOTS))


def changed(root: Path, since: str | None) -> int:
    """The touched files and the strict folders: each place over a limit, as an error or a warning."""
    fresh = changed_files.new_or_moved(root, since)
    touched = changed_files.edited(root, since) | fresh
    folders = [package.folder for package in layout_rules.package_map.find_packages(root).values()]
    new_packages = changed_files.new_packages(root, since, folders)
    files = [file for file in code_files(root)
             if file in touched or file.startswith(STRICT_ROOTS) or is_strict_lua(file)]
    texts = read_code(root, files)
    places = [place for file, text in texts.items() for place in file_places(file, text)]
    places += [place for place in layout_places(root, texts, new_packages | set(filter(is_strict, folders)))]
    places += [Place("naming", 1, file, file) for file, text in texts.items()
               if (file in fresh or is_strict(file)) and file.endswith(CPP_SUFFIXES)
               and not module_lint.is_pascal_case(file) and not is_c_header(file, text)]

    def strict(file: str) -> bool:
        return file in touched or is_strict(file) or file.rsplit("/", 1)[0] in new_packages

    shown = [place for place in places
             if level_of(place, strict) and (LIMITS[place.check].everywhere or strict_for(place, strict))]
    for place in shown:
        limit = LIMITS[place.check]
        print(f"{level_of(place, strict)}: {place.where}: {limit.label} {place.value} ({limits_text(limit)})")
    print(f"arch_limits: {len(touched)} changed files checked, {len(fresh)} new or moved. See {DOC}")
    return 1 if any(level_of(place, strict) == "error" for place in shown) else 0


def is_strict(path: str) -> bool:
    return f"{path}/".startswith(STRICT_ROOTS)


def main(argv: list[str]) -> int:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--root", type=Path, default=Path(__file__).resolve().parents[3])
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument("--strict", action="store_true")
    mode.add_argument("--since", metavar="COMMIT")
    mode.add_argument("--staged", action="store_true")
    args = parser.parse_args(argv)
    if args.since or args.staged:
        return changed(args.root, args.since)
    return whole_tree(args.root, args.strict)


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
