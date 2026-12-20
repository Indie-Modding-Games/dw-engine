"""The UI contract as TypeScript declarations (packages/content/schemas/ui_api/ui_api.d.ts), for UIs written in
TypeScript: one interface per kind with each name and the type of its value, and the numeric id of every entry.
Written by ui_contract.py ts; `ts --check` fails when the file is stale.
"""

from __future__ import annotations

import json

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


def value_type(entry, sets: dict) -> str:
    if entry.value == "Text":
        found = sets.get(entry.fields.id_set)
        return " | ".join(json.dumps(value) for value in found.values) if found else "string"
    return SCALARS[entry.value]


def comment(text: str, indent: str = "  ") -> str:
    return f"{indent}/** {text.replace('*/', '* /')} */\n"


def interface(kind: str, name: str, what: str, entries: list, sets: dict) -> str:
    rows, seen = [], set()
    for entry in entries:
        if entry.kind != kind or entry.name in seen:
            continue
        seen.add(entry.name)
        doc = entry.summary + (f" Lua: {entry.signature}" if entry.signature else "")
        rows.append(comment(doc) + f"  {json.dumps(entry.name)}: {value_type(entry, sets)};\n")
    return f"/** {what} */\nexport interface {name} {{\n{''.join(rows)}}}\n"


def declarations(entries: list, ids: dict, hash_value: int, sets: dict) -> str:
    body = "\n".join(interface(kind, name, what, entries, sets) for kind, name, what in INTERFACES)
    id_rows = "".join(f"  {json.dumps(f'{screen}/{kind}/{name}')}: {entry_id};\n"
                      for (screen, kind, name), entry_id in sorted(ids.items(), key=lambda item: item[1]))
    return f"""// Generated from packages/content/packs/ui/contract.yaml by
// python3 packages/tooling/codegen/ui_contract.py ts: do not edit it by hand.
// A name keeps its placeholders: <n> is a whole number, <id> an identifier.

/** The hash of the contract the ids belong to; a UI built for another hash must not start. */
export type ContractHash = 0x{hash_value:08X};

{body}
/** The stable id of every entry, by screen, kind and name (contract.ids). */
export interface EntryIds {{
{id_rows}}}
"""
