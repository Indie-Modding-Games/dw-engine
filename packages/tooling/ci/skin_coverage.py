#!/usr/bin/env python3
"""The skin coverage check (apps/docs/guides/edit-menus.md#styling-a-new-screen-for-every-skin).

    skin_coverage.py [--root DIR] [--ui DIR] [--list FILE]

Every screen document of the game pack (ui/<screen>/document.rml) needs a style sheet of its own in every skin:
in the skin's skin.yaml (screens.<screen>.styles or .document) or in a skin of its extends: chain that is not a
base skin. A base skin's sheets are the layer the other looks build on, so they do not give another skin its look.
A pair that rightly inherits is listed in the inherit list, with its reason; the pairs listed as `baseline` are
debt from before the check. The check walks the files only: no build.
"""

from __future__ import annotations

import argparse
import sys
from collections import defaultdict
from dataclasses import dataclass, field
from pathlib import Path

import yaml

DOC = "apps/docs/guides/edit-menus.md#styling-a-new-screen-for-every-skin"
UI = Path("packages/ui_classic/packs/ui_classic/ui")
LIST = Path("packages/tooling/ci/skin_coverage.yaml")
SHEET_TOOL = "packages/tooling/skin_sheet.py"
NOT_SCREENS = {"skins"}
BASELINE = "baseline"


@dataclass
class Skin:
    id: str
    extends: str | None
    screens: set[str] = field(default_factory=set)


def screens_of(ui: Path) -> list[str]:
    return sorted(path.parent.name for path in ui.glob("*/document.rml") if path.parent.name not in NOT_SCREENS)


def skins_of(ui: Path) -> dict[str, Skin]:
    skins = {}
    for path in sorted(ui.glob("skins/*/skin.yaml")):
        data = yaml.safe_load(path.read_text(encoding="utf-8")) or {}
        skin_id = str(data.get("id", path.parent.name))
        styled = {name for name, entry in (data.get("screens") or {}).items()
                  if isinstance(entry, dict) and (entry.get("styles") or entry.get("document"))}
        skins[skin_id] = Skin(skin_id, data.get("extends"), styled)
    return skins


def ancestors(skins: dict[str, Skin], skin_id: str) -> list[str]:
    found: list[str] = []
    parent = skins[skin_id].extends
    while parent in skins and parent not in found and parent != skin_id:
        found.append(parent)
        parent = skins[parent].extends
    return found


def covered(skins: dict[str, Skin], base: set[str], skin_id: str, screen: str) -> bool:
    lenders = [skin_id] + [parent for parent in ancestors(skins, skin_id) if parent not in base]
    return any(screen in skins[lender].screens for lender in lenders)


def read_list(path: Path) -> tuple[set[str], list[dict]]:
    data = yaml.safe_load(path.read_text(encoding="utf-8")) if path.is_file() else None
    data = data or {}
    return set(data.get("base_skins") or []), list(data.get("inherit") or [])


def list_problems(entries: list[dict], screens: list[str], skins: dict[str, Skin], where: str) -> list[str]:
    errors, seen = [], set()
    for index, entry in enumerate(entries):
        pair = (entry.get("screen"), entry.get("skin")) if isinstance(entry, dict) else (None, None)
        name = f"{where}: entry {index + 1} ({pair[0]}, {pair[1]})"
        if not isinstance(entry, dict) or set(entry) != {"screen", "skin", "reason"}:
            errors.append(f"error: {name} needs exactly screen, skin and reason")
            continue
        if pair[0] not in screens:
            errors.append(f"error: {name}: no screen ui/{pair[0]}/document.rml")
        if pair[1] not in skins:
            errors.append(f"error: {name}: no skin ui/skins/{pair[1]}/skin.yaml")
        if not str(entry["reason"]).strip():
            errors.append(f"error: {name}: the reason is empty")
        if pair in seen:
            errors.append(f"error: {name} is listed twice")
        seen.add(pair)
    return errors


def missing_text(screen: str, skin_ids: list[str], ui: Path, where: str) -> str:
    skins_dir = ui / "skins"
    return "\n".join([
        f"error: skin coverage: the screen ui/{screen} has no style of its own in the skins {', '.join(skin_ids)}",
        f"  style it in each: {skins_dir}/<skin>/{screen}/style.rcss, listed in {skins_dir}/<skin>/skin.yaml"
        f" as screens: {{{screen}: {{styles: [{screen}/style]}}}}",
        f"  see it in every skin side by side: python3 {SHEET_TOOL} {screen} --out {screen}.png",
        f"  if inheriting is right, add {{screen: {screen}, skin: <skin>, reason: <why>}} to {where}",
        f"  see {DOC}",
    ])


def check(root: Path, ui: Path, path: Path) -> int:
    screens, skins = screens_of(root / ui), skins_of(root / ui)
    base, entries = read_list(root / path)
    errors = list_problems(entries, screens, skins, str(path))
    errors += [f"error: {path}: base skin {name} is not a skin" for name in sorted(base - set(skins))]
    listed = {(entry.get("screen"), entry.get("skin")): entry for entry in entries if isinstance(entry, dict)}
    missing: dict[str, list[str]] = defaultdict(list)
    stale = []
    for screen in screens:
        for skin_id in sorted(skins):
            is_covered = covered(skins, base, skin_id, screen)
            if not is_covered and (screen, skin_id) not in listed:
                missing[screen].append(skin_id)
            elif is_covered and (screen, skin_id) in listed:
                stale.append(f"{screen}/{skin_id}")
    errors += [missing_text(screen, skin_ids, ui, str(path)) for screen, skin_ids in missing.items()]
    debt = sum(1 for entry in listed.values() if str(entry.get("reason")) == BASELINE)
    print("\n".join(errors) or f"skin coverage: {len(screens)} screens in {len(skins)} skins, "
          f"{len(listed) - debt} inherited, {debt} baseline pairs still to style")
    if stale:
        print(f"warning: {path}: these pairs are styled now, remove their entries: {', '.join(stale)}")
    return 1 if errors else 0


def main(argv: list[str]) -> int:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--root", type=Path, default=Path(__file__).resolve().parents[3])
    parser.add_argument("--ui", type=Path, default=UI)
    parser.add_argument("--list", type=Path, default=LIST)
    args = parser.parse_args(argv)
    return check(args.root, args.ui, args.list)


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
