"""The typed result of a query or an action of the UI contract (apps/docs/modding/ui-api.md#results): the fields of
the table it gives back, written in the entry as `fields: [empty:bool, count:int, notice?.key:key, members*4.name:text]`
and, when it gives a list of such rows, `max: 8` (or any). A field is a path and a type. A part of a path may end in
`*N` (a list of at most N), `*any` (a list without a stated limit) or `*0-N` (a list whose first index is 0, up to N),
then in `?` (it may be missing). The type is bool, int, real, text, key (a text key), asset, any or a closed id set.
"""

from __future__ import annotations

import json
import re
from dataclasses import dataclass

import contract_fields
import contract_yaml

TYPES = {"bool": "BOOL", "int": "INT", "real": "F64", "text": "STR", "key": "TEXTKEY", "asset": "ASSET", "any": "ANY"}
PART = re.compile(r"^([a-z][a-z0-9_]*)(?:\*(any|0-[0-9]+|[0-9]+))?(\?)?$")
MOST = 0xFFFF
# The indexes a dwe_ui_key has: one for each list around a value.
DEEPEST = 3
FLAGS = {"OPTIONAL": 1, "LIST": 2, "FROM_ZERO": 4}
CPP_KINDS = {"BOOL": "Boolean", "INT": "Number", "F64": "Number", "ANY": "Any", "TABLE": "Table"}


@dataclass(frozen=True)
class Field:
    name: str
    kind: str
    id_set: str = ""
    optional: bool = False
    many: bool = False
    room: int = 0
    from_zero: bool = False
    fields: tuple["Field", ...] = ()

    @property
    def flags(self) -> int:
        return (self.optional * FLAGS["OPTIONAL"] | self.many * FLAGS["LIST"]
                | self.from_zero * FLAGS["FROM_ZERO"])


@dataclass(frozen=True)
class Result:
    fields: tuple[Field, ...]
    optional: bool = False
    many: bool = False
    room: int = 0

    @property
    def flags(self) -> int:
        return self.optional * FLAGS["OPTIONAL"] | self.many * FLAGS["LIST"]


# The table every event gives, one set of fields for them all.
EVENT = Result((Field("version", "INT"), Field("name", "STR"), Field("value", "ANY")))


def fail(why: str) -> None:
    raise contract_yaml.ContractYamlError(why)


def room_of(where: str, text: str) -> int:
    """The most items of a list as its field says it; 0 when it has no stated limit."""
    if text == contract_fields.ANY_INDEX:
        return 0
    room = contract_fields.whole(where, "the most items of a list", text.removeprefix("0-"), 1)
    room += text.startswith("0-")
    if room > MOST:
        fail(f"{where}: a list holds at most {MOST} items")
    return room


def field_of(where: str, part: str, kind: str, id_set: str, fields: tuple[Field, ...]) -> Field:
    found = PART.match(part)
    if found is None:
        fail(f"{where}: {part!r} is a lowercase name, maybe with *N, *any or *0-N and ?")
    name, items, optional = found.groups()
    return Field(name, kind, id_set, bool(optional), bool(items), room_of(f"{where}: {part}", items) if items else 0,
                 bool(items) and items.startswith("0-"), fields)


def leaf(where: str, part: str, type_name: str, sets: dict) -> Field:
    if type_name in TYPES:
        return field_of(where, part, TYPES[type_name], "", ())
    if type_name in sets and sets[type_name].closed:
        return field_of(where, part, "ENUM", type_name, ())
    fail(f"{where}: {part} has the type {type_name!r}; types are {', '.join(TYPES)} or a closed id set")


def record(where: str, rows: list[tuple[list[str], str]], sets: dict) -> tuple[Field, ...]:
    """The fields of one record: rows sharing their first part are a record of their own."""
    groups: dict[str, list[tuple[list[str], str]]] = {}
    for path, type_name in rows:
        groups.setdefault(path[0], []).append((path[1:], type_name))
    fields = []
    for part, inner in groups.items():
        if all(path for path, _ in inner):
            fields.append(field_of(where, part, "TABLE", "", record(f"{where}: {part}", inner, sets)))
        elif len(inner) == 1:
            fields.append(leaf(where, part, inner[0][1], sets))
        else:
            fail(f"{where}: the field {part} is set twice")
    names = [found.name for found in fields]
    if len(set(names)) != len(names):
        fail(f"{where}: a field is written in two ways; repeat its *N and ? on every line")
    return tuple(fields)


def lists_around(fields: tuple[Field, ...]) -> int:
    """The most lists around a value of these fields."""
    return max((found.many + lists_around(found.fields) for found in fields), default=0)


def read_result(where: str, kind: str, value: str, signature: str, fields: dict, sets: dict) -> Result | None:
    demanded = kind in contract_fields.DEMAND_KINDS and value == "Table"
    if not demanded:
        if "fields" in fields:
            fail(f"{where}: fields are for a query or an action that gives a Table")
        return None
    if "fields" not in fields:
        fail(f"{where}: a {kind} that gives a Table says its fields, such as fields: [name:text, count:int]")
    rows = []
    for item in contract_fields.word_list(where, "fields", fields["fields"]):
        path, colon, type_name = item.rpartition(":")
        if not colon:
            fail(f"{where}: {item!r} lacks its type (name:text)")
        rows.append((path.split("."), type_name))
    most = fields.get("max")
    found = record(where, rows, sets)
    if (most is not None) + lists_around(found) > DEEPEST:
        fail(f"{where}: a value is in at most {DEEPEST} lists, one inside the other")
    return Result(found, signature.rstrip().endswith("?"), most is not None,
                  room_of(where, most) if most is not None else 0)


def flattened(results: list[tuple[int, Result]]) -> tuple[list[tuple[int, Result, int]], list[tuple[Field, int]]]:
    """Every result with where its fields start, and all their fields, each with where its own start; the fields of a
    record are next to each other, and the events share theirs."""
    heads: list[tuple[int, Result, int]] = []
    placed: list[Field] = []
    first: list[int] = []

    def place(fields: tuple[Field, ...]) -> int:
        start = len(placed)
        placed.extend(fields)
        first.extend([0] * len(fields))
        return start

    event_fields: int | None = None
    for entry_id, result in results:
        if result is EVENT and event_fields is not None:
            heads.append((entry_id, result, event_fields))
            continue
        at = place(result.fields)
        if result is EVENT:
            event_fields = at
        heads.append((entry_id, result, at))
        while at < len(placed):
            if placed[at].fields:
                first[at] = place(placed[at].fields)
            at += 1
    return heads, list(zip(placed, first))


@dataclass(frozen=True)
class CTables:
    """The arrays of the generated C table and the members of dwe_ui_contract that point at them."""
    arrays: str
    members: str


def c_tables(results: list[tuple[int, Result]], set_order: list[str]) -> CTables:
    if not results:
        return CTables("", "0, nullptr, 0, nullptr")
    heads, placed = flattened(results)
    rows = "".join(f"    {{{entry_id}, {result.room}, {first}, {len(result.fields)}, {result.flags}, {{0, 0, 0}}}},\n"
                   for entry_id, result, first in heads)
    fields = "".join(f"    {{{json.dumps(found.name)}, DWE_UI_V_{found.kind}, {found.flags}, "
                     f"{set_order.index(found.id_set) + 1 if found.id_set else 0}, 0, {found.room}, {first}, "
                     f"{len(found.fields)}, 0}},\n" for found, first in placed)
    return CTables(f"constexpr dwe_ui_result Results[]{{\n{rows}}};\n\n"
                   f"constexpr dwe_ui_result_field ResultFields[]{{\n{fields}}};\n\n",
                   f"{len(heads)}, Results, {len(placed)}, ResultFields")


def type_name(name: str) -> str:
    """The type of a query's rows: BagSlot for bag.slot."""
    return "".join(part[:1].upper() + part[1:] for part in re.split(r"[._]", name))


def cpp_flags(found: Field | Result) -> str:
    named = (("optional", found.optional), ("list", found.many), ("fromZero", getattr(found, "from_zero", False)))
    parts = [f".{name} = true" for name, on in named if on] + ([f".room = {found.room}"] if found.room else [])
    return "".join(f", {part}" for part in parts)


def cpp_array(name: str) -> str:
    return f"{type_name(name)}Fields"


def cpp_fields(name: str, result: Result) -> str:
    """The arrays of a result's records, the inner ones first."""
    return cpp_record(name, result.fields)


def cpp_record(name: str, fields: tuple[Field, ...]) -> str:
    inner = "".join(cpp_record(f"{name}.{found.name}", found.fields) for found in fields if found.fields)
    rows = "".join(cpp_field(name, found) for found in fields)
    return f"{inner}constexpr std::array<UiResultField, {len(fields)}> {cpp_array(name)}{{{{\n{rows}}}}};\n"


def cpp_field(name: str, found: Field) -> str:
    whole = ", .whole = true" if found.kind == "INT" else ""
    inner = f", .fields = {cpp_array(f'{name}.{found.name}')}" if found.fields else ""
    return (f"    {{.name = {json.dumps(found.name)}, .value = UiValueKind::{CPP_KINDS.get(found.kind, 'Text')}"
            f"{whole}{cpp_flags(found)}{inner}}},\n")


def cpp_result(name: str, result: Result) -> str:
    return f"{{.fields = {cpp_array(name)}{cpp_flags(result)}}}"
