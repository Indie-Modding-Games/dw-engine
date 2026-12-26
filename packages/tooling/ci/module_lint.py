#!/usr/bin/env python3
"""The module lint: the #include lines of the C++ sources against the module rules (apps/docs/architecture/modules.md).

    module_lint.py [--root DIR] [FILE...]   lint the files, or every C++ source of packages/ and apps/
    module_lint.py --print-baseline         print every violation in the baseline's format

A flat package exports the headers at the root of its src/; its subsystem folders are its own and its src/testing/
only for tests. C++ file names are PascalCase, after their main type (BattleController.hpp); a file of the module
framework or of a feature that is not is an error, elsewhere only counted (apps/docs/architecture/modules.md#names).

A violation listed in module_lint_baseline.txt is allowed: code that was there before the rule. The baseline only
shrinks: an entry of a linted file whose violation is gone fails too, so whoever fixes it also removes the line.
"""

from __future__ import annotations

import argparse
import re
import subprocess
import sys
from dataclasses import dataclass
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))

import layout_rules  # noqa: E402
import packages as package_map  # noqa: E402
import yaml  # noqa: E402

DOC = "https://docs.project-folder.com/architecture/modules"
BASELINE = Path(__file__).with_name("module_lint_baseline.txt")
MODULE_CMAKE = Path("packages/tooling/cmake/DweModule.cmake")
CPP_SUFFIXES = (".cpp", ".hpp", ".h")
LINTED_ROOTS = ("packages/", "apps/")
NOT_LINTED = ("vendors/",)
INCLUDE = re.compile(r'^\s*#\s*include\s*([<"])([^>"]+)[>"]', re.M)
CMAKE_SET = re.compile(r"^set\((DWE_LAYERS|DWE_LAYER_FORBIDS_\w+|DWE_LAYER_INSTEAD_\w+|DWE_SDL_OWNER)\s+([^)]*)\)",
                       re.M)
QUOTED = re.compile(r'^"(.*)"$', re.S)
PASCAL_CASE = re.compile(r"^[A-Z][A-Za-z0-9]*$")
STRICT_NAMING_ROOTS = ("packages/engine/modules/", "packages/engine/routing/", "packages/features/")
SDL_HEADER = re.compile(r"^SDL\d*/|^SDL[\w.]*\.h$")
PUBLIC_FOLDER = "include"
PRIVATE_FOLDER = "src"
TESTS_FOLDER = "tests"
TEST_DOUBLES = "/src/testing/"
APPS_ROOT = "apps/"
UI_MODULE = "ui"
UI_CLASSIFY = Path("packages/tooling/ci/ui_classify.yaml")
UI_BACKEND_LIBRARIES = (("RmlUi", re.compile(r"^RmlUi/")), ("sol2", re.compile(r"^sol/")),
                        ("Lua", re.compile(r"^(lua|lualib|lauxlib)\.(h|hpp)$")))
UI_BACKEND_MODULES = ("script",)
BACKEND_MODULE = "ui_rmlui"
BACKEND_LINKED_MODULES = ("script",)


@dataclass(frozen=True)
class Rule:
    advice: str
    anchor: str


RULES = {
    "private-header": Rule("A module only uses what another exports: its include/ folder, or the root of its src/ "
                           "once it is flat; its subsystem folders are its own. Ask {owner} for what you need "
                           "through an exported header, and list {owner} in the DEPS of {module}.", "exports"),
    "test-double": Rule("The test doubles of src/testing/ are only for tests: production code uses the real "
                        "type.", "folders"),
    "game-to-game": Rule("Game modules do not use each other. Declare the interface you need in {module} and let "
                         "session join the two.", "exports"),
    "upward": Rule("Dependencies only go down: {module} ({layer}) may not use {owner} ({owner_layer}). Move the "
                   "code down, or ask for it through a port that {module} declares.", "layers"),
    "forbidden": Rule("The {layer} layer may not use {owner}: {instead}.", "layers"),
    "app-from-package": Rule("Packages never use apps/. Move the code you need into a package.", "folders"),
    "sdl": Rule("Only {sdl_owner} includes SDL. Use the {sdl_owner} module's API (dwe/{sdl_owner}/...), or add "
                "what you need there.", "platform"),
    "ui-backend": Rule("The ui module is runtime-neutral ({ui_classify}): it does not use {backend}. Put that "
                       "code in the backend (ui_rmlui) and reach it through ui::Backend.",
                       "ui-backend"),
    "backend-isolation": Rule("The UI backend reaches dwe only through the host interfaces of ui: the headers "
                              "{ui_classify} marks backend_facing (and the host_values they may name), the C headers "
                              "of the interface it lists under abi, the standard library, its third parties and the script library. {target} is none of "
                              "them; ask ui for it through a host interface.", "backend-isolation"),
    "naming": Rule("C++ files are named in PascalCase after their main type (BattleController.hpp, "
                   "BattleControllerTests.cpp); rename it to {suggestion}.", "names"),
}


@dataclass(frozen=True)
class Violation:
    rule: str
    file: str
    line: int
    target: str
    context: tuple[tuple[str, str], ...] = ()

    def key(self) -> str:
        return f"{self.rule}\t{self.file}\t{self.target}"

    def message(self) -> str:
        rule = RULES[self.rule]
        advice = rule.advice.format(**dict(self.context))
        what = f"includes {self.target}" if self.line else "is not named in PascalCase"
        return f"error: {self.file}:{self.line} {what}\n  {advice} See {DOC}#{rule.anchor}"


@dataclass
class Layout:
    """What the lint knows about the repository: each module's folder, layer and exported headers (each include
    name with the file it names)."""
    root: Path
    packages: dict[str, package_map.Package]
    by_folder: dict[str, str]
    exported: dict[str, str]
    layers: list[str]
    forbids: dict[str, set[str]]
    instead: dict[str, str]
    sdl_owner: str
    backend_facing: frozenset[str] = frozenset()
    host_values: frozenset[str] = frozenset()
    abi: frozenset[str] = frozenset()

    def module_of(self, path: str) -> str | None:
        return package_map.owner_of(path, self.by_folder)

    def layer_index(self, module: str) -> int:
        layer = self.packages[module].layer
        return self.layers.index(layer) if layer in self.layers else -1


def cmake_settings(root: Path) -> dict[str, list[str]]:
    text = (root / MODULE_CMAKE).read_text(encoding="utf-8")
    settings = {}
    for name, values in CMAKE_SET.findall(text):
        quoted = QUOTED.match(values.strip())
        settings[name] = [quoted.group(1)] if quoted else values.split()
    return settings


def load_layout(root: Path) -> Layout:
    packages = {name: package for name, package in package_map.find_packages(root).items() if package.cmake}
    by_folder = {package.folder: name for name, package in packages.items()}
    exported: dict[str, str] = {}
    for package in packages.values():
        public = PRIVATE_FOLDER if layout_rules.is_flat(root, package) else PUBLIC_FOLDER
        for header in layout_rules.public_headers(root, package):
            exported[header] = f"{package.folder}/{public}/{header}"
    settings = cmake_settings(root)
    forbids_prefix, instead_prefix = "DWE_LAYER_FORBIDS_", "DWE_LAYER_INSTEAD_"
    forbids = {name.removeprefix(forbids_prefix): set(values) for name, values in settings.items()
               if name.startswith(forbids_prefix)}
    instead = {name.removeprefix(instead_prefix): values[0] for name, values in settings.items()
               if name.startswith(instead_prefix)}
    facing, values, abi = ui_facing(root)
    return Layout(root, packages, by_folder, exported, settings["DWE_LAYERS"], forbids, instead,
                  settings["DWE_SDL_OWNER"][0], facing, values, abi)


def ui_facing(root: Path) -> tuple[frozenset[str], frozenset[str], frozenset[str]]:
    """The headers of ui the backend may include, the dwe headers those may include and the C headers of the
    backend interface that both may include, as repository paths."""
    path = root / UI_CLASSIFY
    if not path.exists():
        return frozenset(), frozenset(), frozenset()
    data = yaml.safe_load(path.read_text(encoding="utf-8")) or {}
    facing = {f"packages/engine/{entry['path']}" for entry in data.get("files", []) if entry.get("backend_facing")}
    return frozenset(facing), frozenset(data.get("host_values", [])), frozenset(data.get("abi", []))


def is_test(path: str) -> bool:
    return f"/{TESTS_FOLDER}/" in f"/{path}"


def resolve(layout: Layout, file: str, quote: str, target: str) -> str | None:
    """The repository path an #include names, when it is a file of the repository."""
    if quote == "<" and target in layout.exported:
        return layout.exported[target]
    candidates = [Path(file).parent / target, Path(target)]
    module = layout.module_of(file)
    if module:
        folder = Path(layout.packages[module].folder)
        candidates += [folder / PRIVATE_FOLDER / target, folder / PUBLIC_FOLDER / target]
    for candidate in candidates:
        path = (layout.root / candidate).resolve()
        if path.is_file() and path.is_relative_to(layout.root.resolve()):
            return path.relative_to(layout.root.resolve()).as_posix()
    return None


def area_of(layout: Layout, path: str, module: str) -> str:
    """include, src or tests: the part of its module a file is in."""
    inside = path.removeprefix(layout.packages[module].folder + "/")
    return inside.split("/", 1)[0]


def is_exported(layout: Layout, resolved: str, owner: str) -> bool:
    return area_of(layout, resolved, owner) == PUBLIC_FOLDER or resolved in layout.exported.values()


def check_module_include(layout: Layout, file: str, module: str, resolved: str) -> str | None:
    owner = layout.module_of(resolved)
    from_test = is_test(file)
    if TEST_DOUBLES in f"/{resolved}" and not from_test:
        return "test-double"
    if owner is None or owner == module:
        return None
    if not is_exported(layout, resolved, owner) and not (from_test and area_of(layout, resolved, owner) == TESTS_FOLDER):
        return "private-header"
    if from_test:
        return None
    own_package, their_package = layout.packages[module], layout.packages[owner]
    if not own_package.folder.startswith(APPS_ROOT) and their_package.folder.startswith(APPS_ROOT):
        return "app-from-package"
    if own_package.layer == their_package.layer == "game":
        return "game-to-game"
    if layout.layer_index(owner) > layout.layer_index(module):
        return "upward"
    if owner in layout.forbids.get(own_package.layer, set()):
        return "forbidden"
    return None


def include_rule(layout: Layout, file: str, module: str, quote: str, target: str) -> tuple[str | None, str]:
    """The rule an #include breaks, if any, and the header it names."""
    if quote == "<" and SDL_HEADER.search(target):
        return (None if module == layout.sdl_owner else "sdl"), target
    resolved = resolve(layout, file, quote, target)
    return (check_module_include(layout, file, module, resolved) if resolved else None), resolved or target


def ui_backend_of(layout: Layout, file: str, quote: str, target: str) -> str | None:
    """The backend library or module an #include of the ui module names, if it names one."""
    for library, pattern in UI_BACKEND_LIBRARIES:
        if quote == "<" and pattern.search(target):
            return library
    resolved = resolve(layout, file, quote, target)
    owner = layout.module_of(resolved) if resolved else None
    return owner if owner in UI_BACKEND_MODULES else None


def ui_backend_violations(layout: Layout, file: str, text: str) -> list[Violation]:
    found: dict[str, Violation] = {}
    for match in INCLUDE.finditer(text):
        backend = ui_backend_of(layout, file, *match.groups())
        if backend and backend not in found:
            context = (("ui_classify", UI_CLASSIFY.as_posix()), ("backend", backend))
            found[backend] = Violation("ui-backend", file, text.count("\n", 0, match.start()) + 1, backend, context)
    return list(found.values())


def backend_include_allowed(layout: Layout, resolved: str) -> bool:
    owner = layout.module_of(resolved)
    return (owner in (BACKEND_MODULE, *BACKEND_LINKED_MODULES) or resolved in layout.backend_facing
            or resolved in layout.abi)


def facing_include_allowed(layout: Layout, resolved: str) -> bool:
    owner = layout.module_of(resolved)
    return (owner is None or resolved in layout.backend_facing or resolved in layout.host_values
            or resolved in layout.abi)


def backend_isolation_violations(layout: Layout, file: str, module: str, text: str) -> list[Violation]:
    """The includes of a backend source, or of a backend-facing header of ui, that reach dwe past the host."""
    allowed = backend_include_allowed if module == BACKEND_MODULE else facing_include_allowed
    found = []
    for match in INCLUDE.finditer(text):
        resolved = resolve(layout, file, *match.groups())
        if resolved and not allowed(layout, resolved):
            context = (("ui_classify", UI_CLASSIFY.as_posix()), ("target", resolved))
            found.append(Violation("backend-isolation", file, text.count("\n", 0, match.start()) + 1, resolved,
                                   context))
    return found


def violation(layout: Layout, rule: str, file: str, line: int, shown: str, module: str) -> Violation:
    owner = layout.module_of(shown) or ""
    layer = layout.packages[module].layer
    context = {"module": module, "owner": owner, "layer": layer, "instead": layout.instead.get(layer, ""),
               "owner_layer": layout.packages[owner].layer if owner else "", "sdl_owner": layout.sdl_owner}
    return Violation(rule, file, line, shown, tuple(context.items()))


def violations_of(layout: Layout, file: str) -> list[Violation]:
    module = layout.module_of(file)
    if module is None:
        return []
    text = (layout.root / file).read_text(encoding="utf-8", errors="replace")
    found = []
    for match in INCLUDE.finditer(text):
        rule, shown = include_rule(layout, file, module, *match.groups())
        if rule:
            found.append(violation(layout, rule, file, text.count("\n", 0, match.start()) + 1, shown, module))
    if module == UI_MODULE and not is_test(file):
        found += ui_backend_violations(layout, file, text)
    if (module == BACKEND_MODULE and not is_test(file)) or file in layout.backend_facing:
        found += backend_isolation_violations(layout, file, module, text)
    if not is_pascal_case(file) and file.startswith(STRICT_NAMING_ROOTS):
        found.append(Violation("naming", file, 0, file, (("suggestion", pascal_case_name(file)),)))
    return found


def is_pascal_case(file: str) -> bool:
    return bool(PASCAL_CASE.match(Path(file).stem))


def pascal_case_name(file: str) -> str:
    path = Path(file)
    return "".join(word[:1].upper() + word[1:] for word in re.split(r"[_\-.]", path.stem) if word) + path.suffix


def naming_warning(files: list[str]) -> str | None:
    loose = [file for file in files if not is_pascal_case(file) and not file.startswith(STRICT_NAMING_ROOTS)]
    if not loose:
        return None
    return (f"warning: {len(loose)} of {len(files)} C++ files are not named in PascalCase yet; they get their "
            f"names when their module moves. See {DOC}#names")


def linted(files: list[str]) -> list[str]:
    return [file for file in files
            if file.endswith(CPP_SUFFIXES) and file.startswith(LINTED_ROOTS) and not file.startswith(NOT_LINTED)]


def every_source(root: Path) -> list[str]:
    listed = subprocess.run(["git", "-C", str(root), "-c", "core.quotePath=false", "ls-files", "--cached",
                             "--others", "--exclude-standard", "--", *(f"*{suffix}" for suffix in CPP_SUFFIXES)],
                            capture_output=True, text=True, check=True).stdout
    return linted(listed.splitlines())


def every_violation(root: Path, files: list[str] | None = None) -> list[Violation]:
    checked = every_source(root) if files is None else files
    if not checked:
        return []
    layout = load_layout(root)
    return [violation for file in checked for violation in violations_of(layout, file)]


def read_baseline(path: Path) -> set[str]:
    if not path.exists():
        return set()
    lines = path.read_text(encoding="utf-8").splitlines()
    return {line for line in lines if line and not line.startswith("#")}


def lint(root: Path, files: list[str], baseline: set[str]) -> int:
    found = every_violation(root, files)
    new = [violation for violation in found if violation.key() not in baseline]
    checked = set(files)
    still = {violation.key() for violation in found}
    gone = sorted(entry for entry in baseline if entry.split("\t")[1] in checked and entry not in still)
    for violation in new:
        print(violation.message())
    for entry in gone:
        print(f"error: {BASELINE.name} allows a violation that is gone; remove its line:\n  {entry}")
    warning = naming_warning(files)
    if warning:
        print(warning)
    return 1 if new or gone else 0


def main(argv: list[str]) -> int:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--root", type=Path, default=Path(__file__).resolve().parents[3])
    parser.add_argument("--baseline", type=Path, default=BASELINE)
    parser.add_argument("--print-baseline", action="store_true")
    parser.add_argument("files", nargs="*")
    args = parser.parse_args(argv)
    if args.print_baseline:
        print("\n".join(sorted({violation.key() for violation in every_violation(args.root)})))
        return 0
    files = linted([file.removeprefix("./") for file in args.files]) if args.files else every_source(args.root)
    return lint(args.root, files, read_baseline(args.baseline))


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
