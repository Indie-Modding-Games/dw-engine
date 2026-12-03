#!/usr/bin/env python3
"""The limits the CI watches (apps/docs/architecture/modules.md#limits): the size of functions, files, classes, headers and
folders, the includes that skip a module's exports and the tests that pass without checking anything.

    arch_limits.py [--root DIR] [--strict]

Prints each metric's current value, its limit and its worst places. A metric over its warning limit is a warning; with
--strict, a metric over its error limit fails, which the CI turns on once the code meets it.
"""

from __future__ import annotations

import argparse
import re
import subprocess
import sys
from collections import Counter
from dataclasses import dataclass
from pathlib import Path
from typing import Callable

sys.path.insert(0, str(Path(__file__).resolve().parent))

import module_lint  # noqa: E402

DOC = "apps/docs/architecture/modules.md#limits"
SOURCES = ("*.cpp", "*.hpp", "*.h")
CHECKED_ROOTS = ("packages/", "apps/")
NOT_CHECKED = ("vendors/",)
SHOWN = 3
COMMENT_OR_TEXT = re.compile(r'//[^\n]*|/\*.*?\*/|R"(\w*)\(.*?\)\1"|"(?:[^"\\\n]|\\.)*"|\'(?:[^\'\\\n]|\\.)*\'', re.S)
PREPROCESSOR = re.compile(r"^\s*#[^\n]*", re.M)
LOCAL_INCLUDE = re.compile(r'^\s*#\s*include\s*(?:"[^"]+"|<dwe/[^>]+>)', re.M)
CLASS_HEAD = re.compile(r"\b(class|struct)\s+(?:\[\[[^\]]*\]\]\s*)?(\w+)[^;{()]*$")
NOT_A_FUNCTION = re.compile(r"\b(if|for|while|switch|catch|return|namespace|class|struct|enum|union)\b|=\s*$"
                            r"|\[[^\]]*\]\s*(?:\([^)]*\))?\s*(?:mutable\s*)?(?:->[^{]*)?$")
FUNCTION_TAIL = re.compile(r"\)\s*(?:const|noexcept(?:\([^)]*\))?|override|final|mutable|->[^{;]+|&|&&|\s)*$"
                           r"|\)\s*:\s*[^;{]*$")
ACCESS = re.compile(r"^\s*(public|private|protected)\s*:\s*")
TEST_CASE = re.compile(r"\bTEST_CASE(?:_FIXTURE)?\s*\(")
ASSERTION = re.compile(r"\b(?:CHECK|REQUIRE|WARN|FAIL)\w*\s*\(")
BARE_RETURN = re.compile(r"\breturn\s*;")
LAMBDA_BODY = re.compile(r"\]\s*(?:\([^()]*(?:\([^()]*\)[^()]*)*\))?\s*(?:mutable\s*)?(?:->\s*[\w:<>]+\s*)?\{")
SKIP_HELPERS = ("skipCase",)
NOT_A_HELPER = {"if", "for", "while", "switch", "catch", "TEST_CASE", "TEST_CASE_FIXTURE", "SUBCASE"}
FUNCTION_NAME = re.compile(r"(\w+)\s*\([^()]*(?:\([^()]*\)[^()]*)*\)\s*(?:const\s*)?(?:noexcept\s*)?(?:->[^{]*)?$")


@dataclass(frozen=True)
class Limit:
    name: str
    warn: int
    error: int
    measure: Callable[["Sources"], list[tuple[int, str]]]
    # A count adds up its places (each worth 1); otherwise the metric is its worst place.
    count: bool = False


@dataclass
class Block:
    kind: str
    name: str
    first_line: int
    head: str


class Sources:
    """The C++ sources with their comments and strings blanked, read once."""

    def __init__(self, root: Path):
        self.root = root
        listed = subprocess.run(["git", "-C", str(root), "-c", "core.quotePath=false", "ls-files", "--cached",
                                 "--others", "--exclude-standard", "--", *SOURCES],
                                capture_output=True, text=True, check=True).stdout.splitlines()
        self.files = [file for file in listed if file.startswith(CHECKED_ROOTS) and not file.startswith(NOT_CHECKED)
                      and (root / file).is_file()]
        self.raw = {file: (root / file).read_text(encoding="utf-8", errors="replace") for file in self.files}
        self.code = {file: PREPROCESSOR.sub("", COMMENT_OR_TEXT.sub(blank, text)) for file, text in self.raw.items()}
        self.functions: list[tuple[int, str]] = []
        self.classes: list[tuple[int, str]] = []
        for file in self.files:
            self.scan(file)

    def scan(self, file: str) -> None:
        """Finds the function bodies and the class bodies of a file by its braces."""
        code = self.code[file]
        stack: list[Block] = []
        members: list[int] = []
        statement_start = 0
        line = 1
        for index, char in enumerate(code):
            if char == "\n":
                line += 1
            if char not in "{};":
                continue
            head = ACCESS.sub("", code[statement_start:index]).strip()
            in_function = any(block.kind == "function" for block in stack)
            if char == "{":
                block = self.block_of(head, line, in_function)
                if stack and stack[-1].kind == "class" and block.kind == "function":
                    members[-1] += 1
                stack.append(block)
                if block.kind == "class":
                    members.append(0)
            elif char == "}" and stack:
                block = stack.pop()
                if block.kind == "function" and not any(outer.kind == "function" for outer in stack):
                    self.functions.append((line - block.first_line + 1, f"{file}:{block.first_line} {block.name}"))
                if block.kind == "class":
                    self.classes.append((members.pop(), f"{file}:{block.first_line} {block.name}"))
            elif char == ";" and stack and stack[-1].kind == "class" and head and not head.startswith(
                    ("using", "friend", "static_assert", "template")):
                members[-1] += 1
            statement_start = index + 1

    @staticmethod
    def block_of(head: str, line: int, in_function: bool) -> Block:
        if in_function:
            return Block("inner", "", line, head)
        found = CLASS_HEAD.search(head)
        if found and "(" not in head:
            return Block("class", found.group(2), line, head)
        if FUNCTION_TAIL.search(head) and not NOT_A_FUNCTION.search(head.split("(", 1)[0] + "("):
            name = FUNCTION_NAME.search(head)
            return Block("function", name.group(1) if name else "?", line, head)
        return Block("other", "", line, head)


def blank(match: re.Match) -> str:
    return re.sub(r"[^\n]", " ", match.group(0))


def is_test(file: str) -> bool:
    return file.startswith("packages/testing/") or "/tests/" in file


def longest_functions(sources: Sources) -> list[tuple[int, str]]:
    return sources.functions


def file_lengths(sources: Sources) -> list[tuple[int, str]]:
    return [(text.count("\n") + 1, file) for file, text in sources.raw.items() if not is_test(file)]


def class_members(sources: Sources) -> list[tuple[int, str]]:
    return sources.classes


def header_includes(sources: Sources) -> list[tuple[int, str]]:
    return [(len(LOCAL_INCLUDE.findall(text)), file) for file, text in sources.raw.items() if file.endswith(".hpp")]


def folder_files(sources: Sources) -> list[tuple[int, str]]:
    return [(count, folder) for folder, count in Counter(str(Path(file).parent) for file in sources.files).items()]


def cross_module_includes(sources: Sources) -> list[tuple[int, str]]:
    return [(1, f"{violation.file}:{violation.line}")
            for violation in module_lint.every_violation(sources.root, sources.files)
            if violation.rule == "private-header"]


def skip_helpers(sources: Sources) -> set[str]:
    """The skip helpers of the tests, and the fixtures that call them, to a fixed point."""
    helpers = set(SKIP_HELPERS)
    test_code = {file: code for file, code in sources.code.items() if is_test(file)}
    while True:
        calls = re.compile(r"\b(" + "|".join(sorted(helpers)) + r")\s*\(")
        more = set()
        for code in test_code.values():
            for body in re.finditer(r"(\w+)\s*\([^;{}]*\)\s*(?:const\s*)?\{", code):
                end = closing_brace(code, body.end() - 1)
                if body.group(1) not in NOT_A_HELPER and calls.search(code, body.end(), end):
                    more.add(body.group(1))
        if more <= helpers:
            return helpers
        helpers |= more


def closing_brace(code: str, start: int) -> int:
    depth = 0
    for index in range(start, len(code)):
        depth += {"{": 1, "}": -1}.get(code[index], 0)
        if depth == 0:
            return index
    return len(code)


def first_return_outside_lambdas(code: str, start: int, end: int) -> re.Match | None:
    lambdas = [(found.end() - 1, closing_brace(code, found.end() - 1))
               for found in LAMBDA_BODY.finditer(code, start, end)]
    for found in BARE_RETURN.finditer(code, start, end):
        if not any(first < found.start() < last for first, last in lambdas):
            return found
    return None


def empty_tests(sources: Sources) -> list[tuple[int, str]]:
    """Test cases that can return before their first assertion without saying they skip."""
    calls = re.compile(r"\b(" + "|".join(sorted(skip_helpers(sources))) + r")\s*\(")
    found = []
    for file, code in sources.code.items():
        if not is_test(file):
            continue
        for case in TEST_CASE.finditer(code):
            body = code.find("{", case.end())
            end = closing_brace(code, body)
            early = first_return_outside_lambdas(code, body, end)
            assertion = ASSERTION.search(code, body, end)
            if early and (not assertion or early.start() < assertion.start()) and not calls.search(code, body,
                                                                                                   early.start()):
                found.append((1, f"{file}:{code.count(chr(10), 0, case.start()) + 1}"))
    return found


LIMITS = (
    Limit("longest function (lines)", 80, 150, longest_functions),
    Limit("longest file outside tests (lines)", 800, 800, file_lengths),
    Limit("members of a class", 25, 25, class_members),
    Limit("local includes of a header", 15, 15, header_includes),
    Limit("C++ files in a folder", 40, 40, folder_files),
    Limit("includes of another module's private files", 0, 0, cross_module_includes, count=True),
    Limit("tests that pass without checking anything", 0, 0, empty_tests, count=True),
)


def report(sources: Sources, strict: bool) -> int:
    failed = False
    for limit in LIMITS:
        values = sorted(limit.measure(sources), key=lambda value: -value[0])
        worst = len(values) if limit.count else values[0][0] if values else 0
        over = values if limit.count else [value for value in values if value[0] > limit.warn]
        level = "error" if strict and worst > limit.error else "warning" if worst > limit.warn else "ok"
        failed = failed or level == "error"
        shown = [place if limit.count else f"{value} {place}" for value, place in over[:SHOWN]]
        print(f"{level}: {limit.name}: {worst} (warn above {limit.warn}, error above {limit.error}"
              f"{'' if limit.count else f'; {len(over)} over'}){': ' + '; '.join(shown) if shown else ''}")
    print(f"See {DOC}")
    return 1 if failed else 0


def main(argv: list[str]) -> int:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--root", type=Path, default=Path(__file__).resolve().parents[3])
    parser.add_argument("--strict", action="store_true")
    args = parser.parse_args(argv)
    return report(Sources(args.root), args.strict)


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
