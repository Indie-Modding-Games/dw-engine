#!/usr/bin/env python3
"""Writes a pack's world_map/chart.yaml (schema world_chart.schema.json) from the map editor's data: zones, places, roads
and where each map of the game sits. The lands and pictures, written by hand, come from a second file and go first.

    make_world_chart.py MAP.json --head HEAD.yaml --out CHART.yaml [--slots LAYOUT.yaml] [--texts TEXTS.csv]
                        [--over BASE.json] [--pack PACK]

MAP.json holds `areas` (n: name, g: about, d: main place, o: outlines), `places` (a: zone, p: spot, l: name,
s: services, u: the place it hangs from, how), `links` ([from, to, kind, path]) and `maps` (id: [place, spot, name]).
LAYOUT.yaml gives each zone's slot of main.map_names; a zone it does not list takes the text world_map_zones.<id>.
TEXTS.csv receives the names and lines to translate, one `key,text` per row: world_map_places.<id>
and world_map_zones.<id>. PACK is the id of the pack a layer belongs to: its maps are PACK:<id>, and its texts
PACK_places.<id> and PACK_zones.<id>.
"""

from __future__ import annotations

import argparse
import csv
import json
import re
from pathlib import Path

BASE_TABLE = "world_map"
KINDS = {"ferry": "boat"}
SERVICES = {
    "aseo": "toilet", "tienda": "shop", "guardar": "save", "vuelo": "bird", "arena": "arena",
    "restaurante": "restaurant", "cartas": "cards", "entrenar": "training", "barco": "boat",
    "bebidas": "drinks", "pesca": "fishing", "juego": "play",
}
HANGING = {"Bajo": "below", "Dentro de": "inside"}
# The data keeps both ends of a road in order of name; a fall starts at the upper one.
FALLS_INTO = {"gcan07"}
REGION = re.compile(r"\{id: (\w+), name: (\d+)")


def point(at: list[float]) -> str:
    return f"[{at[0]:g}, {at[1]:g}]"


def points(path: list[list[float]]) -> str:
    return "[" + ", ".join(point(at) for at in path) + "]"


def zone_lines(zone: str, data: dict, slots: dict[str, str], table: str) -> list[str]:
    name = slots.get(zone, f"{table}_zones.{zone}")
    lines = [
        f"  - id: {zone}",
        f"    name: {name}",
        f"    about: {table}_zones.{zone}_about",
        f"    main: {data['d']}",
        f"    at: {point(data['at'])}",
    ]
    if data["o"]:
        lines.append("    outlines:")
        lines += [f"      - {points(outline)}" for outline in data["o"]]
    return lines


def place_line(place: str, data: dict, table: str) -> str:
    name = f"{table}_places.{place.lower()}"
    parts = [f"id: {place}", f"zone: {data['a']}", f"at: {point(data['p'])}", f"name: {name}"]
    if data["s"]:
        parts.append("services: [" + ", ".join(SERVICES[service] for service in data["s"]) + "]")
    if "u" in data:
        parts.append(f"{HANGING[data['how']]}: {data['u']}")
    return "  - {" + ", ".join(parts) + "}"


def road_line(link: list) -> str:
    start, end, kind, path = link
    if kind == "fall" and start in FALLS_INTO:
        start, end, path = end, start, path[::-1]
    return f"  - {{from: {start}, to: {end}, kind: {KINDS.get(kind, kind)}, path: {points(path)}}}"


def map_line(map_id: str, spot: list, pack: str | None) -> str:
    place, at, _ = spot
    name = f'"{pack}:{map_id}"' if pack else map_id
    return f"  {name}: {{place: {place}, at: {point(at)}}}"


def drop_scenery(data: dict, known: dict) -> None:
    """A place no map of the game is in only marks its zone's spot."""
    used = {spot[0] for spot in data["maps"].values()}
    ways = {end: start for start, end, *_ in data["links"]}
    for zone in data["areas"].values():
        zone["at"] = data["places"][zone["d"]]["p"]
        zone["d"] = zone["d"] if zone["d"] in used else ways[zone["d"]]
    data["places"] = {place: body for place, body in data["places"].items() if place in used}
    ends = {**data["places"], **known}
    data["links"] = [link for link in data["links"] if link[0] in ends and link[1] in ends]


def chart(data: dict, head: str, slots: dict[str, str], pack: str | None) -> str:
    table = pack or BASE_TABLE
    lines = [head.rstrip(), "zones:"]
    for zone, body in data["areas"].items():
        lines += zone_lines(zone, body, slots, table)
    lines += ["places:", *(place_line(*place, table) for place in data["places"].items())]
    lines += ["roads:", *(road_line(link) for link in data["links"])]
    lines += ["maps:", *(map_line(*spot, pack) for spot in data["maps"].items())]
    return "\n".join(lines) + "\n"


def texts(data: dict, slots: dict[str, str], table: str) -> list[tuple[str, str]]:
    rows = [(f"{table}_places.{place.lower()}", body["l"]) for place, body in data["places"].items()]
    for zone, body in data["areas"].items():
        if zone not in slots:
            rows.append((f"{table}_zones.{zone}", body["n"]))
        rows.append((f"{table}_zones.{zone}_about", body["g"]))
    return rows


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("map", type=Path)
    parser.add_argument("--head", type=Path, required=True)
    parser.add_argument("--out", type=Path, required=True)
    parser.add_argument("--slots", type=Path)
    parser.add_argument("--texts", type=Path)
    parser.add_argument("--over", type=Path, help="the MAP.json of the map this one is a layer of")
    parser.add_argument("--pack", help="the id of the pack the layer belongs to")
    options = parser.parse_args()
    data = json.loads(options.map.read_text(encoding="utf-8"))
    known = json.loads(options.over.read_text(encoding="utf-8"))["places"] if options.over else {}
    drop_scenery(data, known)
    slots = dict(REGION.findall(options.slots.read_text(encoding="utf-8"))) if options.slots else {}
    head = options.head.read_text(encoding="utf-8")
    options.out.write_text(chart(data, head, slots, options.pack), encoding="utf-8")
    if options.texts:
        with options.texts.open("w", encoding="utf-8", newline="") as out:
            csv.writer(out).writerows(texts(data, slots, options.pack or BASE_TABLE))


if __name__ == "__main__":
    main()
