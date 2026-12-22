"""What the text expressions of the C++ and Lua sources can build, for contract_names.py: literals, constants, joins,
format calls, the helpers that return a name and the arguments their callers give them. A part only the running game
knows is ANY, so `std::format("shop.row.{}.name", index)` gives "shop.row.*.name".
"""

from __future__ import annotations

import re
from collections import defaultdict
from dataclasses import dataclass, field
from functools import lru_cache
from itertools import product
from pathlib import Path

from clone_check import without_comments

ANY = "\0"
MAX_DEPTH = 12
MAX_TEXTS = 400
STRING = re.compile(r'"((?:[^"\\\n]|\\.)*)"')
STRINGS = re.compile(r'(?:"(?:[^"\\\n]|\\.)*"\s*)+')
CONSTANT = re.compile(rf"\b([A-Z]\w*)\s*(?:=|\{{)\s*({STRINGS.pattern})")
BRACKET = re.compile(r'"(?:[^"\\\n]|\\.)*"|[()\[\]{}]')
CALL = re.compile(r"([A-Za-z_][\w:.]*)\s*([({])")
IDENTIFIER = re.compile(r"[A-Za-z_]\w*(?:(?:::|\.)\w+)*")
CPP_BODY = re.compile(r"\s*(?:const\s*|noexcept\s*|->[^;{]+)*(?::\s[^;]*?)?\{")
CPP_LAMBDA = re.compile(r"(\w+)\s*=\s*\[[^\]]*\]\s*(?:\(([^;{}]*?)\))?\s*(?:mutable\s*|->[^;{]+)*\{")
LUA_FUNCTION = re.compile(r"^([ \t]*)(?:local\s+)?(?:function\s+([\w.:]+)|([\w.]+)\s*=\s*function)\s*\(([^)]*)\)", re.M)
CPP_NOT_FUNCTIONS = {"if", "for", "while", "switch", "catch", "return"}
CPP_FORMAT = re.compile(r"\{[^{}]*\}")
CPP_RETURN = re.compile(r"\breturn\b([^;]*);")
LUA_RETURN = re.compile(r"\breturn\b([^\n]*(?:\n(?!\s*end\b)[^\n]*)*?)(?=\n\s*end\b|\bend\b|\Z)")
LUA_FORMAT = re.compile(r"%[-+ #0]*\d*(?:\.\d+)?[a-zA-Z]")
WRAPPERS = {"string", "string_view", "move", "tostring", "tonumber", "c_str"}
LUA_DECLARED = re.compile(r"\bfunction\s+(?:\w+[.:])*$")
DECLARED = re.compile(r"(?<![\w.])(?!(?:return|else|co_return)\s)\w[\w:<>&*]*\s+(?:\w+::)*$")
OPEN, CLOSE = "([{", ")]}"


@dataclass(frozen=True)
class Function:
    name: str
    parameters: tuple[str, ...]
    start: int
    end: int
    # Whether only its own file can call it, and the class or the Lua table it belongs to.
    local: bool = False
    owner: str = ""


@dataclass
class Source:
    path: str
    text: str
    functions: list[Function] = field(default_factory=list)

    @property
    def lua(self) -> bool:
        return self.path.endswith(".lua")

    def around(self, position: int) -> list[Function]:
        """The functions the position is in, the innermost first."""
        return sorted((one for one in self.functions if one.start <= position < one.end),
                      key=lambda one: one.end - one.start)


# What a function's parameters are in one call of it: file, start of the function and parameter, with the texts.
Values = dict[tuple[str, int, str], frozenset[str]]


@dataclass(frozen=True)
class Scope:
    source: Source
    position: int
    values: Values = field(default_factory=dict)


class NeedsCaller(Exception):
    """An expression uses a parameter of a function, so its texts depend on who calls it."""

    def __init__(self, source: Source, function: Function) -> None:
        super().__init__(function.name)
        self.source = source
        self.function = function


def closing(text: str, start: int) -> int:
    """The index of the bracket that closes the one at `start`."""
    depth = 0
    for match in BRACKET.finditer(text, start):
        mark = match.group(0)
        depth += (mark in OPEN) - (mark in CLOSE)
        if depth == 0:
            return match.start()
    return len(text)


def split(text: str, separator: str) -> list[str]:
    """The text cut at a separator outside of brackets and strings."""
    parts, begin, index = [], 0, 0
    while index < len(text):
        if text[index] == '"':
            literal = STRING.match(text, index)
            index = literal.end() if literal else index + 1
        elif text[index] in OPEN:
            index = closing(text, index) + 1
        elif text.startswith(separator, index):
            parts.append(text[begin:index])
            index += len(separator)
            begin = index
        else:
            index += 1
    return [part.strip() for part in [*parts, text[begin:]]]


def last_name(name: str) -> str:
    return re.split(r"::|[.:]", name)[-1]


def parameter_names(parameters: str, lua: bool) -> tuple[str, ...]:
    names = []
    for part in split(re.sub(r"<[^<>]*>", "", parameters), ",") if parameters.strip() else []:
        words = re.findall(r"\w+", part if lua else part.split("=")[0])
        names.append(words[-1] if words else "")
    return tuple(names)


def cpp_functions(text: str) -> list[Function]:
    found = []
    unnamed = re.search(r"^namespace \{", text, re.M)
    hidden = closing(text, unnamed.end() - 1) if unnamed else 0
    for match in CALL.finditer(text):
        if match.group(2) == "(" and match.group(1) not in CPP_NOT_FUNCTIONS:
            end = closing(text, match.end() - 1)
            body = CPP_BODY.match(text, end + 1)
            if body:
                parameters, local = text[match.end():end], match.start() < hidden
                found.append(cpp_function(text, match.group(1), parameters, body.end(), local))
    for match in CPP_LAMBDA.finditer(text):
        found.append(cpp_function(text, match.group(1), match.group(2) or "", match.end(), True))
    return found


def cpp_function(text: str, name: str, parameters: str, body: int, local: bool) -> Function:
    return Function(last_name(name), parameter_names(parameters, False), body, closing(text, body - 1), local,
                    name.split("::")[-2] if "::" in name else "")


def lua_functions(text: str) -> list[Function]:
    """A formatted source closes a function with an `end` at the indentation of its first line."""
    found = []
    for match in LUA_FUNCTION.finditer(text):
        rest_of_line = text[match.end():].partition("\n")[0]
        stop = re.compile(r"\bend\b").search(text, match.end(), match.end() + len(rest_of_line)) \
            or re.compile(rf"^{match.group(1)}end\b", re.M).search(text, match.end())
        name = match.group(2) or match.group(3)
        found.append(Function(last_name(name), parameter_names(match.group(4), True), match.end(),
                              stop.start() if stop else len(text), "local" in match.group(0) or "." not in name,
                              re.split(r"[.:]", name)[-2] if re.search(r"[.:]", name) else ""))
    return found


class Sources:
    """The sources of one side, with what their names can be."""

    def __init__(self, files: dict[str, str]) -> None:
        self.sources = []
        self.constants: dict[str, set[tuple[str, str]]] = defaultdict(set)
        self.functions: dict[str, list[tuple[Source, Function]]] = defaultdict(list)
        self.call_places: dict[str, list[tuple[Source, int, int]]] = defaultdict(list)
        self.known_calls: dict[tuple[str, int], list[Values]] = {}
        for path, text in files.items():
            self.add(path, without_comments(path, text))

    def add(self, path: str, text: str) -> None:
        source = Source(path, text)
        source.functions = lua_functions(text) if source.lua else cpp_functions(text)
        self.sources.append(source)
        for function in source.functions:
            self.functions[function.name].append((source, function))
        for name, value in CONSTANT.findall(text):
            self.constants[name].add((path, joined(value)))
        for call in CALL.finditer(text):
            if call.group(2) == "(":
                self.call_places[last_name(call.group(1))].append((source, call.start(), call.end()))

    @lru_cache(maxsize=None)
    def calls(self, name: str) -> list[tuple[Source, int, list[str]]]:
        """The calls of a function by name: source, position and arguments."""
        return [(source, start, split(source.text[inside:closing(source.text, inside - 1)], ","))
                for source, start, inside in self.call_places.get(name, [])]

    def every_text(self, expression: str, scope: Scope) -> set[str]:
        """The texts of an expression for every call of the functions it is in."""
        try:
            return set(self.texts(expression, scope))
        except NeedsCaller as needed:
            found: set[str] = set()
            for values in self.values_given(needed.source, needed.function):
                found |= self.every_text(expression, Scope(scope.source, scope.position, {**scope.values, **values}))
            return found

    def values_given(self, source: Source, function: Function) -> list[Values]:
        """What each call of a function gives its parameters."""
        key = (source.path, function.start)
        if key not in self.known_calls:
            # A function that calls itself adds nothing to what it was given.
            self.known_calls[key] = []
            found = [values for call in self.callers(source, function) for values in self.bound(source, function, *call)]
            unique = [values for index, values in enumerate(found) if values not in found[:index]]
            self.known_calls[key] = unique or [{(*key, name): frozenset({ANY}) for name in function.parameters}]
        return self.known_calls[key]

    def callers(self, source: Source, function: Function) -> list[tuple[Source, int, list[str]]]:
        """The calls of a function: in the function its own is nested in, in its file or in the files that see it."""
        outer = next((one for one in source.around(function.start) if one.start != function.start), None)
        found = []
        for caller, position, arguments in self.calls(function.name):
            whole = CALL.match(caller.text, position).group(1)
            if caller is source:
                fits = whole.split(".")[-1] == function.name and (not outer or outer.start <= position < outer.end)
                fits = fits and (not source.lua or whole == function.name or bool(function.owner))
            else:
                fits = not function.local and sees(caller, whole, source, function)
            if fits and not is_declaration(caller, position):
                found.append((caller, position, arguments))
        return found

    def bound(self, source: Source, function: Function, caller: Source, position: int,
              arguments: list[str], known: Values | None = None) -> list[Values]:
        scope = Scope(caller, position, known or {})
        given = [*arguments, *[""] * len(function.parameters)]
        try:
            return [{(source.path, function.start, name): self.texts(argument, scope)
                     for name, argument in zip(function.parameters, given)}]
        except NeedsCaller as needed:
            return [values for outer in self.values_given(needed.source, needed.function)
                    for values in self.bound(source, function, caller, position, arguments, {**scope.values, **outer})]

    def texts(self, expression: str, scope: Scope, depth: int = 0) -> frozenset[str]:
        """Every text the expression can be; ANY stands for a part the source does not say."""
        expression = expression.strip()
        while expression.startswith("(") and closing(expression, 0) == len(expression) - 1:
            expression = expression[1:-1].strip()
        if depth > MAX_DEPTH or not expression:
            return frozenset({ANY})
        if STRINGS.fullmatch(expression):
            return frozenset({joined(expression)})
        found = self.alternatives(expression, scope, depth)
        found = found or self.join(expression, scope, depth) or self.call(expression, scope, depth)
        if not found and IDENTIFIER.fullmatch(expression):
            found = self.named(last_name(expression), scope, depth)
        return limited(found or {ANY})

    def alternatives(self, expression: str, scope: Scope, depth: int) -> set[str]:
        """The texts of `a and b or c` in Lua and of `a ? b : c` in C++; none for any other expression."""
        if scope.source.lua:
            parts = [split(part, " and ")[-1] for part in split(expression, " or ")]
        else:
            parts = [answer for part in split(expression, "?")[1:] for answer in split(part, " : ")]
        if not parts or parts == [expression]:
            return set()
        return set().union(*(self.texts(part, scope, depth + 1) for part in parts))

    def join(self, expression: str, scope: Scope, depth: int) -> set[str]:
        parts = split(expression, ".." if scope.source.lua else "+")
        if len(parts) < 2:
            return set()
        pieces = limited_product([self.texts(part, scope, depth + 1) for part in parts])
        return {re.sub(f"{ANY}+", ANY, "".join(piece)) for piece in pieces}

    def call(self, expression: str, scope: Scope, depth: int) -> set[str]:
        match = CALL.match(expression)
        if not match or closing(expression, match.end() - 1) != len(expression) - 1:
            return set()
        name = last_name(match.group(1))
        arguments = split(expression[match.end():-1], ",")
        if name == "format" and match.group(2) == "(":
            return self.format(arguments, scope, depth)
        if name in WRAPPERS:
            return set(self.texts(arguments[0], scope, depth + 1))
        return self.returned(name, re.split(r"::|[.:]", match.group(1))[:-1], arguments, scope, depth)

    def format(self, arguments: list[str], scope: Scope, depth: int) -> set[str]:
        found: set[str] = set()
        holes = LUA_FORMAT if scope.source.lua else CPP_FORMAT
        for pattern in self.texts(arguments[0], scope, depth + 1):
            pieces = holes.split(pattern)
            given = [self.texts(argument, scope, depth + 1) for argument in arguments[1:]]
            given += [frozenset({ANY})] * (len(pieces) - 1 - len(given))
            for values in limited_product(given[:len(pieces) - 1]):
                found.add("".join(piece + value for piece, value in zip(pieces, [*values, ""])))
        return found

    def returned(self, name: str, owners: list[str], arguments: list[str], scope: Scope, depth: int) -> set[str]:
        known = [one for one in self.functions.get(name, []) if not one[1].owner or one[1].owner in owners] \
            or self.functions.get(name, [])
        known = [one for one in known if one[0] is scope.source] or (known if len(known) == 1 else [])
        found: set[str] = set()
        for source, function in known:
            given = [*arguments, *[""] * len(function.parameters)]
            values = {**scope.values, **{(source.path, function.start, parameter): self.texts(one, scope, depth + 1)
                                         for parameter, one in zip(function.parameters, given)}}
            for answer in (LUA_RETURN if source.lua else CPP_RETURN).finditer(source.text, function.start, function.end):
                inside = Scope(source, answer.start(), values)
                found |= self.texts(answer.group(1), inside, depth + 1)
        return found

    def named(self, name: str, scope: Scope, depth: int) -> set[str]:
        source = scope.source
        for function in source.around(scope.position):
            value = last_definition(source, name, function, scope.position)
            if value:
                return set(self.texts(value[1], Scope(source, value[0], scope.values), depth + 1))
            if name in function.parameters:
                key = (source.path, function.start, name)
                if key not in scope.values:
                    raise NeedsCaller(source, function)
                return set(scope.values[key])
        value = last_definition(source, name, None, scope.position)
        if value:
            return set(self.texts(value[1], Scope(source, value[0]), depth + 1))
        # The project writes its constants in PascalCase; anything else here is a loop's variable.
        constants = self.constants.get(name, set())
        return ({value for path, value in constants if path == source.path}
                or {value for _, value in constants})


def is_declaration(source: Source, position: int) -> bool:
    """Whether the name at a position is a function's declaration instead of a call: a type or `function` is before."""
    before = source.text[max(0, position - 60):position]
    return (LUA_DECLARED if source.lua else DECLARED).search(before) is not None


def sees(caller: Source, whole: str, source: Source, function: Function) -> bool:
    """Whether a call in another file, written `whole`, can be the function's."""
    if source.lua:
        full = f"{function.owner}.{function.name}"
        return whole == full or f"local {whole} = {full}" in caller.text
    shadowed = any(one.name == function.name for one in caller.functions)
    return not shadowed and (not function.owner or re.search(rf"\b{function.owner}\b", caller.text) is not None)


def last_definition(source: Source, name: str, function: Function | None, end: int) -> tuple[int, str] | None:
    """The last value a function gives a local name before a position, or its file without one."""
    begin = function.start if function else 0
    head = rf"\blocal\s+{name}\s*=\s*" if source.lua else rf"[\w>&*]\s+{name}\s*(?:=\s*|(?=\{{))"
    found = None
    for match in re.compile(head).finditer(source.text, begin, end):
        around = source.around(match.start())
        if around[:1] == ([function] if function else []):
            found = match
    if not found:
        return None
    start = found.end()
    if source.lua:
        return found.start(), source.text[start:lua_statement_end(source.text, start)]
    if source.text[start] == "{":
        return found.start(), source.text[start + 1:closing(source.text, start)]
    return found.start(), split_first(source.text[start:start + 2000], ";")


def split_first(text: str, separator: str) -> str:
    return split(text, separator)[0] if separator in text else text


def lua_statement_end(text: str, start: int) -> int:
    index = start
    while index < len(text) and text[index] != "\n":
        index = closing(text, index) + 1 if text[index] in OPEN else index + 1
        if text[index:index + 1] == "\n" and re.match(r"\n\s*(\.\.|or\b|and\b)", text[index:index + 80]):
            index += 1
    return index


def joined(literals: str) -> str:
    return "".join(STRING.findall(literals))


def limited(texts: set[str] | frozenset[str]) -> frozenset[str]:
    return frozenset(texts) if len(texts) <= MAX_TEXTS else frozenset({ANY})


def limited_product(parts: list[frozenset[str]]) -> list[tuple[str, ...]]:
    count = 1
    for part in parts:
        count *= len(part)
    return list(product(*parts)) if count <= MAX_TEXTS else [(ANY,) * len(parts)]


def read_sources(root: Path, paths: list[str]) -> Sources:
    return Sources({path: (root / path).read_text(encoding="utf-8") for path in paths})
