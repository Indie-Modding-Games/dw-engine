"""The network schema (packages/protocol/netplay.yaml) as the generators read it: each protocol's constants, aliases,
enums, unions and structs with their fields' types and attributes, checked and in declaration order.
"""

from __future__ import annotations

import re
from dataclasses import dataclass, field
from pathlib import Path

import schema_yaml

PRIMITIVES = {
    "u8": "std::uint8_t", "u16": "std::uint16_t", "u32": "std::uint32_t", "u64": "std::uint64_t",
    "i8": "std::int8_t", "i16": "std::int16_t", "i32": "std::int32_t", "i64": "std::int64_t",
    "bool": "bool", "text": "std::string", "bytes": "net::Bytes", "bits": "std::vector<bool>",
}
INTEGERS = {"u8", "u16", "u32", "u64", "i8", "i16", "i32", "i64"}
FLAGS = {"nonempty", "coord", "player", "guest", "unique"}
VALUED = {"init", "count", "items", "len", "min", "max", "below", "unique", "none", "always", "when", "since", "wire"}
CONTAINER_OWN = {"nonempty", "unique", "items", "count", "init", "when", "since", "wire"}
TYPE = re.compile(r"^(\w+)(?:<(.+)>)?$")


class SchemaError(Exception):
    pass


@dataclass
class Type:
    """A field's type: a primitive, a named type, or list/array/optional/variant of another."""

    kind: str
    name: str = ""
    element: Type | None = None
    size: str = ""

    def named(self) -> set[str]:
        found = {self.name} if self.kind == "named" else set()
        return found | (self.element.named() if self.element else set())


@dataclass
class Field:
    name: str
    type: Type
    attrs: dict[str, str]
    doc: str = ""


@dataclass
class Struct:
    name: str
    fields: list[Field]
    doc: str = ""
    kind: str = ""
    kind_name: str = ""
    check: bool = False
    datagram: bool = False
    feature: str = ""
    trim: bool = False
    tail_when: str = ""
    samples: dict[str, str] = field(default_factory=dict)


@dataclass
class Alias:
    name: str
    type: Type
    attrs: dict[str, str]
    doc: str = ""


@dataclass
class Enum:
    name: str
    values: list[str]
    doc: str = ""
    notes: dict[str, str] = field(default_factory=dict)


@dataclass
class Constant:
    name: str
    type: str
    value: str
    doc: str = ""


@dataclass
class Union:
    name: str
    members: list[str]
    doc: str = ""


@dataclass
class Protocol:
    name: str
    namespace: str
    header: str
    describe: str
    first_kind: str
    last_kind: str
    version: str
    doc: str
    history: str
    constants: list[Constant]
    aliases: dict[str, Alias]
    enums: dict[str, Enum]
    unions: dict[str, Union]
    structs: dict[str, Struct]
    messages: list[str]
    features: list[str] = field(default_factory=list)

    def struct(self, name: str) -> Struct:
        return self.structs[name]

    def message_structs(self) -> list[Struct]:
        return [self.structs[name] for name in self.messages]

    def resolve(self, type_: Type) -> tuple[Type, dict[str, str]]:
        """The type behind an alias, with the alias's attributes."""
        attrs: dict[str, str] = {}
        while type_.kind == "named" and type_.name in self.aliases:
            alias = self.aliases[type_.name]
            attrs = {**alias.attrs, **attrs}
            type_ = alias.type
        return type_, attrs


@dataclass
class RecordField:
    name: str
    type: str
    choices: list[str]
    doc: str = ""
    named: str = ""


@dataclass
class Record:
    name: str
    fields: list[RecordField]
    doc: str = ""


@dataclass
class Schema:
    protocols: dict[str, Protocol]
    records: list[Record]


def split_top(text: str) -> list[str]:
    parts, depth, start = [], 0, 0
    for at, char in enumerate(text):
        depth += {"<": 1, ">": -1}.get(char, 0)
        if char == "," and depth == 0:
            parts.append(text[start:at].strip())
            start = at + 1
    parts.append(text[start:].strip())
    return parts


def parse_type(text: str) -> Type:
    found = TYPE.match(text)
    if found is None:
        raise SchemaError(f"unknown type {text!r}")
    head, inner = found.groups()
    if inner is None:
        return Type("primitive", head) if head in PRIMITIVES else Type("named", head)
    parts = split_top(inner)
    if head in ("list", "optional") and len(parts) == 1:
        return Type(head, element=parse_type(parts[0]))
    if head == "array" and len(parts) == 2:
        return Type("array", element=parse_type(parts[0]), size=parts[1])
    if head == "variant" and len(parts) == 1:
        return Type("variant", parts[0])
    raise SchemaError(f"unknown type {text!r}")


def parse_attrs(words: list[str], where: str) -> dict[str, str]:
    attrs = {}
    for word in words:
        key, _, value = word.partition("=")
        base = key.removeprefix("item.")
        if (value and base not in VALUED) or (not value and base not in FLAGS):
            raise SchemaError(f"{where}: unknown attribute {word!r}")
        attrs[key] = value or "true"
    return attrs


def parse_spec(spec: str, where: str) -> tuple[Type, dict[str, str]]:
    words = spec.split()
    if not words:
        raise SchemaError(f"{where}: no type")
    return parse_type(words[0]), parse_attrs(words[1:], where)


def named_item(item: dict) -> tuple[str, str]:
    name, value = next(iter(item.items()))
    return name, value


def read_struct(item: dict) -> Struct:
    name = item["struct"]
    notes = item.get("notes", {})
    fields = []
    for field_name, spec in item.get("fields", {}).items():
        type_, attrs = parse_spec(spec, f"{name}.{field_name}")
        fields.append(Field(field_name, type_, attrs, notes.get(field_name, "")))
    unknown = set(notes) - {f.name for f in fields}
    if unknown:
        raise SchemaError(f"{name}: notes for unknown fields {sorted(unknown)}")
    return Struct(name=name, fields=fields, doc=item.get("doc", ""), kind=item.get("kind", ""),
                  kind_name=item.get("kindName", f"{name}Kind" if "kind" in item else ""),
                  check=item.get("check") == "true", datagram=item.get("datagram") == "true",
                  trim=item.get("trim") == "true", tail_when=item.get("tailWhen", ""),
                  samples=item.get("samples", {}))


def read_constant(item: dict) -> Constant:
    name, spec = named_item(item)
    type_, _, value = spec.partition(" ")
    return Constant(name, PRIMITIVES.get(type_, type_), value.strip(), item.get("doc", ""))


def read_alias(item: dict) -> Alias:
    name, spec = named_item(item)
    type_, attrs = parse_spec(spec, name)
    return Alias(name, type_, attrs, item.get("doc", ""))


def read_protocol(item: dict) -> Protocol:
    enums = [Enum(e["enum"], e["values"], e.get("doc", ""), e.get("notes", {})) for e in item.get("enums", [])]
    unions = [Union(u["union"], u["of"], u.get("doc", "")) for u in item.get("unions", [])]
    aliases = [read_alias(a) for a in item.get("aliases", [])]
    structs = [read_struct(s) for s in item.get("structs", [])]
    protocol = Protocol(
        name=item["protocol"], namespace=item["namespace"], header=item["header"], describe=item["describe"],
        first_kind=item["firstKind"], last_kind=item["lastKind"], version=item["version"], doc=item.get("doc", ""),
        history=item.get("history", ""), constants=[read_constant(c) for c in item.get("constants", [])],
        aliases={a.name: a for a in aliases}, enums={e.name: e for e in enums}, unions={u.name: u for u in unions},
        structs={s.name: s for s in structs}, messages=item["messages"])
    check_protocol(protocol)
    read_features(protocol, item.get("features", {}))
    return protocol


def read_features(protocol: Protocol, features: dict) -> None:
    """Which part of the game takes each message; one that no feature lists is the link's own."""
    if not features:
        return
    protocol.features = ["Link", *(name[0].upper() + name[1:] for name in features)]
    for name, messages in features.items():
        for message in messages:
            struct = protocol.structs.get(message)
            if message not in protocol.messages or struct is None or struct.feature:
                raise SchemaError(f"{protocol.name}: feature {name} lists {message}, not a message of its own")
            struct.feature = name[0].upper() + name[1:]
    for struct in protocol.message_structs():
        struct.feature = struct.feature or "Link"


def check_protocol(protocol: Protocol) -> None:
    known = set(protocol.aliases) | set(protocol.enums) | set(protocol.unions) | set(protocol.structs)
    for struct in protocol.structs.values():
        for field_ in struct.fields:
            missing = field_.type.named() - known
            if missing or (field_.type.kind == "variant" and field_.type.name not in protocol.unions):
                raise SchemaError(f"{struct.name}.{field_.name}: unknown type {sorted(missing) or field_.type.name}")
    for name in protocol.messages:
        if name not in protocol.structs or not protocol.structs[name].kind:
            raise SchemaError(f"{protocol.name}: message {name} is not a struct with a kind")
    kinds = [s.kind.lower() for s in protocol.structs.values() if s.kind]
    if len(kinds) != len(set(kinds)) or len(kinds) != len(protocol.messages):
        raise SchemaError(f"{protocol.name}: every message needs its own kind and a place in messages")


def dependency_order(protocol: Protocol) -> list[str]:
    """The aliases, unions and structs, each after the types it holds."""
    def needs(name: str) -> set[str]:
        if name in protocol.structs:
            found = set()
            for field_ in protocol.structs[name].fields:
                found |= field_.type.named() | ({field_.type.name} if field_.type.kind == "variant" else set())
            return found
        if name in protocol.unions:
            return set(protocol.unions[name].members)
        return protocol.aliases[name].type.named()

    order: list[str] = []
    visiting: set[str] = set()

    def visit(name: str) -> None:
        if name in order or name in protocol.enums:
            return
        if name in visiting:
            raise SchemaError(f"{protocol.name}: {name} holds itself")
        visiting.add(name)
        for needed in sorted(needs(name)):
            visit(needed)
        order.append(name)

    for name in [*protocol.aliases, *protocol.unions, *protocol.structs]:
        visit(name)
    return order


def read_record(item: dict) -> Record:
    notes = item.get("notes", {})
    fields = []
    for name, spec in item["fields"].items():
        type_, *words = spec.split()
        named = next((w.removeprefix("named=") for w in words if w.startswith("named=")), "")
        choices = [c for w in words if not w.startswith("named=") for c in w.split("|")]
        fields.append(RecordField(name, type_, choices, notes.get(name, ""), named))
    return Record(item["record"], fields, item.get("doc", ""))


def load(path: Path) -> Schema:
    document = schema_yaml.load(path)
    if document.get("schema") != "1":
        raise SchemaError(f"{path}: expected schema: 1")
    protocols = [read_protocol(p) for p in document.get("protocols", [])]
    records = [read_record(r) for r in document.get("records", [])]
    return Schema({p.name: p for p in protocols}, records)
