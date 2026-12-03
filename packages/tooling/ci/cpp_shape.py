"""The shape of a C++ source read by its braces (apps/docs/architecture/modules.md#limits): its functions with their
length, nesting and cognitive complexity, its classes with their members, its mutable statics and globals and its
literal tables. Comments, strings and preprocessor lines are blanked first, so every line keeps its number.
"""

from __future__ import annotations

import re
from dataclasses import dataclass, field

COMMENT_OR_TEXT = re.compile(r'//[^\n]*|/\*.*?\*/|R"(\w*)\(.*?\)\1"|"(?:[^"\\\n]|\\.)*"|\'(?:[^\'\\\n]|\\.)*\'', re.S)
PREPROCESSOR = re.compile(r"^[ \t]*#(?:[^\n]*\\\n)*[^\n]*", re.M)
CLASS_HEAD = re.compile(r"\b(class|struct)\s+(?:\[\[[^\]]*\]\]\s*)?(\w+)[^;{()]*$")
NOT_A_FUNCTION = re.compile(r"\b(if|for|while|switch|catch|return|namespace|class|struct|enum|union)\b|=\s*$"
                            r"|\[[^\]]*\]\s*(?:\([^)]*\))?\s*(?:mutable\s*)?(?:->[^{]*)?$")
FUNCTION_TAIL = re.compile(r"\)\s*(?:const|noexcept(?:\([^)]*\))?|override|final|mutable|->[^{;]+|&|&&|\s)*$"
                           r"|\)\s*:\s*[^;{]*$")
FUNCTION_NAME = re.compile(r"(\w+)\s*\([^()]*(?:\([^()]*\)[^()]*)*\)\s*(?:const\s*)?(?:noexcept\s*)?(?:->[^{]*)?$")
ACCESS = re.compile(r"^\s*(public|private|protected)\s*:\s*")
NOT_A_MEMBER = ("using", "friend", "static_assert", "template")
SCOPE_HEAD = re.compile(r"^(?:inline\s+)?namespace\b|^extern\b")
CONSTANT = re.compile(r"\b(?:const|constexpr)\b")
STATIC_HEAD = re.compile(r"^(?:static|thread_local)\b")
NOT_A_VARIABLE = re.compile(r"^(?:using|typedef|template|class|struct|enum|union|namespace|friend|static_assert|extern"
                            r"|return|concept)\b|\(|\boperator\b")
VARIABLE = re.compile(r"^(?:(?:static|inline|thread_local|constinit)\s+)*[\w:][\w:<>,\s*&]*[\s*&]+[\w:]+\s*"
                      r"(?:\[[^\]]*\]\s*)?(?:=[\s\S]*)?$")
TOKEN = re.compile(r"\belse\s+if\b|\b(?:if|else|for|while|do|switch|catch|try)\b|\?|&&|\|\||[;{}()]")
CONTROL = ("if", "for", "while", "do", "switch", "catch", "try", "else")
LAMBDA_HEAD = re.compile(r"\]\s*(?:\([^{}]*\))?\s*(?:mutable\s*)?(?:noexcept\s*)?(?:->[^{};]*)?$")
TABLE_ROWS = 20


@dataclass
class Function:
    name: str
    line: int
    length: int = 0
    nesting: int = 0
    cognitive: int = 0


@dataclass
class Frame:
    kind: str
    name: str
    line: int
    start: int


@dataclass
class Shape:
    functions: list[Function] = field(default_factory=list)
    classes: list[tuple[str, int, int]] = field(default_factory=list)
    statics: list[int] = field(default_factory=list)
    tables: list[tuple[int, int]] = field(default_factory=list)


def blank(match: re.Match) -> str:
    return re.sub(r"[^\n]", " ", match.group(0))


def code_of(text: str) -> str:
    return PREPROCESSOR.sub(blank, COMMENT_OR_TEXT.sub(blank, text))


def frame_of(head: str, line: int, start: int, stack: list[Frame]) -> Frame:
    """What a brace opens, from the statement before it."""
    if any(frame.kind == "function" for frame in stack):
        return Frame("table" if head.endswith("=") else "inner", "", line, start)
    found = CLASS_HEAD.search(head)
    if found and "(" not in head:
        return Frame("class", found.group(2), line, start)
    if SCOPE_HEAD.search(head):
        return Frame("scope", "", line, start)
    if FUNCTION_TAIL.search(head) and not NOT_A_FUNCTION.search(head.split("(", 1)[0] + "("):
        name = FUNCTION_NAME.search(head)
        return Frame("function", name.group(1) if name else "?", line, start)
    table = head.endswith("=") or (VARIABLE.match(head) and not NOT_A_VARIABLE.search(head))
    return Frame("table" if table else "inner", "", line, start)


def is_mutable_static(head: str, stack: list[Frame]) -> bool:
    """A function's static or thread_local that is not const, or a variable of a namespace that is not."""
    if not head or CONSTANT.search(head):
        return False
    if any(frame.kind == "function" for frame in stack):
        return bool(STATIC_HEAD.match(head))
    at_namespace = all(frame.kind == "scope" for frame in stack)
    return at_namespace and not NOT_A_VARIABLE.search(head.split("=", 1)[0]) and bool(VARIABLE.match(head))


def body_metrics(code: str, start: int, end: int) -> tuple[int, int]:
    """The deepest nesting of control blocks and lambdas in a function body, and its cognitive complexity."""
    reader = BodyReader(code, start)
    for token in TOKEN.finditer(code, start + 1, end):
        reader.read(token)
    return reader.deepest, reader.cognitive


class BodyReader:
    def __init__(self, code: str, start: int):
        self.code = code
        self.nests: list[bool] = []
        self.deepest = self.cognitive = self.parens = 0
        self.pending = False
        self.last_operator, self.boundary = "", start

    def read(self, token: re.Match) -> None:
        word = token.group(0)
        if word in "()":
            self.parens += 1 if word == "(" else -1
        elif word in ("&&", "||"):
            self.cognitive += word != self.last_operator
            self.last_operator = word
        elif word != ";" or self.parens <= 0:
            self.structure(word, token)

    def structure(self, word: str, token: re.Match) -> None:
        if word == "{":
            head = self.code[self.boundary:token.start()].strip()
            self.nests.append(self.pending or bool(LAMBDA_HEAD.search(head)))
        elif word == "}" and self.nests:
            self.nests.pop()
        nesting = sum(self.nests)
        after_brace = previous_char(self.code, token.start()) == "}"
        self.cognitive += increment(word, nesting, after_brace)
        self.pending = word.split()[0] in CONTROL or (self.pending and word not in ";{}")
        self.deepest = max(self.deepest, nesting)
        if word in ";{}":
            self.last_operator, self.boundary, self.parens = "", token.end(), 0


def previous_char(code: str, index: int) -> str:
    while index > 0 and code[index - 1].isspace():
        index -= 1
    return code[index - 1] if index > 0 else ""


def increment(word: str, nesting: int, after_brace: bool) -> int:
    if word.startswith("else"):
        return 1
    if word == "while" and after_brace:
        return 0
    return 1 + nesting if word in ("if", "for", "while", "do", "switch", "catch", "?") else 0


class Scanner:
    def __init__(self, code: str):
        self.code = code
        self.shape = Shape()
        self.stack: list[Frame] = []
        self.members: list[int] = []

    def run(self) -> Shape:
        statement_start, line = 0, 1
        for index, char in enumerate(self.code):
            if char == "\n":
                line += 1
            if char not in "{};":
                continue
            head = ACCESS.sub("", self.code[statement_start:index]).strip()
            if char != "}" and is_mutable_static(head, self.stack):
                self.shape.statics.append(line - head.count("\n"))
            {"{": self.open, "}": self.close, ";": self.statement}[char](head, line, index)
            statement_start = index + 1
        return self.shape

    def open(self, head: str, line: int, index: int) -> None:
        frame = frame_of(head, line, index, self.stack)
        if self.stack and self.stack[-1].kind == "class" and frame.kind == "function":
            self.members[-1] += 1
        if frame.kind == "class":
            self.members.append(0)
        self.stack.append(frame)

    def close(self, _head: str, line: int, index: int) -> None:
        if not self.stack:
            return
        frame = self.stack.pop()
        if frame.kind == "function" and not any(outer.kind == "function" for outer in self.stack):
            nesting, cognitive = body_metrics(self.code, frame.start, index)
            self.shape.functions.append(Function(frame.name, frame.line, line - frame.line + 1, nesting, cognitive))
        elif frame.kind == "class":
            self.shape.classes.append((frame.name, frame.line, self.members.pop()))
        elif frame.kind == "table" and line - frame.line - 1 > TABLE_ROWS and not self.in_table():
            self.shape.tables.append((frame.line, line - frame.line - 1))

    def statement(self, head: str, _line: int, _index: int) -> None:
        if self.stack and self.stack[-1].kind == "class" and head and not head.startswith(NOT_A_MEMBER):
            self.members[-1] += 1

    def in_table(self) -> bool:
        return any(frame.kind == "table" for frame in self.stack)


def shape_of(text: str) -> Shape:
    return Scanner(code_of(text)).run()
