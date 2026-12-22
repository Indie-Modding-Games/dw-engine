"""The typed fields of a UI contract entry (apps/docs/modding/ui-api.md#ids-and-tiers): what a numeric key and a plain
value need beside the name. Every field is optional; read_fields fills in the defaults, so an entry without them stays
valid.
"""

from __future__ import annotations

import re
from dataclasses import dataclass

import contract_yaml

FIELDS = ("id", "index", "number", "unit", "text", "set", "min", "max", "rate", "tiers", "fields")
NUMBERS = ("int", "real", "q16", "q8")
UNITS = ("count", "px", "dp", "percent", "ratio", "seconds", "minutes", "hours", "ticks", "world")
TEXTS = ("key", "enum", "asset", "literal")
RATES = ("frame", "change", "demand")
TIERS = ("T0", "T1", "T2", "T3")
DEMAND_KINDS = ("Query", "Action")
ANY_INDEX = "any"
PLACEHOLDER = re.compile(r"<([a-z]+)>")
NUMBER = re.compile(r"^-?[0-9]+(\.[0-9]+)?$")
SET_NAME = re.compile(r"^[a-z][a-z0-9_]*$")


@dataclass(frozen=True)
class IdSet:
    """The identifiers an <id> placeholder or an enum text takes: a closed list of values, the names of a kind of the
    contract (`of`), or an open set the game interns at start with room for `max` of them."""
    name: str
    values: tuple[str, ...] = ()
    maximum: int = 0

    @property
    def closed(self) -> bool:
        return bool(self.values)

    @property
    def bound(self) -> int:
        return len(self.values) if self.values else self.maximum


@dataclass(frozen=True)
class Fields:
    pinned_id: int | None = None
    index: tuple[str, ...] = ()
    number: str = ""
    unit: str = ""
    text: str = ""
    id_set: str = ""
    minimum: str = ""
    maximum: str = ""
    rate: str = "change"
    tiers: tuple[str, ...] = TIERS


def fail(why: str) -> None:
    raise contract_yaml.ContractYamlError(why)


def whole(where: str, key: str, text: object, low: int = 0) -> int:
    if not isinstance(text, str) or not text.isdigit() or int(text) < low:
        fail(f"{where}: {key} is a whole number of at least {low}, not {text!r}")
    return int(text)


def word_list(where: str, key: str, value: object) -> tuple[str, ...]:
    if not isinstance(value, list) or not value:
        fail(f"{where}: {key} is a flow list such as [a, b]")
    return tuple(value)


def one_of(where: str, key: str, value: object, choices: tuple[str, ...]) -> str:
    if value not in choices:
        fail(f"{where}: {key} is one of {', '.join(choices)}, not {value!r}")
    return value


def read_id_sets(where: str, items: object, names_of_kind) -> dict[str, IdSet]:
    if items is None:
        return {}
    if not isinstance(items, list):
        fail(f"{where}: id_sets is a list of mappings")
    sets: dict[str, IdSet] = {}
    for item in items:
        if not isinstance(item, dict) or not SET_NAME.match(str(item.get("name", ""))) or "summary" not in item:
            fail(f"{where}: an id set has a lowercase name, a summary and values, of or max")
        name, ways = item["name"], [key for key in ("values", "of", "max") if key in item]
        unknown = set(item) - {"name", "summary", "values", "of", "max"}
        if len(ways) != 1 or unknown or name in sets:
            fail(f"{where}: the id set {name} needs one of values, of or max, once, and no other key")
        if "values" in item:
            sets[name] = IdSet(name, word_list(where, f"{name}.values", item["values"]))
        elif "of" in item:
            sets[name] = IdSet(name, tuple(names_of_kind(item["of"])))
        else:
            sets[name] = IdSet(name, maximum=whole(where, f"{name}.max", item["max"], 1))
    return sets


def read_index(where: str, name: str, value: object, sets: dict[str, IdSet]) -> tuple[str, ...]:
    placeholders = PLACEHOLDER.findall(name)
    if any(PLACEHOLDER.search(part) and not PLACEHOLDER.fullmatch(part) for part in name.split(".")):
        fail(f"{where}: a placeholder of {name} is a whole part between dots")
    if value is None:
        return ()
    index = word_list(where, "index", value)
    if len(index) != len(placeholders):
        fail(f"{where}: index has {len(index)} items for the {len(placeholders)} placeholders of {name}")
    for placeholder, item in zip(placeholders, index):
        if item == ANY_INDEX:
            continue
        if placeholder == "n":
            whole(where, "an index of <n>", item, 1)
        elif item not in sets:
            fail(f"{where}: the index of <{placeholder}> names an id set of contract.yaml or is any, not {item!r}")
    return index


def read_number_fields(where: str, value: str, fields: dict) -> dict:
    if value != "Number":
        if any(key in fields for key in ("number", "unit")):
            fail(f"{where}: number and unit are for a Number entry")
        return {}
    for key in ("min", "max"):
        if key in fields and not NUMBER.match(str(fields[key])):
            fail(f"{where}: {key} is a number, not {fields[key]!r}")
    return {"number": one_of(where, "number", fields.get("number", "real"), NUMBERS),
            "unit": one_of(where, "unit", fields["unit"], UNITS) if "unit" in fields else "",
            "minimum": fields.get("min", ""), "maximum": fields.get("max", "")}


def read_text_fields(where: str, value: str, fields: dict, sets: dict[str, IdSet]) -> dict:
    if value != "Text":
        if any(key in fields for key in ("text", "set")):
            fail(f"{where}: text and set are for a Text entry")
        return {}
    text = one_of(where, "text", fields.get("text", "literal"), TEXTS)
    id_set = fields.get("set", "")
    if (text == "enum") != bool(id_set) or (id_set and not sets.get(id_set, IdSet("")).closed):
        fail(f"{where}: an enum text names a closed id set with set:, and only an enum text has one")
    if "min" in fields or ("max" in fields and text != "literal"):
        fail(f"{where}: a Text entry takes only max, the longest literal in bytes")
    return {"text": text, "id_set": id_set,
            "maximum": str(whole(where, "max", fields["max"], 1)) if "max" in fields else ""}


def default_tiers(kind: str, screen_tiers: tuple[str, ...]) -> tuple[str, ...]:
    if screen_tiers:
        return screen_tiers
    return TIERS[1:] if kind in DEMAND_KINDS else TIERS


def read_tiers(where: str, value: object) -> tuple[str, ...]:
    tiers = word_list(where, "tiers", value)
    for tier in tiers:
        one_of(where, "tiers", tier, TIERS)
    return tuple(tier for tier in TIERS if tier in tiers)


def read_fields(where: str, kind: str, name: str, value: str, fields: dict, sets: dict[str, IdSet],
                screen_tiers: tuple[str, ...]) -> Fields:
    limits = {"min", "max"} & set(fields) - ({"max"} if "fields" in fields else set())
    if value not in ("Number", "Text") and limits:
        fail(f"{where}: min and max are for a Number or a Text entry, and max for the rows of a result")
    typed = read_number_fields(where, value, fields) | read_text_fields(where, value, fields, sets)
    return Fields(pinned_id=whole(where, "id", fields["id"], 1) if "id" in fields else None,
                  index=read_index(where, name, fields.get("index"), sets),
                  rate=one_of(where, "rate", fields.get("rate", "demand" if kind in DEMAND_KINDS else "change"),
                              RATES),
                  tiers=read_tiers(where, fields["tiers"]) if "tiers" in fields else default_tiers(kind, screen_tiers),
                  **typed)


def index_bounds(name: str, fields: Fields, sets: dict[str, IdSet]) -> list[int]:
    """The upper bound of each placeholder of a name: its number, its id set's size or room; 0 where undeclared."""
    count = len(PLACEHOLDER.findall(name))
    index = fields.index or (ANY_INDEX,) * count
    return [0 if item == ANY_INDEX else int(item) if item.isdigit() else sets[item].bound for item in index]
