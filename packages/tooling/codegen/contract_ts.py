"""The UI contract as TypeScript declarations (packages/content/schemas/ui_api/ui_api.d.ts), for UIs written in
TypeScript: one interface per kind with each name and the type of its value, and the numeric id of every entry.
Written by ui_contract.py ts; `ts --check` fails when the file is stale.
"""

from __future__ import annotations

import json

import contract_results

INTERFACES = (("Setting", "Settings", "The values the game publishes, read by name."),
              ("Command", "Commands", "The commands a UI sends, with the type of their value."),
              ("Option", "Options", "The options a UI changes by sending its name."),
              ("Report", "Reports", "The values a UI reports back, latest one per name."),
              ("Argument", "Arguments", "The arguments a screen is shown with."),
              ("Event", "Events", "The events the game fires, with their fields."),
              ("Query", "Queries", "The queries of the UI API, by their Lua signature."),
              ("Action", "Actions", "The actions of the UI API, by their Lua signature."))
SCALARS = {"None": "null", "Boolean": "boolean", "Number": "number", "Any": "unknown",
           "Table": "Record<string, unknown>"}
RESULT_TYPES = {"BOOL": "boolean", "INT": "number", "F64": "number", "ANY": "unknown",
                "STR": "string", "TEXTKEY": "string", "ASSET": "string"}
SHARED_FIELDS = 8  # an interface extends another when it repeats at least this many of its fields


def value_type(entry, sets: dict) -> str:
    if entry.result:
        name = contract_results.type_name(entry.name)
        return name + "[]" * entry.result.many + " | null" * entry.result.optional
    if entry.value == "Text":
        found = sets.get(entry.fields.id_set)
        return " | ".join(json.dumps(value) for value in found.values) if found else "string"
    return SCALARS[entry.value]


def comment(text: str, indent: str = "  ") -> str:
    return f"{indent}/** {text.replace('*/', '* /')} */\n"


def result_field(field: contract_results.Field, sets: dict) -> str:
    if field.fields:
        kind = "{ " + " ".join(result_field(inner, sets) for inner in field.fields) + " }"
    elif field.id_set:
        kind = " | ".join(json.dumps(value) for value in sets[field.id_set].values)
    else:
        kind = RESULT_TYPES[field.kind]
    listed = f"({kind})[]" if field.many and " | " in kind and not field.fields else kind + "[]" * field.many
    return f"{field.name}{'?' * field.optional}: {listed};"


def result_base(entry, rows: dict):
    """The entry whose result has the most fields among those this one repeats whole, if they are enough to share."""
    own = set(rows[entry.name])
    shared = [name for name, fields in rows.items() if len(fields) >= SHARED_FIELDS and set(fields) < own]
    return max(shared, key=lambda name: len(rows[name]), default=None)


def result_interface(entry, rows: dict) -> str:
    base = result_base(entry, rows)
    fields = "".join(f"  {row}\n" for row in rows[entry.name] if not base or row not in rows[base])
    extends = f" extends {contract_results.type_name(base)}" if base else ""
    row = "A row of what" if entry.result.many else "What"
    return (f"/** {row} {entry.name} gives. */\n"
            f"export interface {contract_results.type_name(entry.name)}{extends} {{\n{fields}}}\n")


def interface(kind: str, name: str, what: str, entries: list, sets: dict) -> str:
    rows, seen = [], set()
    for entry in entries:
        if entry.kind != kind or entry.name in seen:
            continue
        seen.add(entry.name)
        doc = entry.summary + (f" Lua: {entry.signature}" if entry.signature else "")
        rows.append(comment(doc) + f"  {json.dumps(entry.name)}: {value_type(entry, sets)};\n")
    return f"/** {what} */\nexport interface {name} {{\n{''.join(rows)}}}\n"


def declarations(entries: list, ids: dict, hash_value: int, sets: dict, screens: list[str]) -> str:
    body = "\n".join(interface(kind, name, what, entries, sets) for kind, name, what in INTERFACES)
    rows = {entry.name: [result_field(field, sets) for field in entry.result.fields] for entry in entries if entry.result}
    results = "\n".join(result_interface(entry, rows) for entry in entries if entry.result)
    id_rows = "".join(f"  {json.dumps(f'{screen}/{kind}/{name}')}: {entry_id};\n"
                      for (screen, kind, name), entry_id in sorted(ids.items(), key=lambda item: item[1]))
    screen_rows = "".join(f"  {json.dumps(name)}: {index};\n" for index, name in enumerate(screens))
    return f"""// Generated from packages/content/packs/ui/contract.yaml by
// python3 packages/tooling/codegen/ui_contract.py ts: do not edit it by hand.
// A name keeps its placeholders: <n> is a whole number, <id> an identifier.

/** The hash of the contract the ids belong to; a UI built for another hash must not start. */
export type ContractHash = 0x{hash_value:08X};

{body}
{results}
/** The stable id of every entry, by screen, kind and name (contract.ids). */
export interface EntryIds {{
{id_rows}}}

/** The index of every screen (contract.ids), by which a backend is told what to show. */
export interface ScreenIds {{
{screen_rows}}}
"""
