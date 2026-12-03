#!/usr/bin/env python3
"""Builds the poop cleanup's trash bin (packages/content/packs/game/props/trash_bin.glb): our own low-poly model of a green
octagonal park bin with a domed lid, a pale band and a small bag sign, textured by a small painted atlas. It is in world
space and units (100 = one collision cell, +Y up) and stands inside one cell around its origin, its sign to +Z, as
field/trash_bins.yaml places it. Standard library only; the noise is seeded, so the output is the same on every run.

Usage: packages/tooling/art/make_trash_bin.py [output file]
"""

import math
import random
import sys
from pathlib import Path

from make_toilet_booth import ATLAS, Mesh, glb, png, region

# The atlas's four 64 x 64 corners: painted metal, the band with the sign, the lid, the dark rim and foot.
METAL, BAND, LID, RIM = (0, 0), (64, 0), (0, 64), (64, 64)
SIDES = 8


def atlas():
    rng = random.Random(461)
    pixels = [[(0, 0, 0, 255)] * ATLAS for _ in range(ATLAS)]

    def paint(corner, colour_at):
        ox, oy = corner
        for y in range(64):
            for x in range(64):
                r, g, b = colour_at(x, y)
                grain = rng.randint(-7, 7)
                pixels[oy + y][ox + x] = (*(max(0, min(255, c + grain)) for c in (r, g, b)), 255)

    # Green slats with a darker groove every 8 pixels.
    def metal(x, y):
        if x % 8 == 0:
            return 30, 78, 46
        return 52, 128, 72

    # A cream band with a bag and scoop drawn in dark green, no words.
    sign = [
        "....##....",
        "...#..#...",
        "..######..",
        ".########.",
        ".########.",
        ".########.",
        ".########.",
        "..######..",
    ]

    def band(x, y):
        gx, gy = x - 27, y - 28
        if 0 <= gy < len(sign) and 0 <= gx < len(sign[gy]) and sign[gy][gx] == "#":
            return 30, 78, 46
        return (34, 92, 54) if y < 4 or y > 59 else (226, 220, 190)

    # A lighter lid, worn at the edge.
    def lid(x, y):
        return (70, 150, 88) if (x * 5 + y * 3) % 17 > 1 else (96, 170, 110)

    def rim(x, y):
        return 38, 44, 40

    paint(METAL, metal)
    paint(BAND, band)
    paint(LID, lid)
    paint(RIM, rim)
    return png(ATLAS, pixels)


def ring(radius, y):
    """The corners of an octagon at a height, the first side (from corner 0 to 1) facing +Z."""
    step = 2 * math.pi / SIDES
    return [(radius * math.sin((i - 0.5) * step), y, radius * math.cos((i - 0.5) * step)) for i in range(SIDES)]


def band_between(mesh, low, high, uv, front_uv=None):
    """The sides between two rings, counter-clockwise from outside; the one facing +Z gets front_uv."""
    for i in range(SIDES):
        j = (i + 1) % SIDES
        mesh.quad([low[i], low[j], high[j], high[i]], front_uv if front_uv and i == 0 else uv)


def cap(mesh, rim_ring, top, uv):
    """A cone from a ring to a point above its middle (or a flat cap at its height)."""
    for i in range(SIDES):
        j = (i + 1) % SIDES
        mesh.quad([rim_ring[i], rim_ring[j], top, top], uv)


def trash_bin():
    mesh = Mesh()
    metal, band, lid, rim = region(METAL), region(BAND), region(LID), region(RIM)
    foot = ring(30, 0)
    base = ring(34, 8)
    waist = ring(36, 52)
    shoulder = ring(38, 78)
    lip = ring(42, 82)
    lid_low = ring(42, 90)
    band_between(mesh, foot, base, rim)
    band_between(mesh, base, waist, metal)
    band_between(mesh, waist, shoulder, metal, band)
    band_between(mesh, shoulder, lip, rim)
    band_between(mesh, lip, lid_low, rim)
    cap(mesh, lid_low, (0, 110, 0), lid)
    cap(mesh, list(reversed(foot)), (0, 0, 0), rim)
    # The lid's knob.
    knob_low, knob_high = ring(6, 108), ring(6, 116)
    band_between(mesh, knob_low, knob_high, rim)
    cap(mesh, knob_high, (0, 118, 0), rim)
    return mesh


def main():
    root = Path(__file__).resolve().parents[3]
    out = Path(sys.argv[1]) if len(sys.argv) > 1 else root / "packages/content/packs/game/props/trash_bin.glb"
    out.parent.mkdir(parents=True, exist_ok=True)
    out.write_bytes(glb(trash_bin(), atlas(), "trash_bin", "trash_bin", "packages/tooling/art/make_trash_bin.py"))
    print(out)


if __name__ == "__main__":
    main()
