"""The C++ codec of a protocol of the network schema: a put() and a get() per struct (get() reads, then checks the
schema's attributes and, with `check: true`, the hand-written valid()), and the protocol's encode() and decode().
"""

from __future__ import annotations

import re

from netplay_cpp import GENERATED, cpp_type
from netplay_schema import CONTAINER_OWN, INTEGERS, Field, Protocol, Struct, Type

SCALAR_ATTRS = {"min", "max", "below", "coord", "player", "guest"}


def words(name: str) -> str:
    return " ".join(part.lower() for part in re.findall(r"[A-Z][a-z0-9]*|[a-z0-9]+", name))


class Codec:
    def __init__(self, protocol: Protocol) -> None:
        self.p = protocol
        self.depth = 0

    def item(self) -> str:
        self.depth += 1
        return f"item{self.depth}"

    def is_enum(self, type_: Type) -> bool:
        return type_.kind == "named" and type_.name in self.p.enums

    def is_struct(self, type_: Type) -> bool:
        return type_.kind == "named" and type_.name in self.p.structs

    # Writing.
    def write(self, expr: str, type_: Type, attrs: dict[str, str]) -> list[str]:
        type_, alias_attrs = self.p.resolve(type_)
        attrs = {**alias_attrs, **attrs}
        if type_.kind == "primitive":
            return [{"text": f"out.put(std::string_view{{{expr}}});",
                     "bytes": f"out.put(std::span<const std::uint8_t>{{{expr}}});",
                     "bits": f"putBits(out, {expr});"}.get(type_.name, f"out.put({expr});")]
        if type_.kind == "named":
            return [f"put(out, {expr});" if self.is_struct(type_) else f"out.put({expr});"]
        if type_.kind == "variant":
            return [f"put{type_.name}(out, {expr});"]
        if type_.kind == "optional":
            return self.write_optional(expr, type_, attrs)
        item = self.item()
        lines = []
        if type_.kind == "list":
            count = cpp_type(self.p, Type("primitive", attrs.get("count", "u8")))
            lines.append(f"out.put(static_cast<{count}>({expr}.size()));")
        body = self.write(item, type_.element, self.element_attrs(attrs))
        return [*lines, f"for (const auto& {item} : {expr}) {{", *indent(body), "}"]

    def write_optional(self, expr: str, type_: Type, attrs: dict[str, str]) -> list[str]:
        if "none" in attrs:
            return [f"out.put({expr}.value_or({attrs['none']}));"]
        if "always" in attrs:
            return [f"out.put({expr}.has_value());", *self.write(f"{expr}.value_or({attrs['always']})",
                                                                 type_.element, {})]
        body = self.write(f"(*{expr})", type_.element, self.element_attrs(attrs))
        return [f"out.put({expr}.has_value());", f"if ({expr}) {{", *indent(body), "}"]

    # Reading.
    def read(self, target: str, type_: Type, attrs: dict[str, str]) -> list[str]:
        type_, alias_attrs = self.p.resolve(type_)
        attrs = {**alias_attrs, **attrs}
        if type_.kind == "primitive":
            return self.read_primitive(target, type_, attrs)
        if self.is_enum(type_):
            last = f"{type_.name}::{self.p.enums[type_.name].values[-1]}"
            return [f"if (!getEnum(in, {target}, {last})) {{", "  return false;", "}"]
        if type_.kind in ("named", "variant"):
            call = f"get(in, {target})" if type_.kind == "named" else f"get{type_.name}(in, {target})"
            return [f"if (!{call}) {{", "  return false;", "}"]
        if type_.kind == "optional":
            return self.read_optional(target, type_, attrs)
        item = self.item()
        body = self.read(item, type_.element, self.element_attrs(attrs))
        if type_.kind == "array":
            return [f"for (auto& {item} : {target}) {{", *indent(body), "}"]
        count = cpp_type(self.p, Type("primitive", attrs.get("count", "u8")))
        limit = f" || count > {attrs['items']}" if "items" in attrs else ""
        return ["{", f"  const auto count = in.get<{count}>();", f"  if (!in.ok(){limit}) {{", "    return false;",
                "  }", f"  for (std::size_t at = 0; at < count; ++at) {{",
                f"    auto& {item} = {target}.emplace_back();", *indent(body, 4), "  }", "}"]

    def read_primitive(self, target: str, type_: Type, attrs: dict[str, str]) -> list[str]:
        name = type_.name
        if name == "bool":
            return [f"if (!getFlag(in, {target})) {{", "  return false;", "}"]
        if name == "text":
            return [f"{target} = in.text();"]
        if name == "bytes":
            return ["{", "  const auto rest = in.rest();", f"  {target}.assign(rest.begin(), rest.end());", "}"]
        if name == "bits":
            return [f"if (!getBits(in, {target}, {attrs.get('items', '0xFFFF')})) {{", "  return false;", "}"]
        return [f"{target} = in.get<{cpp_type(self.p, type_)}>();"]

    def read_optional(self, target: str, type_: Type, attrs: dict[str, str]) -> list[str]:
        element = cpp_type(self.p, type_.element)
        if "none" in attrs:
            return ["{", f"  const auto raw = in.get<{element}>();", f"  if (raw != {attrs['none']}) {{",
                    f"    {target} = raw;", "  }", "}"]
        if "always" in attrs:
            return ["{", "  bool present = false;", "  if (!getFlag(in, present)) {", "    return false;", "  }",
                    f"  const auto raw = in.get<{element}>();", "  if (present) {", f"    {target} = raw;", "  }",
                    "}"]
        body = self.read(f"{target}.emplace()", type_.element, self.element_attrs(attrs))
        return ["{", "  bool present = false;", "  if (!getFlag(in, present)) {", "    return false;", "  }",
                "  if (present) {", *indent(body, 4), "  }", "}"]

    # Checking.
    @staticmethod
    def element_attrs(attrs: dict[str, str]) -> dict[str, str]:
        passed = {k: v for k, v in attrs.items() if k not in CONTAINER_OWN and not k.startswith("item.")
                  and k not in ("none", "always")}
        return {**passed, **{k.removeprefix("item."): v for k, v in attrs.items() if k.startswith("item.")}}

    def checks(self, expr: str, type_: Type, attrs: dict[str, str]) -> list[str]:
        type_, alias_attrs = self.p.resolve(type_)
        attrs = {**alias_attrs, **attrs}
        if type_.kind == "primitive" and type_.name in INTEGERS:
            return self.number_checks(expr, attrs)
        if type_.kind == "primitive" and type_.name in ("text", "bytes"):
            found = [f"!{expr}.empty()"] if "nonempty" in attrs else []
            return found + ([f"{expr}.size() <= {attrs['len']}"] if "len" in attrs else [])
        if type_.kind == "optional":
            inner = self.checks(f"(*{expr})", type_.element, self.element_attrs(attrs))
            return [f"(!{expr} || ({' && '.join(inner)}))"] if inner else []
        if type_.kind not in ("list", "array"):
            return []
        found = [f"!{expr}.empty()"] if "nonempty" in attrs else []
        if attrs.get("unique") == "true":
            found.append(f"distinct({expr})")
        elif "unique" in attrs:
            found.append(f"distinct({expr}, &{cpp_type(self.p, type_.element)}::{attrs['unique']})")
        inner = self.checks("item", type_.element, self.element_attrs(attrs))
        if inner:
            found.append(f"std::ranges::all_of({expr}, [](const auto& item) {{ return {' && '.join(inner)}; }})")
        return found

    @staticmethod
    def number_checks(expr: str, attrs: dict[str, str]) -> list[str]:
        found = []
        if "min" in attrs:
            found.append(f"std::cmp_greater_equal({expr}, {attrs['min']})")
        if "max" in attrs:
            found.append(f"std::cmp_less_equal({expr}, {attrs['max']})")
        if "below" in attrs:
            found.append(f"std::cmp_less({expr}, {attrs['below']})")
        if "coord" in attrs:
            found.append(f"validCoordinate({expr})")
        if "player" in attrs:
            found.append(f"validPlayer({expr})")
        if "guest" in attrs:
            found.append(f"validGuest({expr})")
        return found

    # Structs.
    def field_reads(self, struct: Struct, field_: Field) -> list[str]:
        wire = field_.attrs.get("wire")
        if wire == "packed":
            return []
        if wire == "motion":
            teleports = ", &v.teleports" if any(f.name == "teleports" for f in struct.fields) else ""
            return [f"if (!getMotion(in, v.motion, v.action{teleports})) {{", "  return false;", "}"]
        lines = self.read(f"v.{field_.name}", field_.type, field_.attrs)
        return self.guarded(struct, field_, lines)

    def field_writes(self, struct: Struct, field_: Field) -> list[str]:
        wire = field_.attrs.get("wire")
        if wire == "packed":
            return []
        if wire == "motion":
            teleports = ", v.teleports" if any(f.name == "teleports" for f in struct.fields) else ""
            return [f"putMotion(out, v.motion, v.action{teleports});"]
        return self.guarded(struct, field_, self.write(f"v.{field_.name}", field_.type, field_.attrs))

    def guarded(self, struct: Struct, field_: Field, lines: list[str]) -> list[str]:
        if "when" not in field_.attrs:
            return lines
        on, _, value = field_.attrs["when"].partition(":")
        enum = next(f for f in struct.fields if f.name == on).type.name
        return [f"if (v.{on} == {enum}::{value}) {{", *indent(lines), "}"]

    @staticmethod
    def tail_groups(struct: Struct) -> list[list[Field]]:
        groups: dict[str, list[Field]] = {}
        for field_ in struct.fields:
            if "since" in field_.attrs:
                groups.setdefault(field_.attrs["since"], []).append(field_)
        return list(groups.values())

    def put_struct(self, struct: Struct) -> list[str]:
        body = []
        for field_ in struct.fields:
            if "since" not in field_.attrs:
                body += self.field_writes(struct, field_)
        groups = self.tail_groups(struct)
        if groups:
            body += self.put_tail(struct, groups)
        return [f"void put(net::WireWriter& out, const {struct.name}& v) {{", *indent(body), "}", ""]

    def put_tail(self, struct: Struct, groups: list[list[Field]]) -> list[str]:
        lines = []
        if struct.trim:
            lines += [f"const {struct.name} defaults{{}};", "std::size_t tail = 0;"]
            for number, group in enumerate(groups, start=1):
                differs = " || ".join(f"v.{f.name} != defaults.{f.name}" for f in group)
                lines += [f"if ({differs}) {{", f"  tail = {number};", "}"]
        else:
            lines.append(f"const std::size_t tail = {len(groups)};")
        for number, group in enumerate(groups, start=1):
            writes = [line for f in group for line in self.field_writes(struct, f)]
            lines += [f"if (tail >= {number}) {{", *indent(writes), "}"]
        if struct.tail_when:
            return [f"if (v.{struct.tail_when}) {{", *indent(lines), "}"]
        return lines

    def get_struct(self, struct: Struct) -> list[str]:
        body = []
        for field_ in struct.fields:
            if "since" not in field_.attrs:
                body += self.field_reads(struct, field_)
        guard = f"v.{struct.tail_when} && " if struct.tail_when else ""
        for group in self.tail_groups(struct):
            reads = [line for f in group for line in self.field_reads(struct, f)]
            body += [f"if ({guard}in.ok() && !in.done()) {{", *indent(reads), "}"]
        checks = ["in.ok()"]
        for field_ in struct.fields:
            if field_.attrs.get("wire") not in ("motion",):
                checks += self.checks(f"v.{field_.name}", field_.type, field_.attrs)
        if struct.check:
            checks.append("valid(v)")
        body.append("return " + " &&\n         ".join(checks) + ";")
        return [f"bool get(net::WireReader& in, {struct.name}& v) {{", *indent(body), "}", ""]


def indent(lines: list[str], by: int = 2) -> list[str]:
    return [" " * by + line if line else line for line in lines]


def union_lines(protocol: Protocol, name: str) -> list[str]:
    return [
        f"void put{name}(net::WireWriter& out, const {name}& message) {{",
        "  const net::Bytes inner = encode(std::visit([](const auto& body) { return Message{body}; }, message));",
        "  out.put(std::span<const std::uint8_t>{inner});",
        "}",
        "",
        f"bool get{name}(net::WireReader& in, {name}& message) {{",
        "  const std::span<const std::uint8_t> rest = in.rest();",
        "  if (rest.empty()) {",
        "    return false;",
        "  }",
        "  auto inner = decode(rest);",
        "  if (!inner || !inner->has_value()) {",
        "    return false;",
        "  }",
        "  return std::visit(",
        "      [&](auto&& body) {",
        "        using T = std::decay_t<decltype(body)>;",
        f"        if constexpr (IsAlternative<T, {name}>) {{",
        "          message = std::forward<decltype(body)>(body);",
        "          return true;",
        "        } else {",
        "          return false;",
        "        }",
        "      },",
        "      std::move(**inner));",
        "}",
        "",
    ]


def encode_lines(protocol: Protocol) -> list[str]:
    lines = ["net::Bytes encode(const Message& message) {", "  net::WireWriter out;", "  std::visit(",
             "      [&](const auto& body) {", "        using T = std::decay_t<decltype(body)>;",
             "        out.put(MessageTraits<T>::kind);", "        put(out, body);", "      },", "      message);",
             "  return out.take();", "}", ""]
    return lines


def datagram_check(protocol: Protocol, struct: Struct) -> list[str]:
    describe = f"{protocol.describe} {words(struct.name)}"
    variants = [f for f in struct.fields if f.type.kind == "variant"]
    conditions = ["true"] if struct.datagram else []
    for field_ in variants:
        conditions.append(f"std::visit([](const auto& m) {{ return MessageTraits<std::decay_t<decltype(m)>>::datagram;"
                          f" }}, v.{field_.name})")
    if not conditions:
        return []
    joined = " || ".join(f"({c})" for c in conditions) if len(conditions) > 1 else conditions[0]
    condition = "bytes.size() + 1 > net::MaxDatagram" if joined == "true" else \
        f"({joined}) && bytes.size() + 1 > net::MaxDatagram"
    return [f"  if ({condition}) {{",
            f'    return core::fail("{describe} exceeds the unreliable datagram limit");', "  }"]


def decode_lines(protocol: Protocol) -> list[str]:
    lines = ["core::Result<std::optional<Message>> decode(std::span<const std::uint8_t> bytes) {",
             f"  if (bytes.empty() || bytes.front() < {protocol.first_kind} || bytes.front() > {protocol.last_kind}) {{",
             "    return std::optional<Message>{};", "  }", "  net::WireReader in{bytes};",
             "  const auto kind = in.get<std::uint8_t>();", "  std::optional<Message> message;", "  switch (kind) {"]
    for struct in protocol.message_structs():
        describe = f"{protocol.describe} {words(struct.name)}"
        lines += [f"  case {struct.kind_name}: {{", f"    {struct.name} v;", "    if (!get(in, v)) {",
                  f'      return core::fail("invalid {describe}");', "    }",
                  *indent(datagram_check(protocol, struct), 2), "    message = std::move(v);", "    break;", "  }"]
    lines += ["  default:", "    return std::optional<Message>{};", "  }", "  if (!in.done()) {",
              f'    return core::fail(std::format("damaged {protocol.describe} message of kind {{:#x}}", kind));',
              "  }", "  return message;", "}", ""]
    return lines


def encoded_structs(protocol: Protocol) -> set[str]:
    """The structs the messages hold in their own fields (a packed field rides in the motion byte instead)."""
    found: set[str] = set()
    pending = [*protocol.messages, *(m for u in protocol.unions.values() for m in u.members)]
    while pending:
        name = pending.pop()
        if name in found or name not in protocol.structs:
            continue
        found.add(name)
        for field_ in protocol.structs[name].fields:
            if field_.attrs.get("wire") != "packed":
                type_, _ = protocol.resolve(field_.type)
                pending += [n for n in protocol_types(protocol, type_)]
    return found


def protocol_types(protocol: Protocol, type_) -> list[str]:
    names = []
    while type_ is not None:
        if type_.kind == "named":
            resolved, _ = protocol.resolve(type_)
            if resolved is not type_:
                names += protocol_types(protocol, resolved)
            names.append(type_.name)
        type_ = type_.element
    return names


def feature_of_lines(protocol: Protocol) -> list[str]:
    if not protocol.features:
        return []
    return ["MessageFeature featureOf(const Message& message) {",
            "  return std::visit([]<class T>(const T&) { return MessageTraits<T>::feature; }, message);", "}", ""]


def source(protocol: Protocol, public_header: str) -> str:
    codec = Codec(protocol)
    used = encoded_structs(protocol)
    structs = [protocol.structs[name] for name in protocol.structs if name in used]
    has_checks = any(s.check for s in structs)
    has_motion = any(f.attrs.get("wire") == "motion" for s in structs for f in s.fields)
    includes = [f"#include <{public_header}>", "#include <NetWire.hpp>", "", "#include <algorithm>",
                "#include <format>", "#include <span>", "#include <type_traits>", "#include <utility>", "",
                '#include "codec/CodecSupport.hpp"']
    includes += ['#include "codec/MessageValidation.hpp"'] if has_checks else []
    includes += ['#include "codec/MotionPacking.hpp"'] if has_motion else []
    lines = [f"// {GENERATED}", *includes, "", f"namespace {protocol.namespace} {{", "", "namespace {", "",
             "using namespace dwe::protocol;", ""]
    for struct in structs:
        lines += [f"void put(net::WireWriter& out, const {struct.name}& v);",
                  f"bool get(net::WireReader& in, {struct.name}& v);"]
    lines.append("")
    for name in protocol.unions:
        lines += union_lines(protocol, name)
    for struct in structs:
        lines += codec.put_struct(struct)
        lines += codec.get_struct(struct)
    lines += ["} // namespace", "", *encode_lines(protocol), *decode_lines(protocol), *feature_of_lines(protocol),
              f"}} // namespace {protocol.namespace}", ""]
    return "\n".join(lines)
