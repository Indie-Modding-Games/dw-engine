"""The ids of the UI contract's entries: packages/content/packs/ui/contract.ids, a lock file that only grows
(apps/docs/modding/ui-api.md#ids-and-tiers).

Each line is `<id> <screen> <kind> <name>`, tab-separated, in the order of the ids, with ` retired` after an entry the
contract no longer has. An entry keeps its id for good; a new one gets the next id; a retired id is never given to
another entry (the same entry coming back takes it again). `ui_contract.py ids` writes the file, `ids --check` fails
when it is stale and, with `--since <commit>`, when a line of that commit's file lost its id.

After the entries come the screens, `screen <index> <name>`: a backend is told a screen by its index, so a screen keeps
its line and a new one goes last.
"""

from __future__ import annotations

import subprocess
from dataclasses import dataclass, replace
from pathlib import Path

import contract_yaml

HEADER = ("# The UI contract's entry ids, written by python3 packages/tooling/codegen/ui_contract.py ids, "
          "never by hand:\n# id, screen, kind, name and, for an entry the contract no longer has, retired. Ids only "
          "grow and are never reused.\n# After them, the screens with their indices, which only grow too.\n")
RETIRED = "retired"
SCREEN = "screen"
MAX_ID = 0xFFFF

Key = tuple[str, str, str]


@dataclass(frozen=True)
class IdLine:
    id: int
    screen: str
    kind: str
    name: str
    retired: bool = False

    @property
    def key(self) -> Key:
        return (self.screen, self.kind, self.name)


def fail(why: str) -> None:
    raise contract_yaml.ContractYamlError(why)


def parse(text: str, where: str) -> list[IdLine]:
    lines: list[IdLine] = []
    for number, line in enumerate(text.splitlines(), start=1):
        if not line or line.startswith("#"):
            continue
        parts = line.split("\t")
        if parts[0] == SCREEN:
            continue
        if len(parts) not in (4, 5) or not parts[0].isdigit() or parts[4:] not in ([], [RETIRED]):
            fail(f"{where}:{number}: expected `id<TAB>screen<TAB>kind<TAB>name[<TAB>retired]`")
        lines.append(IdLine(int(parts[0]), parts[1], parts[2], parts[3], len(parts) == 5))
    check_lines(lines, where)
    return lines


def check_lines(lines: list[IdLine], where: str) -> None:
    keys: set[Key] = set()
    previous = 0
    for line in lines:
        if line.id <= previous or line.id > MAX_ID or line.key in keys:
            fail(f"{where}: id {line.id} ({line.name}) is out of order, past {MAX_ID} or a second line of its entry")
        previous = line.id
        keys.add(line.key)


def parse_screens(text: str, where: str) -> list[str]:
    """The screens in the order of their indices; a lock from before they had lines gives them by their first entry."""
    rows = [line.split("\t") for line in text.splitlines() if line.startswith(f"{SCREEN}\t")]
    if not rows:
        return list(dict.fromkeys(line.screen for line in parse(text, where)))
    if any(row[1:2] != [str(index)] or len(row) != 3 for index, row in enumerate(rows)):
        fail(f"{where}: expected the screens as `screen<TAB>index<TAB>name`, in the order of their indices")
    return [row[2] for row in rows]


def read(path: Path) -> list[IdLine]:
    return parse(path.read_text(encoding="utf-8"), str(path)) if path.exists() else []


def read_screens(path: Path) -> list[str]:
    return parse_screens(path.read_text(encoding="utf-8"), str(path)) if path.exists() else []


def updated_screens(locked: list[str], screens: list[str]) -> list[str]:
    return list(dict.fromkeys([*locked, *screens]))


def text_of(lines: list[IdLine], screens: list[str]) -> str:
    rows = "".join(f"{line.id}\t{line.screen}\t{line.kind}\t{line.name}{chr(9) + RETIRED if line.retired else ''}\n"
                   for line in lines)
    return HEADER + rows + "".join(f"{SCREEN}\t{index}\t{name}\n" for index, name in enumerate(screens))


def updated(lines: list[IdLine], entries: list, pins: dict[Key, int]) -> list[IdLine]:
    """The lock with every entry: new ones appended, gone ones retired, returning ones live again."""
    live = {entry_key(entry) for entry in entries}
    by_key = {line.key: line for line in lines}
    for key, pinned in pins.items():
        if key in by_key and by_key[key].id != pinned:
            fail(f"{key[2]} pins id {pinned}, but contract.ids gives it {by_key[key].id}: an existing id would change")
    result = [replace(line, retired=line.key not in live) for line in lines]
    next_id = (lines[-1].id if lines else 0) + 1
    for entry in entries:
        key = entry_key(entry)
        if key in by_key:
            continue
        given = pins.get(key, next_id)
        if given < next_id:
            fail(f"{key[2]} pins id {given}, which is not past the last id of contract.ids ({next_id - 1})")
        result.append(IdLine(given, *key))
        by_key[key] = result[-1]
        next_id = given + 1
    check_lines(result, "contract.ids")
    return result


def entry_key(entry) -> Key:
    return (entry.screen, entry.kind, entry.name)


def ids_of(lines: list[IdLine], entries: list, pins: dict[Key, int]) -> dict[Key, int]:
    """Each entry's id; fails when the lock lacks an entry or a pin disagrees with it."""
    if updated(lines, entries, pins) != lines:
        fail("contract.ids is not up to date with the contract; run "
             "python3 packages/tooling/codegen/ui_contract.py ids")
    return {line.key: line.id for line in lines if not line.retired}


def lost_since(old: list[IdLine], new: list[IdLine]) -> list[str]:
    """The lines of an older lock that the newer one dropped or numbered differently."""
    ids = {line.key: line.id for line in new}
    return [f"{line.id}\t{line.screen}\t{line.kind}\t{line.name}" for line in old if ids.get(line.key) != line.id]


def moved_screens(old: list[str], new: list[str]) -> list[str]:
    """The screens of an older lock that the newer one dropped or gave another index."""
    return [f"{SCREEN}\t{index}\t{name}" for index, name in enumerate(old) if new[index:index + 1] != [name]]


def text_at(root: Path, commit: str, path: Path) -> str:
    shown = subprocess.run(["git", "-C", str(root), "show", f"{commit}:{path.relative_to(root).as_posix()}"],
                           capture_output=True, text=True, check=False)
    return shown.stdout if shown.returncode == 0 else ""
