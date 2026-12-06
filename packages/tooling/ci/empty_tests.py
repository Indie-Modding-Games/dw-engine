"""Test cases that pass without checking anything: they can return before their first assertion without saying they
skip (apps/docs/architecture/modules.md). Reads C++ with its comments and strings blanked.
"""

from __future__ import annotations

import re

TEST_CASE = re.compile(r"\bTEST_CASE(?:_FIXTURE)?\s*\(")
ASSERTION = re.compile(r"\b(?:CHECK|REQUIRE|WARN|FAIL)\w*\s*\(")
BARE_RETURN = re.compile(r"\breturn\s*;")
LAMBDA_BODY = re.compile(r"\]\s*(?:\([^()]*(?:\([^()]*\)[^()]*)*\))?\s*(?:mutable\s*)?(?:->\s*[\w:<>]+\s*)?\{")
BODY = re.compile(r"(\w+)\s*\([^;{}]*\)\s*(?:const\s*)?\{")
SKIP_HELPERS = ("skipCase",)
NOT_A_HELPER = {"if", "for", "while", "switch", "catch", "TEST_CASE", "TEST_CASE_FIXTURE", "SUBCASE"}


def closing_brace(code: str, start: int) -> int:
    depth = 0
    for index in range(start, len(code)):
        depth += {"{": 1, "}": -1}.get(code[index], 0)
        if depth == 0:
            return index
    return len(code)


def callers(code: str, calls: re.Pattern) -> set[str]:
    """The functions of code whose body calls one of calls."""
    found = set()
    for body in BODY.finditer(code):
        end = closing_brace(code, body.end() - 1)
        if body.group(1) not in NOT_A_HELPER and calls.search(code, body.end(), end):
            found.add(body.group(1))
    return found


def skip_helpers(test_code: dict[str, str]) -> set[str]:
    """The skip helpers of the tests, and the fixtures that call them, to a fixed point."""
    helpers = set(SKIP_HELPERS)
    while True:
        calls = re.compile(r"\b(" + "|".join(sorted(helpers)) + r")\s*\(")
        more = set().union(*(callers(code, calls) for code in test_code.values()))
        if more <= helpers:
            return helpers
        helpers |= more


def first_return_outside_lambdas(code: str, start: int, end: int) -> re.Match | None:
    lambdas = [(found.end() - 1, closing_brace(code, found.end() - 1))
               for found in LAMBDA_BODY.finditer(code, start, end)]
    for found in BARE_RETURN.finditer(code, start, end):
        if not any(first < found.start() < last for first, last in lambdas):
            return found
    return None


def is_empty(code: str, case: re.Match, calls: re.Pattern) -> bool:
    body = code.find("{", case.end())
    end = closing_brace(code, body)
    early = first_return_outside_lambdas(code, body, end)
    if not early or calls.search(code, body, early.start()):
        return False
    assertion = ASSERTION.search(code, body, end)
    return not assertion or early.start() < assertion.start()


def empty_tests(test_code: dict[str, str]) -> list[str]:
    """file:line of each empty test case."""
    calls = re.compile(r"\b(" + "|".join(sorted(skip_helpers(test_code))) + r")\s*\(")
    return [f"{file}:{code.count(chr(10), 0, case.start()) + 1}" for file, code in test_code.items()
            for case in TEST_CASE.finditer(code) if is_empty(code, case, calls)]
