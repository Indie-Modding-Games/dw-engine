#!/usr/bin/env python3
"""Inventory of the partner clips of the species the rulesets add as partners.

For every species that `todas`, `oculto` and `oculto_mega` let in as a partner (the ones the original never raises),
it lists each clip the partner's field, care, gym, story and battle code asks for (the game pack's
animations/partner_clips.yaml `clips`) and each technique clip of its move row, and says how the game gets it: the
species' own model, a clip retargeted from a partner form (recipe in partner_clips.yaml), a made motion on its own idle
(procedural recipe), a stand-in of the ruleset patch (`clips`: missing id -> id it plays) or nothing (the field's idle or
walk, a gap). It reads the user's extracted content (the models' contracts and the species table), so it runs where the
disc was extracted.

It writes the generated part of modules/content/extra-species-animations.md in the documentation (a checkout of
dw-engine-docs, --docs) and of its Spanish page, between their two markers, and leaves the hand-written rest as it is. --check exits 1 when a page is not up to date or a gap is left.

Usage: packages/tooling/extra_species_animations.py [--content DIR] [--docs DIR] [--check]
"""

from __future__ import annotations

import argparse
import json
import os
import struct
import sys
from dataclasses import dataclass, field
from pathlib import Path

import yaml

ROOT = Path(__file__).resolve().parents[2]
PACK = ROOT / "packages" / "content" / "packs" / "game"
DEFAULT_DOCS = ROOT.parent / "dw-engine-docs" / "docs"
PAGES = {
    "en": Path("modules", "content", "extra-species-animations.md"),
    "es": Path("es", "modules", "content", "extra-species-animations.md"),
}
START = "<!-- generated: packages/tooling/extra_species_animations.py -->"
END = "<!-- end generated -->"
# The patch sections in the order a later one wins (a species species_extra or mega_step patches keeps that patch).
SECTIONS = ["rules/todas/all_species.yaml", "rules/oculto/species_extra.yaml", "rules/oculto_mega/mega_step.yaml"]

CLIP_NAMES = {
    "en": {0: "idle", 1: "idle tired", 2: "walk", 3: "walk tired", 4: "run", 5: "happy", 7: "unhappy", 8: "eat",
           9: "lie down to sleep", 10: "crouch (poop)", 11: "cheer (praise)", 12: "scared (scold)", 13: "refuse",
           14: "hurt", 15: "hungry", 16: "needs the toilet", 17: "sleepy", 18: "tired", 19: "sulk", 21: "gym 1",
           22: "gym 2", 23: "gym 3", 24: "gym 4", 25: "gym 5 (boosted scold)", 27: "gym work", 28: "reborn",
           33: "on guard", 34: "on guard weak", 35: "walk weak", 36: "battle walk", 37: "block", 40: "takes a hit",
           41: "hit from behind", 42: "victory pose", 43: "falls", 44: "gets up"},
    "es": {0: "reposo", 1: "reposo cansado", 2: "andar", 3: "andar cansado", 4: "correr", 5: "contento",
           7: "descontento", 8: "comer", 9: "tumbarse a dormir", 10: "agacharse (caca)", 11: "alegría (elogio)",
           12: "asustarse (regaño)", 13: "rechazar", 14: "herido", 15: "hambre", 16: "necesita el baño",
           17: "sueño", 18: "cansado", 19: "enfurruñarse", 21: "gimnasio 1", 22: "gimnasio 2", 23: "gimnasio 3",
           24: "gimnasio 4", 25: "gimnasio 5 (regaño fuerte)", 27: "trabajo de gimnasio", 28: "renacer",
           33: "en guardia", 34: "en guardia débil", 35: "andar débil", 36: "andar en combate", 37: "bloqueo",
           40: "recibe un golpe", 41: "golpe por detrás", 42: "pose de victoria", 43: "cae", 44: "se levanta"},
}
TEXT = {
    "en": {"species": "Species", "stage": "Stage", "donor": "Donor", "how": "How", "missing": "Missing in its model",
           "filled": "Filled", "left": "Left", "retarget": "retarget", "procedural": "made motion",
           "same": "same skeleton", "map": "bone map", "stand_in": "stand-in", "none": "—", "technique": "technique",
           "summary": "{species} species, {missing} clips missing in their own models; {left} left without a clip.",
           "clips": "Clips the partner plays", "id": "Id", "name": "Clip", "own": "Own models lacking it",
           "per_species": "Per species", "stages": {0: "—", 1: "Fresh", 2: "In-Training", 3: "Rookie",
                                                     4: "Champion", 5: "Ultimate"}},
    "es": {"species": "Especie", "stage": "Etapa", "donor": "Donante", "how": "Cómo", "missing": "Faltan en su modelo",
           "filled": "Rellenados", "left": "Quedan", "retarget": "retarget", "procedural": "movimiento hecho",
           "same": "mismo esqueleto", "map": "mapa de huesos", "stand_in": "sustituto", "none": "—",
           "technique": "técnica",
           "summary": "{species} especies, {missing} clips que faltan en sus propios modelos; {left} sin clip.",
           "clips": "Clips que reproduce el compañero", "id": "Id", "name": "Clip", "own": "Modelos propios sin él",
           "per_species": "Por especie", "stages": {0: "—", 1: "Bebé", 2: "Bebé II", 3: "Novato", 4: "Campeón",
                                                     5: "Perfecto"}},
}


@dataclass
class Species:
    id: str
    name: str
    level: int
    donor: str | None
    how: str
    missing: list[int] = field(default_factory=list)
    filled: dict[str, list[str]] = field(default_factory=dict)
    left: list[int] = field(default_factory=list)


def load(path: Path):
    with path.open(encoding="utf-8") as stream:
        return yaml.safe_load(stream)


def contract(content: Path, species: str) -> dict | None:
    path = content / "digimon" / species / "contract.yaml"
    return load(path) if path.exists() else None


def own_clips(content: Path, species: str) -> set[int]:
    found = contract(content, species)
    return {int(name.removeprefix("anim_")) for name in found["animations"]} if found else set()


def still_clips(content: Path, species: str) -> set[int]:
    """The clips of the species' model whose every channel holds one value (a still pose)."""
    path = content / "digimon" / species / "model.glb"
    if not path.exists():
        return set()
    data = path.read_bytes()
    length = struct.unpack_from("<I", data, 12)[0]
    gltf = json.loads(data[20:20 + length])
    blob = data[20 + length + 8:]
    widths = {"SCALAR": 1, "VEC2": 2, "VEC3": 3, "VEC4": 4}
    still = set()
    for animation in gltf.get("animations", []):
        moving = False
        for channel in animation["channels"]:
            accessor = gltf["accessors"][animation["samplers"][channel["sampler"]]["output"]]
            view = gltf["bufferViews"][accessor["bufferView"]]
            width = widths[accessor["type"]] * 4
            start = view.get("byteOffset", 0) + accessor.get("byteOffset", 0)
            values = blob[start:start + accessor["count"] * width]
            if any(values[i:i + width] != values[:width] for i in range(width, len(values), width)):
                moving = True
                break
        if not moving:
            still.add(int(animation["name"].removeprefix("anim_")))
    return still


def base_folder(content: Path) -> Path:
    for candidate in (content / "base", content):
        if (candidate / "data" / "digimon.yaml").exists():
            return candidate
    sys.exit(f"{content}: no extracted base pack (data/digimon.yaml)")


def move_row(table: dict, patch: dict, species: str) -> list:
    moves = patch.get("moves")
    if isinstance(moves, dict):
        return list(table[moves["copy"]]["moves"])
    row = list(table[species]["moves"])
    for move in moves or []:
        row[row.index(None)] = move
    return row


def inventory(content: Path) -> tuple[list[Species], list[int]]:
    base = base_folder(content)
    table = {row["id"]: row for row in load(base / "data" / "digimon.yaml")["digimon"]}
    raised = {row["digimon"] for row in load(base / "data" / "raise.yaml")["raise"]}
    book = load(PACK / "animations" / "partner_clips.yaml")
    patches: dict[str, dict] = {}
    for section in SECTIONS:
        for species, patch in (load(PACK / section).get("species") or {}).items():
            patches[species] = patch
    clips = list(book["clips"])
    first = book["first_technique"]
    result = []
    for species in sorted(patches, key=lambda s: table[s]["index"]):
        if species in raised:
            continue
        patch = patches[species]
        recipe = book["species"].get(species)
        own = own_clips(base, species)
        donor_clips = own_clips(base, recipe["donor"]) if recipe else set()
        keep_all = recipe is not None and recipe.get("keep") == "all"
        kept = own if keep_all else own & set(recipe.get("keep", [])) if recipe else own
        row = move_row(table, patch, species)
        wanted = clips + [first + slot for slot, move in enumerate(row) if move]
        if recipe and not keep_all:
            wanted += [clip for clip in sorted(donor_clips) if clip >= first and clip not in wanted]
        mode = "procedural" if recipe and recipe.get("mode") == "procedural" else "retarget"
        how = "own" if not recipe else mode if mode == "procedural" else (
            "same" if recipe["bones"] == "same" else "map")
        entry = Species(species, table[species]["name"], table[species]["level"],
                        recipe["donor"] if recipe else None, how)
        own_still = still_clips(base, species)
        donor_still = still_clips(base, recipe["donor"]) if recipe else set()
        have = set(own) - own_still
        stand_ins = {int(k): int(v) for k, v in (patch.get("clips") or {}).items()}
        for clip in wanted:
            if clip not in own or clip in own_still:
                entry.missing.append(clip)
            if clip in kept and clip not in own_still:
                continue
            made = recipe and clip in donor_clips and (clip in clips or not keep_all) and clip not in kept
            if made and clip not in donor_still:
                entry.filled.setdefault(mode, []).append(str(clip))
                have.add(clip)
            elif clip not in own or clip in own_still or made:
                entry.filled.setdefault("pending", []).append(str(clip))
        for clip in list(entry.filled.pop("pending", [])):
            source = stand_ins.get(int(clip))
            if source is not None and source in have:
                entry.filled.setdefault("stand_in", []).append(f"{clip}→{source}")
                have.add(int(clip))
            else:
                entry.left.append(int(clip))
        entry.missing = sorted(set(entry.missing))
        result.append(entry)
    lacking = {clip: sum(1 for s in result if clip in s.missing) for clip in clips}
    return result, [lacking[clip] for clip in clips]


def render(lang: str, species: list[Species], lacking: list[int]) -> str:
    text = TEXT[lang]
    names = CLIP_NAMES[lang]
    book = load(PACK / "animations" / "partner_clips.yaml")
    missing = sum(len(s.missing) for s in species)
    left = sum(len(s.left) for s in species)
    out = [START, "", text["summary"].format(species=len(species), missing=missing, left=left), "",
           f"### {text['clips']}", "", f"| {text['id']} | {text['name']} | {text['own']} |", "|---|---|---|"]
    for clip, count in zip(book["clips"], lacking):
        out.append(f"| {clip} | {names[clip]} | {count} |")
    out += ["", f"### {text['per_species']}", "",
            f"| {text['species']} | {text['stage']} | {text['donor']} | {text['how']} | {text['missing']} | "
            f"{text['filled']} | {text['left']} |", "|---|---|---|---|---|---|---|"]
    for entry in species:
        filled = "; ".join(f"{text[kind]}: {' '.join(items)}" for kind, items in entry.filled.items())
        how = text.get(entry.how, entry.how)
        out.append(f"| `{entry.id}` {entry.name} | {text['stages'].get(entry.level, '—')} | "
                   f"{'`' + entry.donor + '`' if entry.donor else text['none']} | {how} | {len(entry.missing)} | "
                   f"{filled or text['none']} | {' '.join(map(str, entry.left)) or 0} |")
    out += ["", END]
    return "\n".join(out)


def splice(page: Path, generated: str) -> str:
    current = page.read_text(encoding="utf-8")
    if START not in current or END not in current:
        sys.exit(f"{page}: the markers are missing")
    head, rest = current.split(START, 1)
    _, tail = rest.split(END, 1)
    return head + generated + tail


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--content", type=Path, default=os.environ.get("DWE_CONTENT"),
                        help="the extracted content folder (default: $DWE_CONTENT)")
    parser.add_argument("--docs", type=Path, default=DEFAULT_DOCS, help="the docs folder of a dw-engine-docs checkout")
    parser.add_argument("--check", action="store_true", help="exit 1 when a page is stale or a gap is left")
    args = parser.parse_args()
    if args.content is None:
        sys.exit("give --content or set DWE_CONTENT")
    if not args.docs.is_dir():
        sys.exit(f"{args.docs}: no documentation (pass --docs)")
    species, lacking = inventory(args.content)
    stale = False
    for lang, name in PAGES.items():
        page = args.docs / name
        updated = splice(page, render(lang, species, lacking))
        if args.check:
            stale |= updated != page.read_text(encoding="utf-8")
        else:
            page.write_text(updated, encoding="utf-8")
    gaps = sum(len(s.left) for s in species)
    if args.check and (stale or gaps):
        print(f"stale page: {stale}; clips left without a clip: {gaps}", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
