"""The part of YAML the network schema (packages/protocol/netplay.yaml) uses, read with the standard library alone so
every build host can generate the protocol.

Blocks only, indented with spaces: mappings (`key: value`, or `key:` followed by a more indented block), sequences
(`- value`, or `- key: value` opening a mapping whose next keys line up with the first), flow sequences of scalars
(`[a, b]`) and folded text (`key: >` followed by more indented lines, joined with spaces). A scalar is a plain word or
a double-quoted string with JSON's escapes. `#` starts a comment at the start of a line or after a space, except in
folded text.
Mappings keep their order.
"""

from __future__ import annotations

import json
import re
from dataclasses import dataclass
from pathlib import Path

KEY = re.compile(r"^([A-Za-z_][A-Za-z0-9_.]*):(?:\s+(.*))?$")


class SchemaYamlError(Exception):
    pass


@dataclass
class Line:
    number: int
    indent: int
    text: str
    raw: str


def without_comment(text: str) -> str:
    quoted = False
    for at, char in enumerate(text):
        if char == '"' and (at == 0 or text[at - 1] != "\\"):
            quoted = not quoted
        elif char == "#" and not quoted and (at == 0 or text[at - 1] == " "):
            return text[:at].rstrip()
    return text.rstrip()


def scalar(text: str, line: Line, path: Path):
    text = text.strip()
    if text.startswith('"'):
        try:
            return json.loads(text)
        except json.JSONDecodeError as error:
            raise SchemaYamlError(f"{path}:{line.number}: a quoted value is not closed ({error.msg})") from error
    if text.startswith("["):
        if not text.endswith("]"):
            raise SchemaYamlError(f"{path}:{line.number}: a flow list is not closed")
        inner = text[1:-1].strip()
        return [scalar(item, line, path) for item in inner.split(",")] if inner else []
    return text


class Reader:
    def __init__(self, lines: list[Line], path: Path) -> None:
        self.lines = lines
        self.path = path
        self.at = 0

    def fail(self, line: Line, why: str) -> SchemaYamlError:
        return SchemaYamlError(f"{self.path}:{line.number}: {why}")

    def peek(self) -> Line | None:
        while self.at < len(self.lines) and not self.lines[self.at].text:
            self.at += 1
        return self.lines[self.at] if self.at < len(self.lines) else None

    def peek_raw(self) -> Line | None:
        return self.lines[self.at] if self.at < len(self.lines) else None

    def block(self, indent: int):
        line = self.peek()
        if line is None or line.indent < indent:
            raise self.fail(line or self.lines[-1], "expected a block")
        if line.text.startswith("- ") or line.text == "-":
            return self.sequence(line.indent)
        return self.mapping(line.indent)

    def folded(self, indent: int) -> str:
        parts = []
        while (line := self.peek_raw()) is not None and line.indent > indent:
            parts.append(line.raw)
            self.at += 1
        return " ".join(parts)

    def flow_lines(self, indent: int, opening: Line) -> list[str]:
        parts = []
        while (line := self.peek()) is not None and line.indent > indent:
            parts.append(line.text)
            self.at += 1
            if line.text.endswith("]"):
                return parts
        raise self.fail(opening, "a flow list is not closed")

    def value_after_key(self, key_indent: int, rest: str | None, line: Line):
        if rest == ">":
            return self.folded(key_indent)
        if rest is not None and rest.startswith("[") and not rest.endswith("]"):
            rest = " ".join([rest, *self.flow_lines(key_indent, line)])
        if rest is not None:
            return scalar(rest, line, self.path)
        following = self.peek()
        if following is None or following.indent <= key_indent:
            raise self.fail(line, "a key without a value or a block under it")
        return self.block(following.indent)

    def entry(self, mapping: dict, text: str, indent: int, line: Line) -> None:
        found = KEY.match(text)
        if found is None:
            raise self.fail(line, "expected `key: value` or `key:`")
        key, rest = found.groups()
        if key in mapping:
            raise self.fail(line, f"{key} is set twice")
        self.at += 1
        mapping[key] = self.value_after_key(indent, rest, line)

    def mapping(self, indent: int) -> dict:
        result: dict = {}
        while (line := self.peek()) is not None and line.indent == indent and not line.text.startswith("- "):
            self.entry(result, line.text, indent, line)
        return result

    def sequence(self, indent: int) -> list:
        result = []
        while (line := self.peek()) is not None and line.indent == indent and line.text.startswith("- "):
            result.append(self.item(line, indent))
        return result

    def item(self, line: Line, indent: int):
        text = line.text[2:].strip()
        if KEY.match(text) is None:
            self.at += 1
            return scalar(text, line, self.path)
        inner = indent + 2
        item: dict = {}
        self.entry(item, text, inner, line)
        while (next_line := self.peek()) is not None and next_line.indent == inner:
            if next_line.text.startswith("- "):
                raise self.fail(next_line, "a list item where a key was expected")
            self.entry(item, next_line.text, inner, next_line)
        return item


def parse(text: str, path: Path):
    lines = []
    for number, raw in enumerate(text.splitlines(), start=1):
        if "\t" in raw:
            raise SchemaYamlError(f"{path}:{number}: indent with spaces")
        if raw.strip():
            lines.append(Line(number, len(raw) - len(raw.lstrip(" ")), without_comment(raw).strip(), raw.strip()))
    if not any(line.text for line in lines):
        return {}
    reader = Reader(lines, path)
    document = reader.block(reader.peek().indent)
    if reader.peek() is not None:
        raise reader.fail(reader.peek(), "this line is not under the block above it")
    return document


def load(path: Path):
    return parse(path.read_text(encoding="utf-8"), path)
