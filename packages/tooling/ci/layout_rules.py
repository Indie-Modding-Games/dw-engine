"""The folder and name rules of the repository (docs/architecture/modules.md#folders): three folders at the
root (D15), one flat src/ per package with its public headers at the root (D14), names that say what a file is and a
README of a fixed form per package (D16), and features that neither form cycles nor reach into each other's take*().
"""

from __future__ import annotations

import re
import sys
from dataclasses import dataclass
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))

import packages as package_map  # noqa: E402

ROOT_FOLDERS = ("apps", "packages", "vendors")
ROOT_FILES = ("CMakeLists.txt", "CMakePresets.json", "vcpkg.json", "README.md", "LICENSE", "stylua.toml")
HEADERS = (".hpp", ".h")
BANNED_WORDS = {"manager", "managers", "helper", "helpers", "util", "utils", "utility", "utilities", "misc"}
NAME_WORDS = re.compile(r"[A-Z]?[a-z0-9]+|[A-Z]+(?![a-z])")
PUBLIC_API = 12
PURPOSE_LINES = 5
FEATURES = "packages/features/"
TAKE_CALL = re.compile(r"(?:\.|->)\s*take[A-Z]\w*\s*\(")
PASCAL_CASE = re.compile(r"^[A-Z][A-Za-z0-9]*$")
LISTED_FILE = re.compile(r"^\s*[-*]\s+`([^`]+)`", re.M)
DWX_ONLY = re.compile(r"^if\(DWE_DWX_ONLY\)\n(.*?)^else\(\)", re.M | re.S)
SUBDIRECTORY = re.compile(r"\badd_subdirectory\((\S+?)[\s)]")


@dataclass(frozen=True)
class Finding:
    check: str
    path: str
    detail: str


def root_findings(root_entries: list[str]) -> list[Finding]:
    """What sits at the root besides apps/, packages/, vendors/ and the configuration files (D15)."""
    allowed = set(ROOT_FOLDERS) | set(ROOT_FILES)
    return [Finding("root", entry, "only apps/, packages/, vendors/ and configuration files go at the root")
            for entry in sorted(set(root_entries)) if entry not in allowed and not entry.startswith(".")]


def nested_findings(files: list[str], packages: dict[str, package_map.Package]) -> list[Finding]:
    """Files under include/dwe/ or under a src/ inside src/ (D14)."""
    by_folder = {package.folder: name for name, package in packages.items() if package.folder != "."}
    found = []
    for file in files:
        owner = package_map.owner_of(file, by_folder)
        inside = file.removeprefix(f"{packages[owner].folder}/").split("/") if owner else []
        if inside[:2] == ["include", "dwe"] or (not owner and "/include/dwe/" in file):
            found.append(Finding("include-dwe", file, "public headers go at the root of src/, not in include/dwe/"))
        elif inside[:1] == ["src"] and "src" in inside[1:-1]:
            found.append(Finding("nested-src", file, "one src/ per package: subsystems are plain folders in it"))
    return found


def is_flat(root: Path, package: package_map.Package) -> bool:
    return not (root / package.folder / "include").is_dir() and (root / package.folder / "src").is_dir()


def public_headers(root: Path, package: package_map.Package) -> list[str]:
    """A flat package's headers at the root of its src/ (named in PascalCase once it moved, D8), or what an older
    one exports under include/."""
    if is_flat(root, package):
        return sorted(path.name for path in (root / package.folder / "src").iterdir()
                      if path.is_file() and path.suffix in HEADERS and PASCAL_CASE.match(path.stem))
    public = root / package.folder / "include"
    return sorted(path.relative_to(public).as_posix() for path in public.rglob("*")
                  if public.is_dir() and path.is_file() and path.suffix in HEADERS)


def api_findings(root: Path, packages: dict[str, package_map.Package]) -> list[Finding]:
    found = []
    for package in packages.values():
        count = len(public_headers(root, package)) if package.cmake else 0
        if count > PUBLIC_API:
            found.append(Finding("public-api", package.folder, f"{count} public headers (up to {PUBLIC_API})"))
    return found


def duplicate_findings(root: Path, packages: dict[str, package_map.Package]) -> list[Finding]:
    """Public header names that two packages share: an error when a flat package, which includes by name alone, is
    one of them."""
    owners: dict[str, list[package_map.Package]] = {}
    for package in packages.values():
        for header in public_headers(root, package) if package.cmake else ():
            owners.setdefault(Path(header).name, []).append(package)
    found = []
    for name, owner_list in sorted(owners.items()):
        if len(owner_list) > 1:
            check = "duplicate-flat-header" if any(is_flat(root, owner) for owner in owner_list) else "duplicate-header"
            folders = ", ".join(owner.folder for owner in owner_list)
            found.append(Finding(check, owner_list[0].folder, f"{name} is public in {folders}"))
    return found


def flat_header_owners(root: Path, packages: dict[str, package_map.Package]) -> dict[str, str]:
    """Each flat package's public header name, with the package folder it belongs to."""
    return {header: package.folder for package in packages.values() if package.cmake and is_flat(root, package)
            for header in public_headers(root, package)}


def banned_findings(files: list[str]) -> list[Finding]:
    found = []
    for file in files:
        words = {word.lower() for word in NAME_WORDS.findall(Path(file).stem)}
        if words & BANNED_WORDS:
            found.append(Finding("banned-name", file, "a name says what the file is: no Manager, Helper, Util or Misc"))
    return found


def readme_problems(text: str, headers: list[str]) -> list[str]:
    """What a README misses of its fixed form: a title, a purpose, its public files and a diagram."""
    sections = re.split(r"^## ", text, flags=re.M)
    top, named = sections[0], {part.split("\n", 1)[0].strip(): part for part in sections[1:]}
    purpose = [line for line in top.splitlines()[1:] if line.strip()]
    problems = [] if top.startswith("# ") else ["no title"]
    if not 0 < len(purpose) <= PURPOSE_LINES:
        problems.append(f"the purpose takes 1 to {PURPOSE_LINES} lines")
    if "Public files" not in named:
        problems.append("no Public files section")
    elif headers and sorted(LISTED_FILE.findall(named["Public files"])) != sorted(headers):
        problems.append("its Public files are not the public headers")
    if "```" not in named.get("Diagram", ""):
        problems.append("no Diagram section with a diagram")
    return problems


def readme_findings(root: Path, packages: dict[str, package_map.Package]) -> list[Finding]:
    found = []
    for package in packages.values():
        if package.folder == ".":
            continue
        readme = root / package.folder / "README.md"
        text = readme.read_text(encoding="utf-8") if readme.is_file() else ""
        headers = public_headers(root, package) if package.cmake else []
        problems = readme_problems(text, headers) if text else ["no README.md"]
        if problems:
            found.append(Finding("readme", f"{package.folder}/README.md", "; ".join(problems)))
    return found


def cycle_findings(packages: dict[str, package_map.Package]) -> list[Finding]:
    """Each group of packages that depend on each other in a circle (Tarjan's strongly connected components)."""
    order: dict[str, int] = {}
    low: dict[str, int] = {}
    stack: list[str] = []
    groups: list[list[str]] = []

    def visit(name: str) -> None:
        order[name] = low[name] = len(order)
        stack.append(name)
        for dep in sorted(packages[name].deps & set(packages)):
            if dep not in order:
                visit(dep)
            if dep in stack:
                low[name] = min(low[name], low[dep])
        if low[name] == order[name]:
            group = stack[stack.index(name):]
            del stack[stack.index(name):]
            groups.append(sorted(group))

    for name in sorted(packages):
        if name not in order:
            visit(name)
    return [Finding("cycle", packages[group[0]].folder, "depend on each other: " + ", ".join(group))
            for group in groups if len(group) > 1]


def declarations(text: str) -> tuple[set[str], set[str]]:
    """The modules a CMakeLists.txt declares and the DEPS they name, test programs included."""
    names: set[str] = set()
    deps: set[str] = set()
    for _, arguments in package_map.DECLARATION.findall(package_map.COMMENT.sub("", text)):
        tokens = arguments.split()
        names.add(tokens[0])
        in_deps = False
        for token in tokens[1:]:
            if token in package_map.KEYWORDS:
                in_deps = token == "DEPS"
            elif in_deps:
                deps.add(token)
    return names, deps


def dwx_only_findings(root: Path) -> list[Finding]:
    """The folders the dwx-only build of the root CMakeLists.txt (DWE_DWX_ONLY, built by the dw-android repository) adds
    before the modules they depend on: CMake stops there, and no pull request's CI configures that build."""
    root_build = root / "CMakeLists.txt"
    block = DWX_ONLY.search(root_build.read_text(encoding="utf-8")) if root_build.is_file() else None
    declared: set[str] = set()
    found = []
    for folder in SUBDIRECTORY.findall(block.group(1)) if block else []:
        folder = folder.replace("${DWE_EXTRACTOR_DIR}", package_map.EXTRACTOR)
        build_file = root / folder / "CMakeLists.txt"
        if not folder.startswith(("apps/", "packages/")) or not build_file.is_file():
            continue
        names, deps = declarations(build_file.read_text(encoding="utf-8"))
        missing = sorted(deps - names - declared)
        if missing:
            found.append(Finding("dwx-only", "CMakeLists.txt", f"{folder} needs {', '.join(missing)} added before it"))
        declared |= names
    return found


def feature_of(path: str) -> str | None:
    return path.removeprefix(FEATURES).split("/", 1)[0] if path.startswith(FEATURES) else None


def take_findings(texts: dict[str, str], header_owner: dict[str, str]) -> list[Finding]:
    """take*() calls: in apps/game a count to bring down; in a feature that includes another feature, an error."""
    found = []
    for file, text in texts.items():
        calls = len(TAKE_CALL.findall(text))
        feature = feature_of(file)
        if not calls or "/tests/" in file or not (feature or file.startswith("apps/game/")):
            continue
        targets = re.findall(r'^\s*#\s*include\s*[<"]([^>"]+)', text, re.M)
        others = {feature_of(header_owner.get(Path(target).name, target)) for target in targets} - {feature, None}
        check = "take-crossing" if feature and others else "take"
        found.append(Finding(check, file, f"{calls} take*() calls"))
    return found
