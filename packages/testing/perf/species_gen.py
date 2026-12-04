#!/usr/bin/env python3
"""Synthetic species for the performance budget (apps/docs/guides/perf-budget.md).

    species_gen.py folders <out> [--count N]   species folders, as the launcher installs them (--species <out>)
    species_gen.py pack <out> [--count N]      the same species as one mods pack (--mods <out>), for a build
                                               that predates species folders

Every species is made up: the stats come from its number, the model and icon are the sample species' made-up files
(packages/content/examples/species/sample.pebblemon). The species come in lines of five levels; each form evolves
from the one before it, so the catalog has edges to resolve as well as rows.
"""

from __future__ import annotations

import argparse
import shutil
import sys
from dataclasses import dataclass
from pathlib import Path

AUTHOR = "perf"
LANGUAGES = ("de", "en", "es", "fr", "ja", "ko", "pt", "ru", "zh")
LINE_LENGTH = 5
MOVE_SLOTS = 16
SAMPLE = Path(__file__).resolve().parents[2] / "content/examples/species/sample.pebblemon"
FOODS = ("meat", "fish", "vegetable", "fruit")


@dataclass(frozen=True)
class Species:
    number: int

    @property
    def name(self) -> str:
        return f"s{self.number:04d}"

    @property
    def folder_id(self) -> str:
        return f"{AUTHOR}.{self.name}"

    @property
    def content_id(self) -> str:
        return f"{AUTHOR}:{self.name}"

    @property
    def level(self) -> int:
        return self.number % LINE_LENGTH + 1

    @property
    def parent(self) -> Species | None:
        return Species(self.number - 1) if self.level > 1 else None

    def stat(self, base: int) -> int:
        return base + (self.number * 37) % 97 + self.level * 40

    @property
    def title(self) -> str:
        return f"Perf form {self.number}"


def species_yaml(species: Species) -> str:
    food = FOODS[species.number % len(FOODS)]
    return (
        f"format: 1\nid: {species.folder_id}\nlevel: {species.level}\ntype: {species.number % 3}\n"
        f"size: {{ radius: {80 + species.level * 10}, height: {150 + species.level * 20} }}\n"
        f"stats: {{ hp: {species.stat(500)}, mp: {species.stat(300)}, offense: {species.stat(50)}, "
        f"defense: {species.stat(60)}, speed: {species.stat(40)}, brains: {species.stat(45)} }}\n"
        "care:\n  hunger_hours: [7, 12, 18]\n  energy_cap: 60\n  energy_usage: 2\n  poop_timer: 20\n"
        f"  poop_size: 6\n  favorite_food: {food}\n  weight: {10 + species.level * 5}\n"
        "  view: { x: 600, y: 200, z: -2000 }\n"
    )


def evolution_yaml(parent: Species) -> str:
    return (
        f"from:\n  - species: {parent.folder_id}\n"
        "    requires: { stats: { defense: 100 }, care_mistakes: { max: 3 }, weight: 25 }\n    priority: 10\n"
    )


def write_folder(out: Path, species: Species) -> None:
    folder = out / species.folder_id
    (folder / "text").mkdir(parents=True, exist_ok=True)
    (folder / "species.yaml").write_text(species_yaml(species), encoding="utf-8")
    for name in ("model.glb", "icon.png", "contract.yaml"):
        shutil.copyfile(SAMPLE / name, folder / name)
    if species.parent is not None:
        (folder / "evolution.yaml").write_text(evolution_yaml(species.parent), encoding="utf-8")
        (folder / "chart.yaml").write_text(f"near: {species.parent.folder_id}\n", encoding="utf-8")
    for language in LANGUAGES:
        text = f'name: "{species.title}"\ndescription: "A made-up form for the performance budget."\n'
        (folder / "text" / f"{language}.yaml").write_text(text, encoding="utf-8")


def write_folders(out: Path, all_species: list[Species]) -> None:
    for species in all_species:
        write_folder(out, species)
    enabled = "".join(f"  - {species.folder_id}\n" for species in all_species)
    (out / "load_order.yaml").write_text(f"format: 1\nenabled:\n{enabled}", encoding="utf-8")


def digimon_row(species: Species) -> str:
    moves = ", ".join(["null"] * MOVE_SLOTS)
    return (
        f'- id: "{species.content_id}"\n  name: "{species.title}"\n  file_name: null\n  bone_count: 1\n'
        f"  radius: {80 + species.level * 10}\n  height: {150 + species.level * 20}\n  type: {species.number % 3}\n"
        f"  level: {species.level}\n  special: [0, null, null]\n  drop_item: null\n  drop_chance: 0\n"
        f"  moves: [{moves}]\n"
    )


def raise_row(species: Species) -> str:
    food = FOODS[species.number % len(FOODS)]
    return (
        f'- digimon: "{species.content_id}"\n  hunger_times: [7, 12, 18]\n  energy_cap: 60\n'
        "  energy_threshold: 0\n  energy_usage: 2\n  poop_timer: 20\n  unknown_0e: 0\n  poop_size: 6\n"
        f'  favorite_food: "{food}"\n  sleep_cycle: 0\n  favored_region: 0\n  training_type: 0\n'
        f"  default_weight: {10 + species.level * 5}\n  view: {{x: 600, y: 200, z: -2000}}\n"
    )


def write_pack(out: Path, all_species: list[Species]) -> None:
    (out / "data").mkdir(parents=True, exist_ok=True)
    manifest = f'id: "{AUTHOR}"\nversion: "1.0.0"\nlayer: "mods"\napi: "1.4"\nname:\n  en: "Species by {AUTHOR}"\n'
    manifest += 'dependencies:\n- id: "base"\n  min_version: "0.1.0"\n'
    (out / "pack.yaml").write_text(manifest, encoding="utf-8")
    rows = "".join(digimon_row(species) for species in all_species)
    (out / "data/digimon.yaml").write_text(f"digimon:\n{rows}", encoding="utf-8")
    rows = "".join(raise_row(species) for species in all_species)
    (out / "data/raise.yaml").write_text(f"raise:\n{rows}", encoding="utf-8")
    for language in LANGUAGES:
        names = "".join(f'digimon_names.{species.name}: "{species.title}"\n' for species in all_species)
        (out / "text" / language).mkdir(parents=True, exist_ok=True)
        (out / "text" / language / f"{AUTHOR}.yaml").write_text(names, encoding="utf-8")
    for species in all_species:
        folder = out / "digimon" / AUTHOR / species.name
        folder.mkdir(parents=True, exist_ok=True)
        for name in ("model.glb", "contract.yaml"):
            shutil.copyfile(SAMPLE / name, folder / name)


def main(argv: list[str]) -> int:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("shape", choices=("folders", "pack"))
    parser.add_argument("out", type=Path)
    parser.add_argument("--count", type=int, default=1000)
    args = parser.parse_args(argv)
    if args.out.exists():
        shutil.rmtree(args.out)
    args.out.mkdir(parents=True)
    all_species = [Species(number) for number in range(args.count)]
    (write_folders if args.shape == "folders" else write_pack)(args.out, all_species)
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
