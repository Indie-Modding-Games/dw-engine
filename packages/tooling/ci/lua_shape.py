"""The shape of a Lua source (apps/docs/architecture/modules.md#limits): its functions with their length and the
nesting of their blocks, the same measures cpp_shape.py takes of C++. Comments and strings are blanked first, so every
line keeps its number; a block closes with `end` (or `until`), a function's own blocks do not count its nested
functions.
"""

from __future__ import annotations

import re

from cpp_shape import Function, Shape

COMMENT_OR_TEXT = re.compile(r"--\[(=*)\[.*?\]\1\]|--[^\n]*|\[(=*)\[.*?\]\2\]|\"(?:[^\"\\\n]|\\.)*\"|'(?:[^'\\\n]|\\.)*'",
                             re.S)
WORD = re.compile(r"\b(function|if|do|while|for|repeat|until|end)\b|[\w.:]+")
NAME_AFTER = re.compile(r"\s*([\w.:]+)?\s*\(")
NAME_BEFORE = re.compile(r"(?:local\s+)?([\w.\[\]\"']+)\s*=\s*$")
BLOCKS = ("if", "while", "for", "repeat")


def blank(match: re.Match) -> str:
    return re.sub(r"[^\n]", " ", match.group(0))


def code_of(text: str) -> str:
    return COMMENT_OR_TEXT.sub(blank, text)


def function_name(code: str, start: int, end: int) -> str:
    after = NAME_AFTER.match(code, end)
    if after and after.group(1):
        return after.group(1)
    line_start = code.rfind("\n", 0, start) + 1
    before = NAME_BEFORE.search(code[line_start:start])
    return before.group(1) if before else "(anonymous)"


def shape_of(text: str) -> Shape:
    """Each function's length from its `function` to its `end`, and its deepest if/while/for/repeat nesting."""
    code = code_of(text)
    shape = Shape()
    # One frame per open block: the function it belongs to (None at the top), whether it is a function, and whether
    # it adds a level of nesting to that function.
    frames: list[tuple[Function | None, bool, bool]] = []
    loop_head = 0
    for match in WORD.finditer(code):
        word = match.group(1)
        if word is None:
            continue
        line = code.count("\n", 0, match.start()) + 1
        owner = next((frame[0] for frame in reversed(frames) if frame[1]), None)
        if word == "function":
            function = Function(function_name(code, match.start(), match.end()), line)
            shape.functions.append(function)
            frames.append((function, True, False))
        elif word in ("while", "for"):
            loop_head += 1
            frames.append((owner, False, True))
        elif word == "do":
            if loop_head:
                loop_head -= 1
            else:
                frames.append((owner, False, False))
        elif word in ("if", "repeat"):
            frames.append((owner, False, True))
        elif word in ("end", "until") and frames:
            function, is_function, nests = frames.pop()
            if is_function and function is not None:
                function.length = line - function.line + 1
            elif nests and function is not None:
                depth = sum(1 for frame in frames if frame[0] is function and frame[2]) + 1
                function.nesting = max(function.nesting, depth)
    return shape
