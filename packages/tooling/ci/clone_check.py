#!/usr/bin/env python3
"""The duplicate code check: token-level clones in the C++, Lua, Rust and TypeScript sources
(apps/docs/architecture/modules.md#duplication).

    clone_check.py [--since <commit>] [--top N]

Every source becomes a list of tokens without comments or spaces; a run of at least MIN_TOKENS equal tokens in two
places is a clone. With --since, a clone that touches a line of code added since the commit is an error (a line whose
change is only a comment does not count): reuse the code that is already there (a function, a table, a package)
instead of copying it. The clones that were there before only print their count, as a warning, and with --top the
biggest of them. In C++, a member declaration that ends in `override;` (no body, no initializer) is left out like a
comment: classes that implement the same interface list the same overrides, and the code around them still counts.
"""

from __future__ import annotations

import argparse
import re
import subprocess
import sys
from collections import defaultdict
from dataclasses import dataclass
from pathlib import Path

DOC = "https://docs.project-folder.com/architecture/modules#duplication"
MIN_TOKENS = 50
SOURCES = ("*.cpp", "*.hpp", "*.h", "*.lua", "*.rs", "*.ts", "*.tsx")
NOT_CHECKED = ("vendors/", "content/story/", "apps/docs/")
CPP = (".cpp", ".hpp", ".h")
ACCESS = ("public", "protected", "private")
LINE_COMMENT = {".lua": "--", ".rs": "//", ".ts": "//", ".tsx": "//"}
TOKEN = re.compile(r'"(?:[^"\\\n]|\\.)*"|\'(?:[^\'\\\n]|\\.)*\'|[A-Za-z_]\w*|\d[\w.]*|::|->|=>|==|!=|<=|>=|&&|\|\||\S')
C_COMMENT = re.compile(r"//[^\n]*|/\*.*?\*/", re.S)
LUA_COMMENT = re.compile(r"--\[\[.*?\]\]|--[^\n]*", re.S)
PREPROCESSOR = re.compile(r"^[ \t]*#[ \t]*(include|pragma)[^\n]*", re.M)
HASH_BASE = 1_000_003
HASH_MODULUS = (1 << 61) - 1


@dataclass(frozen=True)
class Place:
    file: str
    first_line: int
    last_line: int


@dataclass(frozen=True)
class Clone:
    tokens: int
    places: tuple[Place, Place]


def without_comments(path: str, text: str) -> str:
    """The source with its comments and include lines blanked, newlines kept so the line numbers stay."""
    pattern = LUA_COMMENT if path.endswith(".lua") else C_COMMENT
    text = pattern.sub(lambda match: "\n" * match.group(0).count("\n"), text)
    return PREPROCESSOR.sub("", text)


def tokens_of(path: str, text: str) -> list[tuple[str, int]]:
    """Each token with its line, override declarations left out."""
    text = without_comments(path, text)
    found = []
    line, position = 1, 0
    for match in TOKEN.finditer(text):
        line += text.count("\n", position, match.start())
        position = match.start()
        found.append((match.group(0), line))
    if not path.endswith(CPP):
        return found
    declared = override_declarations(found)
    return [token for token, left_out in zip(found, declared) if not left_out]


def override_declarations(stream: list[tuple[str, int]]) -> list[bool]:
    """For each token, whether it belongs to a member declaration that ends in `override;` without a body or an
    initializer (`= default`, `= delete` and `= 0` included)."""
    marked = [False] * len(stream)
    start = 0
    for index, (token, _) in enumerate(stream):
        after_access = token == ":" and index > 0 and stream[index - 1][0] in ACCESS
        if token not in (";", "{", "}") and not after_access:
            continue
        declaration = {text for text, _ in stream[start:index]}
        if token == ";" and index > start and stream[index - 1][0] == "override" and not declaration & {"{", "}", "="}:
            marked[start:index + 1] = [True] * (index + 1 - start)
        start = index + 1
    return marked


def list_sources(root: Path) -> list[str]:
    listed = subprocess.run(["git", "-C", str(root), "-c", "core.quotePath=false", "ls-files", "--cached", "--others",
                             "--exclude-standard", "--", *SOURCES], capture_output=True, text=True, check=True).stdout
    return [path for path in listed.splitlines() if not path.startswith(NOT_CHECKED) and (root / path).is_file()]


def window_hashes(ids: list[int]) -> list[int]:
    """The rolling hash of every run of MIN_TOKENS tokens."""
    if len(ids) < MIN_TOKENS:
        return []
    top = pow(HASH_BASE, MIN_TOKENS - 1, HASH_MODULUS)
    value = 0
    for token in ids[:MIN_TOKENS]:
        value = (value * HASH_BASE + token) % HASH_MODULUS
    hashes = [value]
    for index in range(MIN_TOKENS, len(ids)):
        value = ((value - ids[index - MIN_TOKENS] * top) * HASH_BASE + ids[index]) % HASH_MODULUS
        hashes.append(value)
    return hashes


def find_clones(root: Path, files: list[str]) -> list[Clone]:
    """Every pair of places that share a run of at least MIN_TOKENS tokens, each run grown to its full length."""
    vocabulary: dict[str, int] = {}
    streams: dict[str, list[tuple[str, int]]] = {}
    ids: dict[str, list[int]] = {}
    seen: dict[int, list[tuple[str, int]]] = defaultdict(list)
    for file in files:
        stream = tokens_of(file, (root / file).read_text(encoding="utf-8", errors="replace"))
        streams[file] = stream
        ids[file] = [vocabulary.setdefault(token, len(vocabulary)) for token, _ in stream]
        for start, value in enumerate(window_hashes(ids[file])):
            seen[value].append((file, start))
    clones: dict[tuple, Clone] = {}
    covered: set[tuple[str, int, str, int]] = set()
    for places in seen.values():
        if len(places) < 2:
            continue
        first = places[0]
        for other in places[1:]:
            if (*first, *other) in covered:
                continue
            clone = grown(first, other, ids, streams, covered)
            if clone:
                clones[clone.places] = clone
    return sorted(clones.values(), key=lambda clone: -clone.tokens)


def grown(first: tuple[str, int], other: tuple[str, int], ids: dict[str, list[int]],
          streams: dict[str, list[tuple[str, int]]], covered: set) -> Clone | None:
    (file_a, start_a), (file_b, start_b) = first, other
    a, b = ids[file_a], ids[file_b]
    if a[start_a:start_a + MIN_TOKENS] != b[start_b:start_b + MIN_TOKENS]:
        return None
    while (start_a > 0 and start_b > 0 and a[start_a - 1] == b[start_b - 1]
           and (file_a, start_a) != (file_b, start_b - 1)):
        start_a, start_b = start_a - 1, start_b - 1
    length = 0
    while (start_a + length < len(a) and start_b + length < len(b) and a[start_a + length] == b[start_b + length]
           and (file_a != file_b or start_a + length < start_b)):
        covered.add((file_a, start_a + length, file_b, start_b + length))
        length += 1
    if length < MIN_TOKENS:
        return None
    places = (Place(file_a, streams[file_a][start_a][1], streams[file_a][start_a + length - 1][1]),
              Place(file_b, streams[file_b][start_b][1], streams[file_b][start_b + length - 1][1]))
    return Clone(length, places)


def added_lines(root: Path, since: str) -> dict[str, set[int]]:
    """The lines each file added since the merge base with the commit, untracked files whole."""
    run = lambda *args: subprocess.run(["git", "-C", str(root), "-c", "core.quotePath=false", *args],  # noqa: E731
                                       capture_output=True, text=True, check=True).stdout
    base = run("merge-base", since, "HEAD").strip()
    added: dict[str, set[int]] = defaultdict(set)
    file = None
    for line in run("diff", "-U0", "--no-color", base, "--").splitlines():
        if line.startswith("+++ "):
            file = line[6:] if line.startswith("+++ b/") else None
        elif line.startswith("@@") and file:
            new = line.split("+", 1)[1].split(" ", 1)[0]
            start, _, count = new.partition(",")
            added[file].update(range(int(start), int(start) + int(count or 1)))
    for path in run("ls-files", "--others", "--exclude-standard").splitlines():
        added[path] = {0}
    return {file: code_lines(root, file, lines) for file, lines in added.items()}


def code_lines(root: Path, file: str, lines: set[int]) -> set[int]:
    """The lines that hold code: a change to a comment alone does not make an old clone new."""
    path = root / file
    if 0 in lines or not file.endswith(tuple(pattern[1:] for pattern in SOURCES)) or not path.is_file():
        return lines
    code = without_comments(file, path.read_text(encoding="utf-8", errors="replace")).split("\n")
    return {line for line in lines if line <= len(code) and code[line - 1].strip()}


def is_new(clone: Clone, added: dict[str, set[int]]) -> bool:
    for place in clone.places:
        lines = added.get(place.file, set())
        if 0 in lines or any(place.first_line <= line <= place.last_line for line in lines):
            return True
    return False


def describe(clone: Clone) -> str:
    a, b = clone.places
    return f"{clone.tokens} tokens: {a.file}:{a.first_line}-{a.last_line} and {b.file}:{b.first_line}-{b.last_line}"


def main(argv: list[str]) -> int:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--root", type=Path, default=Path(__file__).resolve().parents[3])
    parser.add_argument("--since")
    parser.add_argument("--top", type=int, default=0)
    args = parser.parse_args(argv)
    clones = find_clones(args.root, list_sources(args.root))
    added = added_lines(args.root, args.since) if args.since else {}
    new = [clone for clone in clones if is_new(clone, added)]
    for clone in new:
        print(f"error: a new clone of {describe(clone)}\n  Reuse the code that is there (a function, a table, a "
              f"package) instead of copying it. See {DOC}")
    old = [clone for clone in clones if clone not in new]
    print(f"warning: {len(old)} clones of {MIN_TOKENS} tokens or more were already there "
          f"({sum(clone.tokens for clone in old)} tokens). See {DOC}")
    for clone in old[:args.top]:
        print(f"  {describe(clone)}")
    return 1 if new else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
