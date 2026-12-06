"""One sample of each message of a protocol of the network schema, filled so that it passes the schema's checks (a
struct's `samples:` gives the values its hand-written check needs). The round-trip tests encode and decode each one,
and the version tests compare their bytes with those an earlier release wrote.
"""

from __future__ import annotations

from netplay_cpp import GENERATED, cpp_type
from netplay_schema import INTEGERS, Protocol, Struct, Type

LOW = "std::numeric_limits<long long>::min()"
HIGH = "std::numeric_limits<long long>::max()"


class Samples:
    def __init__(self, protocol: Protocol) -> None:
        self.p = protocol

    def number(self, type_: Type, attrs: dict[str, str], seed: int) -> str:
        low, high = attrs.get("min", LOW), attrs.get("max", HIGH)
        if "below" in attrs:
            high = f"static_cast<long long>({attrs['below']}) - 1"
        if "coord" in attrs:
            low, high = "-MaxWorldCoordinate", "MaxWorldCoordinate"
        if "player" in attrs or "guest" in attrs:
            low = "GuestPlayerId" if "guest" in attrs else "0"
            high = "static_cast<long long>(MaxPlayers) - 1"
        return f"sample<{cpp_type(self.p, type_)}>({seed}, {wide(low)}, {wide(high)})"

    def value(self, type_: Type, attrs: dict[str, str], seed: int) -> str:
        type_, alias_attrs = self.p.resolve(type_)
        attrs = {**alias_attrs, **attrs}
        if type_.kind == "primitive":
            return self.primitive(type_, attrs, seed)
        if type_.kind == "named" and type_.name in self.p.enums:
            return f"{type_.name}::{self.p.enums[type_.name].values[-1]}"
        if type_.kind == "named":
            return self.struct(self.p.structs[type_.name], seed)
        if type_.kind == "variant":
            first = self.p.unions[type_.name].members[0]
            return f"{type_.name}{{{self.struct(self.p.structs[first], seed)}}}"
        inner = element_attrs(attrs)
        if type_.kind == "optional":
            return f"{cpp_type(self.p, type_)}{{{self.value(type_.element, inner, seed)}}}"
        if type_.kind == "list":
            return f"{cpp_type(self.p, type_)}{{{self.value(type_.element, inner, seed)}}}"
        if type_.size.isdigit():
            values = [self.value(type_.element, inner, seed + at) for at in range(int(type_.size))]
            return f"{cpp_type(self.p, type_)}{{{', '.join(values)}}}"
        element = cpp_type(self.p, type_.element)
        return f"filled<{element}, {type_.size}>({self.value(type_.element, inner, seed)})"

    def primitive(self, type_: Type, attrs: dict[str, str], seed: int) -> str:
        if type_.name in INTEGERS:
            return self.number(type_, attrs, seed)
        return {"bool": "true", "text": f'std::string{{"s{seed}"}}', "bytes": "net::Bytes{1, 2, 3}",
                "bits": "std::vector<bool>{true, false, true}"}[type_.name]

    def struct(self, struct: Struct, seed: int) -> str:
        parts = []
        for at, field_ in enumerate(struct.fields):
            value = struct.samples.get(field_.name) or self.value(field_.type, field_.attrs, seed + at)
            parts.append(f".{field_.name} = {value}")
        return f"{struct.name}{{{', '.join(parts)}}}"


def wide(bound: str) -> str:
    return bound if bound in (LOW, HIGH) else f"static_cast<long long>({bound})"


def element_attrs(attrs: dict[str, str]) -> dict[str, str]:
    own = {"nonempty", "unique", "items", "count", "init", "none", "always", "since", "when", "wire"}
    passed = {k: v for k, v in attrs.items() if k not in own and not k.startswith("item.")}
    return {**passed, **{k.removeprefix("item."): v for k, v in attrs.items() if k.startswith("item.")}}


def header(protocol: Protocol, public_header: str) -> str:
    return "\n".join([
        f"// {GENERATED}", "#pragma once", "", f"#include <{public_header}>", "", "#include <vector>", "",
        f"namespace {protocol.namespace}::samples {{", "",
        "// One message of each kind, in the order of Message's alternatives, that passes every check.",
        "[[nodiscard]] std::vector<Message> sampleMessages();", "",
        f"}} // namespace {protocol.namespace}::samples", ""])


def source(protocol: Protocol, samples_header: str) -> str:
    samples = Samples(protocol)
    lines = [f"// {GENERATED}", f'#include "{samples_header}"', "", "#include <algorithm>", "#include <array>",
             "#include <limits>", "#include <string>", "", f"namespace {protocol.namespace}::samples {{", "",
             "namespace {", "", "template <class T>",
             "constexpr T sample(long long seed, long long low, long long high) {",
             "  if (seed >= low && seed <= high) {", "    return static_cast<T>(seed);", "  }",
             "  if (low == std::numeric_limits<long long>::min() || high == std::numeric_limits<long long>::max()) {",
             "    return static_cast<T>(seed < low ? low : high);", "  }",
             "  return static_cast<T>(low + (seed % (high - low + 1)));", "}", "",
             "template <class T, std::size_t N>", "std::array<T, N> filled(const T& value) {",
             "  std::array<T, N> values{};", "  values.fill(value);", "  return values;", "}", "",
             "} // namespace", "", "std::vector<Message> sampleMessages() {", "  return {"]
    for at, struct in enumerate(protocol.message_structs()):
        lines.append(f"      Message{{{samples.struct(struct, 7 + at)}}},")
    lines += ["  };", "}", "", f"}} // namespace {protocol.namespace}::samples", ""]
    return "\n".join(lines)
