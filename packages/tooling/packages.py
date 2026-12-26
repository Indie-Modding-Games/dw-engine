#!/usr/bin/env python3
"""The repository's packages and apps, their dependencies and what a change affects (packages/tooling/dev.sh --filter and
--affected).

A package is a folder of packages/ or apps/ whose CMakeLists.txt declares a module or a program (dwe_add_module,
dwe_add_app); its name is the folder's. Its dependencies are the modules its CMakeLists.txt names (DEPS, dwe::<name>)
and the packages whose folders it names. An app without CMake is a package without dependencies. repo stands for the
repository's own tests (the scripts').

    packages.py list                       name, folder and dependencies of every package
    packages.py select <spec>...           the packages the specs name, one per line
    packages.py inputs <spec>...           what those packages are built from, one folder or file per line: their
                                           folders and the inputs of every package (a release's reuse checks)
    packages.py affected [--base <ref>]    the packages changed since the merge base with <ref> (origin/main), in the
                                           working tree too, and every package that depends on them
    --part code (affected)                 only the packages whose code changed, not only their tests
    --part compiled (affected)             only the packages to compile again, tests included: not for changed packs
    --files <list> (affected, ui-tests)    the changed files, one per line, instead of asking git
    ui-tests [--base <ref>]                full when the change can affect the screens (the UI's data, the
                                           localized texts and fonts, or the ui package's code and what it builds
                                           on), else smoke: CI then runs one slice of the ui tests
    --kinds (select, affected)             each name followed by a tab and its kind: cmake, other or repo

A spec is a name (core), a name with its dependencies (game...), a name with its dependents (...core) or a folder
pattern (packages/game/*).
"""

from __future__ import annotations

import argparse
import fnmatch
import re
import subprocess
import sys
from dataclasses import dataclass, field
from pathlib import Path

PACKAGE_ROOTS = ("packages", "apps")
REPO = "repo"
# A feature's package shares its folder name with the game module it builds on (packages/features/battle on
# packages/game/battle): its name takes this suffix, as packages/tooling/cmake/DweModule.cmake's package does.
FEATURES_ROOT = "packages/features/"
FEATURE_SUFFIX = "_feature"
DECLARATION = re.compile(r"\b(dwe_add_module|dwe_add_app_core|dwe_add_app)\s*\(([^)]*)\)", re.S)
KEYWORDS = {"LAYER", "SOURCES", "DEPS", "PUBLIC_LIBS", "PRIVATE_LIBS", "TEST_LIBS", "OUTPUT_NAME", "CORE"}
MODULE_REFERENCE = re.compile(r"\bdwe::(\w+)")
COMMENT = re.compile(r"#[^\n]*")
FOLDER_REFERENCE = re.compile(r"\b((?:packages|apps)/[\w./-]+)")
# The data packages/content mounts, kept apart from its C++ library: naming it is no dependency on the library.
CONTENT_DATA = ("packages/content/packs/", "packages/content/schemas/", "packages/content/enhance/",
                "packages/content/ui_original/", "packages/content/examples/")
# The network schema packages/engine/net and packages/protocol both generate from: naming it is no dependency on the
# protocol library, and a change to it may affect every package.
NETPLAY_SCHEMA = "packages/protocol/netplay.yaml"
SHARED_DATA = (*CONTENT_DATA, NETPLAY_SCHEMA)
# The packs and the original look's images: data, read only by the tests whose build file names them (the packs'
# folder, DWE_GAME_PACK or dwe_test_packs), so a change to them affects those packages and not their dependents.
PACK_DATA = ("packages/content/packs/", "packages/content/ui_original/")
PACK_READER = re.compile(r"packages/content/(?:packs|ui_original)\b|\bDWE_GAME_PACK\b|\bdwe_test_packs\b")
# The UI's packs (the classic UI, a submodule): data like the packs, read only by the packages whose build file names
# them (DWE_UI_PACKS, dwe_test_ui_packs), so a UI change affects those packages and not the engine.
UI_DATA = ("packages/ui_classic",)
UI_READER = re.compile(r"\bDWE_UI_PACKS\b|\bdwe_test_ui_packs\b")
# The data a screen shows: the UI's packs, the UI packs, every pack's UI, texts, localization and fonts, the
# translations.
SCREEN_DATA = re.compile(r"^(?:packages/ui_classic(?:/|$)|packages/content/(?:ui_original/|packs/(?:ui/|"
                         r"[^/]+-translation/|[^/]+/(?:ui|text|localization|font)/)))")
UI_PACKAGE = "ui_rmlui"
# A change here may affect every package: the build, the toolchain, the vendored libraries, the shared tests and the
# data schemas.
GLOBAL_INPUTS = ("CMakeLists.txt", "CMakePresets.json", "vcpkg.json", ".devcontainer/", "packages/tooling/cmake/",
                 "packages/tooling/codegen/", "packages/tooling/triplets/", "vendors/", "packages/testing/",
                 *(path for path in CONTENT_DATA[:-1] if path not in PACK_DATA), NETPLAY_SCHEMA,
                 "packages/CMakeLists.txt", "packages/engine/CMakeLists.txt", "packages/game/CMakeLists.txt",
                 "apps/CMakeLists.txt")
DOCUMENTATION = ("apps/docs/",)
# The test sources: the repository's shared ones and each package's tests/ folder. A change only there rebuilds the test
# programs, not the packages' code (dev.sh build --part code).
TESTS_FOLDER = "tests/"
SHARED_TESTS = "packages/testing/"
PARTS = ("code", "tests", "compiled")


@dataclass
class Package:
    name: str
    folder: str
    cmake: bool
    deps: set[str] = field(default_factory=set)
    # The layer of its first declaration (dwe_add_module, dwe_add_app); empty without CMake.
    layer: str = ""
    # Its tests read the packs (PACK_DATA).
    reads_packs: bool = False
    # It reads the UI's packs (UI_DATA).
    reads_ui: bool = False


def folders_of(packages: dict[str, Package]) -> dict[str, str]:
    """Each folder that belongs to a package (repo aside), and its package."""
    by_folder: dict[str, str] = {}
    for name, package in packages.items():
        if name != REPO:
            by_folder[package.folder] = name
    return by_folder


def declared_deps(text: str) -> set[str]:
    """The modules a CMakeLists.txt names: the DEPS of its declarations and every dwe::<name>."""
    deps: set[str] = set(MODULE_REFERENCE.findall(text))
    for _, arguments in DECLARATION.findall(text):
        in_deps = False
        for token in arguments.split():
            if token in KEYWORDS:
                in_deps = token == "DEPS"
            elif in_deps:
                deps.add(token)
    return deps


def declared_layer(text: str) -> str:
    """The LAYER of the first declaration of a CMakeLists.txt."""
    for _, arguments in DECLARATION.findall(text):
        tokens = arguments.split()
        if "LAYER" in tokens[:-1]:
            return tokens[tokens.index("LAYER") + 1]
    return ""


def package_name(folder: str) -> str:
    name = folder.rsplit("/", 1)[-1]
    return name + FEATURE_SUFFIX if folder.startswith(FEATURES_ROOT) else name


def is_documentation(folder: Path, root: Path) -> bool:
    return f"{folder.relative_to(root).as_posix()}/".startswith(DOCUMENTATION)


def add_cmake_package(root: Path, build_file: Path, packages: dict[str, Package], texts: dict[str, str]) -> None:
    """The package a CMakeLists.txt declares, if it declares one, with its build text."""
    text = COMMENT.sub("", build_file.read_text(encoding="utf-8"))
    if not DECLARATION.search(text):
        return
    folder = build_file.parent.relative_to(root).as_posix()
    name = package_name(folder)
    if name in packages:
        raise SystemExit(f"packages.py: {folder} and {packages[name].folder} are both package {name}")
    packages[name] = Package(name, folder, True, layer=declared_layer(text))
    texts[name] = text


def find_packages(root: Path) -> dict[str, Package]:
    packages: dict[str, Package] = {}
    texts: dict[str, str] = {}
    for top in PACKAGE_ROOTS:
        for build_file in sorted((root / top).glob("**/CMakeLists.txt")):
            add_cmake_package(root, build_file, packages, texts)
        for app in sorted((root / top).iterdir()) if top == "apps" else ():
            if app.is_dir() and not (app / "CMakeLists.txt").exists() and not is_documentation(app, root):
                packages[app.name] = Package(app.name, app.relative_to(root).as_posix(), False)
    by_folder = folders_of(packages)
    for name, text in texts.items():
        deps = {dep for dep in declared_deps(text) if dep in packages}
        references = [ref for ref in FOLDER_REFERENCE.findall(text) if not f"{ref}/".startswith(SHARED_DATA)]
        deps |= {owner for owner in (owner_of(ref, by_folder) for ref in references) if owner}
        packages[name].deps = deps - {name}
        packages[name].reads_packs = bool(PACK_READER.search(text))
        packages[name].reads_ui = bool(UI_READER.search(text))
    packages[REPO] = Package(REPO, ".", False)
    return packages


def owner_of(path: str, by_folder: dict[str, str]) -> str | None:
    """The package whose folder holds path, or None; a package nested in another's folder owns its own files."""
    holders = [folder for folder in by_folder if path == folder or path.startswith(folder + "/")]
    return by_folder[max(holders, key=len)] if holders else None


def dependents(packages: dict[str, Package], names: set[str]) -> set[str]:
    found = set(names)
    while True:
        more = {name for name, package in packages.items() if package.deps & found} - found
        if not more:
            return found
        found |= more


def dependencies(packages: dict[str, Package], names: set[str]) -> set[str]:
    found = set(names)
    while True:
        more = set().union(*(packages[name].deps for name in found)) - found
        if not more:
            return found
        found |= more


def select(packages: dict[str, Package], specs: list[str]) -> set[str]:
    chosen: set[str] = set()
    for spec in specs:
        if "/" in spec or "*" in spec:
            pattern = spec.removeprefix("./").rstrip("/")
            matched = {name for name, package in packages.items()
                       if fnmatch.fnmatch(package.folder, pattern) or package.folder.startswith(pattern + "/")}
            if not matched:
                raise SystemExit(f"packages.py: no package in {spec}")
            chosen |= matched
            continue
        name = spec.removeprefix("...").removesuffix("...")
        if name not in packages:
            raise SystemExit(f"packages.py: unknown package {name}; packages/tooling/dev.sh packages lists them")
        if spec.startswith("..."):
            chosen |= dependents(packages, {name})
        elif spec.endswith("..."):
            chosen |= dependencies(packages, {name})
        else:
            chosen.add(name)
    return chosen


def inputs_of(packages: dict[str, Package], names: set[str]) -> list[str]:
    """The folders of the packages and the inputs every package is built from, as git pathspecs; the packs too when
    one of them reads them."""
    folders = {packages[name].folder for name in names}
    data = {path for name in names if packages[name].reads_packs for path in PACK_DATA}
    data |= {path for name in names if packages[name].reads_ui for path in UI_DATA}
    return sorted(folders | {path.rstrip("/") for path in (*GLOBAL_INPUTS, *data)})


def is_test_source(path: str, owner: Package | None) -> bool:
    return path.startswith(SHARED_TESTS) or (owner is not None and path.startswith(f"{owner.folder}/{TESTS_FOLDER}"))


def affected_by(packages: dict[str, Package], changed: list[str], part: str = "") -> set[str]:
    """The packages a change affects; with part code, only those whose code (not only their tests) it affects; with
    part compiled, those whose code or tests have to be compiled again (the packs are only read when they run)."""
    by_folder = folders_of(packages)
    touched: set[str] = set()
    readers: set[str] = set()
    for path in changed:
        if path.startswith(DOCUMENTATION) or path.endswith(".md"):
            continue
        if path.startswith(PACK_DATA):
            if part not in ("code", "compiled"):
                readers |= {name for name, package in packages.items() if package.reads_packs}
            continue
        if path.startswith(UI_DATA):
            if part not in ("code", "compiled"):
                readers |= {name for name, package in packages.items() if package.reads_ui}
            continue
        owner = owner_of(path, by_folder)
        if part == "code" and is_test_source(path, packages[owner] if owner else None):
            continue
        if path in GLOBAL_INPUTS or path.startswith(tuple(p for p in GLOBAL_INPUTS if p.endswith("/"))):
            return set(packages)
        touched.add(owner or REPO)
    return dependents(packages, touched) | readers


def ui_tests(packages: dict[str, Package], changed: list[str]) -> str:
    """full when the change can affect what the screens show, else smoke."""
    if any(SCREEN_DATA.match(path) for path in changed):
        return "full"
    code = [path for path in changed if not path.startswith((*PACK_DATA, *UI_DATA))]
    return "full" if UI_PACKAGE in affected_by(packages, code) else "smoke"


def changed_files(root: Path, base: str) -> list[str]:
    def git(*args: str) -> list[str]:
        result = subprocess.run(["git", "-C", str(root), "-c", "core.quotePath=false", *args],
                                capture_output=True, text=True, check=True)
        return [line for line in result.stdout.splitlines() if line]

    merge_base = git("merge-base", base, "HEAD")[0]
    return sorted(set(git("diff", "--name-only", merge_base)) | set(git("ls-files", "--others", "--exclude-standard")))


def changed_of(args: argparse.Namespace) -> list[str]:
    if args.files:
        return [line for line in args.files.read_text().splitlines() if line]
    return changed_files(args.root, args.base)


def kind_of(package: Package) -> str:
    return REPO if package.name == REPO else "cmake" if package.cmake else "other"


def main(argv: list[str]) -> int:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--root", type=Path, default=Path(__file__).resolve().parents[2])
    commands = parser.add_subparsers(dest="command", required=True)
    commands.add_parser("list")
    select_parser = commands.add_parser("select")
    select_parser.add_argument("specs", nargs="+")
    inputs_parser = commands.add_parser("inputs")
    inputs_parser.add_argument("specs", nargs="+")
    affected_parser = commands.add_parser("affected")
    affected_parser.add_argument("--base", default="origin/main")
    affected_parser.add_argument("--part", choices=PARTS, default="")
    ui_parser = commands.add_parser("ui-tests")
    ui_parser.add_argument("--base", default="origin/main")
    for subparser in (affected_parser, ui_parser):
        subparser.add_argument("--files", type=Path)
    for subparser in (select_parser, affected_parser):
        subparser.add_argument("--kinds", action="store_true")
    args = parser.parse_args(argv)

    packages = find_packages(args.root)
    if args.command == "list":
        for name in sorted(packages):
            package = packages[name]
            print(f"{name}\t{package.folder}\t{kind_of(package)}\t{' '.join(sorted(package.deps))}")
        return 0
    if args.command == "inputs":
        print("\n".join(inputs_of(packages, select(packages, args.specs))))
        return 0
    if args.command == "ui-tests":
        print(ui_tests(packages, changed_of(args)))
        return 0
    if args.command == "select":
        names = select(packages, args.specs)
    else:
        names = affected_by(packages, changed_of(args), args.part)
    for name in sorted(names):
        print(f"{name}\t{kind_of(packages[name])}" if args.kinds else name)
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
