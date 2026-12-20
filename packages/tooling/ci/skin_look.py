#!/usr/bin/env python3
"""The skin look check (apps/docs/guides/edit-menus.md#the-skin-look-check).

    skin_look.py [--root DIR] [--list FILE] [--all]

skin_coverage.py asks that every screen has a sheet of its own in every skin. This check goes one level down: for
every element of every screen document and every skin that is not a base skin, it finds the look (colour, fill,
frame, font) that reaches the element from the generic layer (the document's own sheets and the base skins' sheets)
and that the skin's own sheets do not restyle. Each such rule of the generic layer, by sheet, selector and skin, is a
finding; one listed in the list file (with its reason, or `baseline` for debt from before the check) passes. The check
reads the files only, approximately on purpose: see the guide for the model. --all prints the listed ones too.
"""

from __future__ import annotations

import argparse
import re
import sys
from collections import defaultdict
from dataclasses import dataclass
from pathlib import Path

import yaml

import skin_coverage
from skin_look_rules import Element, Matcher, Rule, parse_rcss, parse_rml

DOC = "apps/docs/guides/edit-menus.md#the-skin-look-check"
UI = Path("packages/ui_classic/packs/ui_classic/ui")
PACK = Path("packages/ui_classic/packs/ui_classic")
LIST = Path("packages/tooling/ci/skin_look.yaml")
BASELINE = "baseline"
# Classes the engine puts on the elements it touches (PromptMarkup.cpp): a skin rule that needs one still covers.
ASSUMED_STATES = {".glyph"}
ENGINE_PREFIXES = ("glyph-", "family-", "face-")
TRANSPARENT = re.compile(r"^\s*(transparent|none|0|0dp|0px|#0000|#00000000|rgba\([^)]*,\s*0\s*\))\s*$")
LUA_STRING = re.compile(r"\"([a-z][a-z0-9_-]*)\"|'([a-z][a-z0-9_-]*)'")
LUA_PREFIX = re.compile(r"\"([a-z][a-z0-9_-]*-)\"\s*\.\.")
LUA_SET_CLASS = re.compile(r"set_class\(\s*\"([\w-]+)\"")


@dataclass
class Skin:
    id: str
    extends: str | None
    theme: list[str]
    screens: dict[str, list[str]]
    classes: dict[str, dict[str, list[str]]]


@dataclass(frozen=True)
class Finding:
    sheet: str
    selector: str
    skin: str
    screen: str
    element: str


@dataclass
class States:
    """What the UI Lua may do to classes at run time: every string literal may be a class it sets, the classes it
    turns on and off never hide an element for good, and a prefix joined to a value is any class with that prefix."""
    strings: set[str]
    toggled: set[str]
    prefixes: set[str]

    def __call__(self, cls: str) -> bool:
        return cls in self.strings or "." + cls in ASSUMED_STATES or cls.startswith(ENGINE_PREFIXES) or \
            any(cls.startswith(prefix) for prefix in self.prefixes)


def ui_states(ui: Path) -> States:
    states = States(set(), {"hidden"}, set())
    for lua in sorted(ui.rglob("*.lua")):
        if "skins" in lua.relative_to(ui).parts:
            continue
        text = lua.read_text(encoding="utf-8")
        states.strings |= {m.group(1) or m.group(2) for m in LUA_STRING.finditer(text)}
        states.toggled |= set(LUA_SET_CLASS.findall(text))
        states.prefixes |= set(LUA_PREFIX.findall(text))
    return states


def load_skins(ui: Path) -> dict[str, Skin]:
    skins = {}
    for path in sorted(ui.glob("skins/*/skin.yaml")):
        data = yaml.safe_load(path.read_text(encoding="utf-8")) or {}
        screens = {name: list(entry.get("styles") or []) for name, entry in (data.get("screens") or {}).items()
                   if isinstance(entry, dict)}
        classes = {name: dict(entry) for name, entry in (data.get("document_classes") or {}).items()}
        skin_id = str(data.get("id", path.parent.name))
        skins[skin_id] = Skin(skin_id, data.get("extends"), list(data.get("theme") or []), screens, classes)
    return skins


class Audit:
    def __init__(self, root: Path, base: set[str]) -> None:
        self.root, self.base = root, base
        self.skins = load_skins(root / UI)
        self.states = ui_states(root / UI)
        self.matcher = Matcher(self.states)
        self.cache: dict[Path, list[Rule]] = {}

    def rules(self, path: Path) -> list[Rule]:
        if path not in self.cache:
            name = str(path.relative_to(self.root / UI)) if path.is_relative_to(self.root / UI) else str(path)
            self.cache[path] = parse_rcss(path.read_text(encoding="utf-8"), name) if path.is_file() else []
        return self.cache[path]

    def sheet(self, skin: str, asset: str) -> Path:
        if asset.startswith("ui/"):
            return self.root / PACK / f"{asset}.rcss"
        return self.root / UI / "skins" / skin / f"{asset}.rcss"

    def chain(self, skin_id: str) -> list[Skin]:
        chain = [self.skins[skin_id]]
        while chain[0].extends in self.skins and self.skins[chain[0].extends] not in chain:
            chain.insert(0, self.skins[chain[0].extends])
        return chain

    def sheets_of(self, skins: list[Skin], screen: str) -> list[Path]:
        return [self.sheet(skin.id, asset) for skin in skins for asset in skin.theme + skin.screens.get(screen, [])]

    def matches(self, rules: list[Rule], element: Element):
        keys = element.keys()
        for rule in rules:
            found = self.matcher.selector(rule.selector, element) if rule.keys() & keys else None
            if found and found.ok and found.anchored:
                yield rule, found.states

    def hidden(self, elements: list[Element], rules: list[Rule]) -> set[int]:
        """The elements a stateless display: none hides, and their children."""
        hidden: set[int] = set()
        shown = [rule for rule in rules if rule.display]
        for order, rule in enumerate(shown):
            rule.order = order
        for element in elements:
            best, shown_sometimes = None, False
            for rule, states in self.matches(shown, element):
                toggled = any(c in self.states.toggled for _, part in rule.selector.parts for c in part.classes)
                shown_sometimes |= bool(states or toggled) and rule.display != "none"
                key = (rule.selector.specificity(), rule.order)
                best = (key, rule.display) if not (states or toggled) and (best is None or key > best[0]) else best
            parent_hidden = element.parent is not None and id(element.parent) in hidden
            if parent_hidden or (best is not None and best[1] == "none" and not shown_sometimes):
                hidden.add(id(element))
        return hidden

    def leaks(self, element: Element, generic: list[Rule], own: list[Rule]) -> list[Rule]:
        restyled = list(self.matches(own, element))
        found = []
        for rule, states in self.matches(generic, element):
            looks = [cat for cat, value in rule.cats.items()
                     if not (cat in ("fill", "frame") and TRANSPARENT.match(value))]
            if any(not self.covered(cat, rule, states, restyled) for cat in looks):
                found.append(rule)
        return found

    @staticmethod
    def covered(cat: str, rule: Rule, states: tuple[str, ...], restyled: list[tuple[Rule, tuple[str, ...]]]) -> bool:
        specificity = rule.selector.specificity()
        return any(cat in own.cats and own.selector.specificity() >= specificity
                   and set(own_states) - ASSUMED_STATES <= set(states) for own, own_states in restyled)

    def screen(self, screen: str) -> list[Finding]:
        document = self.root / UI / screen / "document.rml"
        parsed = parse_rml(document.read_text(encoding="utf-8"))
        documents = [(document.parent / href).resolve() for href in parsed.links]
        base = [skin for skin_id in sorted(self.base) if (skin := self.skins.get(skin_id))]
        findings = []
        for skin_id in sorted(set(self.skins) - self.base):
            chain = self.chain(skin_id)
            own = self.sheets_of([skin for skin in chain if skin.id not in self.base], screen)
            generic = [path for path in documents + self.sheets_of(base, screen) if path not in own]
            for element in parsed.elements:
                element.extra = {c for skin in chain for c in (skin.classes.get(screen) or {}).get(element.id or "", [])}
            generic_rules = [rule for path in generic for rule in self.rules(path)]
            own_rules = [rule for path in own for rule in self.rules(path)]
            hidden = self.hidden(parsed.elements, generic_rules + own_rules)
            for element in (element for element in parsed.elements if id(element) not in hidden):
                findings += [Finding(rule.sheet, rule.selector.text, skin_id, screen, element.name())
                             for rule in self.leaks(element, [r for r in generic_rules if r.cats],
                                                    [r for r in own_rules if r.cats])]
        return findings


def read_list(path: Path) -> list[dict]:
    data = yaml.safe_load(path.read_text(encoding="utf-8")) if path.is_file() else None
    return list((data or {}).get("allow") or [])


def list_problems(entries: list[dict], root: Path, skins: set[str], where: str) -> list[str]:
    errors, seen = [], set()
    for index, entry in enumerate(entries):
        name = f"{where}: entry {index + 1}"
        if not isinstance(entry, dict) or set(entry) != {"sheet", "selector", "skins", "reason"}:
            errors.append(f"error: {name} needs exactly sheet, selector, skins and reason")
            continue
        key = (entry["sheet"], entry["selector"])
        if not (root / UI / str(entry["sheet"])).is_file():
            errors.append(f"error: {name}: no sheet ui/{entry['sheet']}")
        errors += [f"error: {name}: no skin {skin}" for skin in entry["skins"] or [] if skin not in skins]
        if not str(entry["reason"]).strip():
            errors.append(f"error: {name}: the reason is empty")
        if key in seen:
            errors.append(f"error: {name} ({key[0]} {key[1]}) is listed twice")
        seen.add(key)
    return errors


def listed(entries: list[dict], finding: Finding) -> int | None:
    for index, entry in enumerate(entries):
        if entry["sheet"] == finding.sheet and entry["selector"] in ("*", finding.selector) \
                and finding.skin in (entry["skins"] or []):
            return index
    return None


def places_of(findings: list[Finding]) -> str:
    places = sorted({f"{finding.screen} {finding.element}" for finding in findings})
    return ", ".join(places[:3]) + (f" and {len(places) - 3} more" if len(places) > 3 else "")


def failure_text(rule: tuple[str, str], findings: list[Finding], where: str) -> str:
    skins = ", ".join(sorted({finding.skin for finding in findings}))
    return "\n".join([
        f"error: skin look: ui/{rule[0]} `{rule[1]}` gives its look to elements the skins {skins} do not restyle:"
        f" {places_of(findings)}",
        f"  restyle them in each skin's sheet for the screen (ui/skins/<skin>/<screen>/style.rcss), or, if the generic"
        f" look is right there, add {{sheet: {rule[0]}, selector: \"{rule[1]}\", skins: [...], reason: <why>}} to {where}",
        f"  see {DOC}",
    ])


def listed_text(rule: tuple[str, str], findings: list[Finding]) -> str:
    skins = ", ".join(sorted({finding.skin for finding in findings}))
    return f"listed: ui/{rule[0]} `{rule[1]}` ({skins}): {places_of(findings)}"


def check(root: Path, path: Path, show_all: bool) -> int:
    base, _ = skin_coverage.read_list(root / skin_coverage.LIST)
    audit = Audit(root, base)
    entries = read_list(root / path)
    errors = list_problems(entries, root, set(audit.skins), str(path))
    if errors:
        print("\n".join(errors))
        return 1
    screens = skin_coverage.screens_of(root / UI)
    unlisted: dict[tuple[str, str], list[Finding]] = defaultdict(list)
    known: dict[tuple[str, str], list[Finding]] = defaultdict(list)
    used: set[int] = set()
    for finding in (finding for screen in screens for finding in audit.screen(screen)):
        index = listed(entries, finding)
        used |= {index} if index is not None else set()
        (unlisted if index is None else known)[(finding.sheet, finding.selector)].append(finding)
    lines = [failure_text(rule, found, str(path)) for rule, found in sorted(unlisted.items())]
    lines += [listed_text(rule, found) for rule, found in sorted(known.items())] if show_all else []
    debt = sum(1 for entry in entries if str(entry["reason"]) == BASELINE)
    lines.append(f"skin look: {len(screens)} screens in {len(audit.skins) - len(base)} skins, "
                 f"{len(entries) - debt} rules allowed, {debt} baseline rules still to restyle")
    print("\n".join(lines))
    stale = [f"{entry['sheet']} {entry['selector']}" for index, entry in enumerate(entries) if index not in used]
    if stale:
        print(f"warning: {path}: these rules reach no element unstyled now, remove their entries: {'; '.join(stale)}")
    return 1 if unlisted else 0


def main(argv: list[str]) -> int:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--root", type=Path, default=Path(__file__).resolve().parents[3])
    parser.add_argument("--list", type=Path, default=LIST)
    parser.add_argument("--all", action="store_true", help="print the listed findings too")
    args = parser.parse_args(argv)
    return check(args.root, args.list, args.all)


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
