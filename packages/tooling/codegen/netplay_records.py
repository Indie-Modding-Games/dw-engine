"""The JSON records of the network schema (the signaling server's room list) for both of its readers: a C++ struct
with a visitor over its fields by their JSON names, and the TypeScript interface the server builds them with.
"""

from __future__ import annotations

from netplay_cpp import GENERATED, comment
from netplay_schema import Record, RecordField

CPP_TYPES = {"string": ("std::string", ""), "int": ("int", " = 0"), "number": ("double", " = 0.0")}
TS_TYPES = {"string": "string", "int": "number", "number": "number"}


def cpp_header(records: list[Record], namespace: str) -> str:
    lines = [f"// {GENERATED}", "#pragma once", "", "#include <string>", "", f"namespace {namespace} {{", ""]
    for record in records:
        lines += [*comment(record.doc), f"struct {record.name} {{"]
        for field in record.fields:
            cpp, init = CPP_TYPES[field.type]
            doc = field.doc + (f" One of: {', '.join(field.choices)}." if field.choices else "")
            lines += [*comment(doc, "  "), f"  {cpp} {field.name}{init};"]
        lines += ["", f"  friend bool operator==(const {record.name}&, const {record.name}&) = default;", "};", "",
                  f"// Calls visit(jsonName, field) for each field of the record, in the schema's order.",
                  "template <class Record, class Visit>",
                  f"  requires std::is_same_v<std::remove_const_t<Record>, {record.name}>",
                  f"void visitFields(Record& record, Visit&& visit) {{"]
        lines += [f'  visit("{field.name}", record.{field.name});' for field in record.fields]
        lines += ["}", ""]
    lines += [f"}} // namespace {namespace}", ""]
    lines.insert(4, "#include <type_traits>")
    return "\n".join(lines)


def ts_doc(text: str, indent: str = "") -> list[str]:
    return [f"{indent}/** {text} */"] if text else []


def choices(field: RecordField) -> str:
    return " | ".join(f'"{choice}"' for choice in field.choices)


def typescript(records: list[Record]) -> str:
    lines = [f"// {GENERATED}", "// Check it with `python3 packages/tooling/codegen/netplay.py ts --check`.", ""]
    for record in records:
        for field in (f for f in record.fields if f.named):
            lines += [*ts_doc(field.doc), f"export type {field.named} = {choices(field)};", ""]
        lines += [*ts_doc(record.doc), f"export interface {record.name} {{"]
        for field in record.fields:
            type_ = field.named or choices(field) or TS_TYPES[field.type]
            lines += [*ts_doc("" if field.named else field.doc, "  "), f"  {field.name}: {type_};"]
        lines += ["}", ""]
    return "\n".join(lines)
