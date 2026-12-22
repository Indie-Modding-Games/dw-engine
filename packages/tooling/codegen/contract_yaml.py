"""The small part of YAML the UI contract's files use (packages/content/packs/ui/contract.yaml), read with the
standard library alone so every build host can generate the contract.

A file holds top-level `key: value` lines and `key:` lines followed by a list. A list item is a scalar
(`- contract/hud.yaml`) or a mapping (`- kind: Setting` and more `key: value` lines indented under it). A value is
a plain word, a double-quoted string with JSON's escapes or a flow list of those (`[8, need]`, read as a list of
strings), which may go on over the next lines until its `]`. Lines starting with `#` are comments.
"""

from __future__ import annotations

import json
import re
from dataclasses import dataclass, field
from pathlib import Path

KEY_VALUE = re.compile(r"^([A-Za-z_][A-Za-z0-9_]*):(?: (.*))?$")
OPEN_LIST = re.compile(r"^ *(?:- )?[A-Za-z_][A-Za-z0-9_]*: \[")
FLOW_ITEM = re.compile(r'\s*("(?:[^"\\]|\\.)*"|[^,\[\]"]+?)\s*(,|$)')


class ContractYamlError(Exception):
    pass


@dataclass
class Reader:
    path: Path
    document: dict = field(default_factory=dict)
    current_list: list | None = None
    current_item: dict | None = None

    def fail(self, number: int, why: str) -> ContractYamlError:
        return ContractYamlError(f"{self.path}:{number}: {why}")

    def scalar(self, number: int, text: str) -> str:
        text = text.strip()
        if text.startswith('"'):
            try:
                value = json.loads(text)
            except json.JSONDecodeError as error:
                raise self.fail(number, f"a quoted value is not closed or has an unknown escape ({error.msg})")
            if not isinstance(value, str):
                raise self.fail(number, "a quoted value is not a string")
            return value
        if not text or text[0] in "'[{&*!|>%@`" or " #" in text:
            raise self.fail(number, f"write {text!r} as a plain word or in double quotes")
        return text

    def value(self, number: int, text: str) -> str | list[str]:
        text = text.strip()
        if not text.startswith("["):
            return self.scalar(number, text)
        if not text.endswith("]"):
            raise self.fail(number, "a flow list is not closed with ]")
        inner, items, position = text[1:-1], [], 0
        while inner.strip() and position < len(inner):
            found = FLOW_ITEM.match(inner, position)
            if found is None:
                raise self.fail(number, "a flow list holds plain words or quoted strings, separated by commas")
            items.append(self.scalar(number, found.group(1)))
            position = found.end()
        return items

    def top_level(self, number: int, line: str) -> None:
        found = KEY_VALUE.match(line)
        if found is None:
            raise self.fail(number, "expected `key: value` or `key:`")
        key, value = found.groups()
        if key in self.document:
            raise self.fail(number, f"{key} is set twice")
        if value is None:
            self.current_list = []
            self.document[key] = self.current_list
        else:
            self.current_list = None
            self.document[key] = self.value(number, value)
        self.current_item = None

    def list_item(self, number: int, text: str) -> None:
        if self.current_list is None:
            raise self.fail(number, "a list item outside a list")
        found = KEY_VALUE.match(text)
        if found is None or found.group(2) is None:
            self.current_item = None
            self.current_list.append(self.scalar(number, text))
            return
        self.current_item = {}
        self.current_list.append(self.current_item)
        self.item_field(number, text)

    def item_field(self, number: int, text: str) -> None:
        found = KEY_VALUE.match(text)
        if self.current_item is None or found is None or found.group(2) is None:
            raise self.fail(number, "expected `key: value` under a list item")
        key, value = found.groups()
        if key in self.current_item:
            raise self.fail(number, f"{key} is set twice in one item")
        self.current_item[key] = self.value(number, value)

    def line(self, number: int, line: str) -> None:
        stripped = line.strip()
        if not stripped or stripped.startswith("#"):
            return
        if "\t" in line:
            raise self.fail(number, "indent with spaces")
        if not line.startswith(" "):
            self.top_level(number, line)
        elif stripped.startswith("- "):
            self.list_item(number, stripped[2:])
        else:
            self.item_field(number, stripped)


def joined(text: str) -> list[tuple[int, str]]:
    """The lines with their numbers, each flow list that goes on over several joined into its first."""
    lines: list[tuple[int, str]] = []
    is_open = False
    for number, line in enumerate(text.splitlines(), start=1):
        line = line.rstrip()
        if is_open:
            lines[-1] = (lines[-1][0], f"{lines[-1][1]} {line.strip()}")
        else:
            lines.append((number, line))
        is_open = OPEN_LIST.search(lines[-1][1]) is not None and not lines[-1][1].endswith("]")
    return lines


def parse(text: str, path: Path) -> dict:
    reader = Reader(path)
    for number, line in joined(text):
        reader.line(number, line)
    return reader.document


def load(path: Path) -> dict:
    return parse(path.read_text(encoding="utf-8"), path)


def quoted(text: str) -> str:
    """A string as this subset writes it: in double quotes, with JSON's escapes."""
    return json.dumps(text, ensure_ascii=False)
