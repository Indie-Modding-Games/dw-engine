#!/usr/bin/env python3
"""Builds the poop cleanup's trash bin (packages/content/packs/game/props/trash_bin.glb): our own low-poly model of a green
octagonal park bin with a domed lid, a pale band and a small bag sign, textured by a small painted atlas. It is in world
space and units (100 = one collision cell, +Y up) and stands inside one cell around its origin, its sign to +Z, as
field/trash_bins.yaml places it. Standard library only; the noise is seeded, so the output is the same on every run.

Usage: packages/tooling/art/make_trash_bin.py [output file]
"""

import json
import math
import random
import struct
import sys
import zlib
from pathlib import Path

ATLAS = 128
# The atlas's four 64 x 64 corners: painted metal, the band with the sign, the lid, the dark rim and foot.
METAL, BAND, LID, RIM = (0, 0), (64, 0), (0, 64), (64, 64)
SIDES = 8


def png(size, pixels):
    def chunk(kind, data):
        return struct.pack(">I", len(data)) + kind + data + struct.pack(">I", zlib.crc32(kind + data) & 0xFFFFFFFF)

    rows = b"".join(b"\x00" + bytes(c for x in range(size) for c in pixels[y][x]) for y in range(size))
    header = struct.pack(">IIBBBBB", size, size, 8, 6, 0, 0, 0)
    return b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", header) + chunk(b"IDAT", zlib.compress(rows, 9)) + chunk(b"IEND", b"")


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


def region(corner, rows=(0, 64)):
    """UVs of an atlas corner, or of a band of its rows."""
    u0, u1 = corner[0] / ATLAS, (corner[0] + 64) / ATLAS
    v0, v1 = (corner[1] + rows[0]) / ATLAS, (corner[1] + rows[1]) / ATLAS
    return u0, v0, u1, v1


class Mesh:
    def __init__(self):
        self.positions, self.normals, self.uvs, self.indices = [], [], [], []

    def quad(self, corners, uv):
        """A face from four corners, counter-clockwise seen from outside, with its flat normal."""
        a, b, c, d = corners
        e1 = [b[i] - a[i] for i in range(3)]
        e2 = [d[i] - a[i] for i in range(3)]
        n = [e1[1] * e2[2] - e1[2] * e2[1], e1[2] * e2[0] - e1[0] * e2[2], e1[0] * e2[1] - e1[1] * e2[0]]
        length = sum(c * c for c in n) ** 0.5 or 1.0
        n = [c / length for c in n]
        u0, v0, u1, v1 = uv
        base = len(self.positions)
        for corner, tex in zip(corners, [(u0, v1), (u1, v1), (u1, v0), (u0, v0)]):
            self.positions.append(corner)
            self.normals.append(n)
            self.uvs.append(tex)
        self.indices += [base, base + 1, base + 2, base, base + 2, base + 3]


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


def glb(mesh, texture, name, material, generator):
    blobs, views, accessors = [], [], []

    def add(data, target=None):
        offset = sum(len(b) for b in blobs)
        pad = (-offset) % 4
        if pad:
            blobs.append(b"\x00" * pad)
            offset += pad
        blobs.append(data)
        view = {"buffer": 0, "byteOffset": offset, "byteLength": len(data)}
        if target:
            view["target"] = target
        views.append(view)
        return len(views) - 1

    def accessor(values, fmt, component, kind, extra=None):
        flat = [c for v in values for c in (v if isinstance(v, (list, tuple)) else [v])]
        view = add(struct.pack("<%d%s" % (len(flat), fmt), *flat), 34963 if kind == "SCALAR" else 34962)
        entry = {"bufferView": view, "componentType": component, "count": len(values), "type": kind}
        entry.update(extra or {})
        accessors.append(entry)
        return len(accessors) - 1

    lows = [min(p[i] for p in mesh.positions) for i in range(3)]
    highs = [max(p[i] for p in mesh.positions) for i in range(3)]
    position = accessor(mesh.positions, "f", 5126, "VEC3", {"min": lows, "max": highs})
    normal = accessor(mesh.normals, "f", 5126, "VEC3")
    uv = accessor(mesh.uvs, "f", 5126, "VEC2")
    index = accessor(mesh.indices, "H", 5123, "SCALAR")
    image = add(texture)
    document = {
        "asset": {"version": "2.0", "generator": generator},
        "scene": 0,
        "scenes": [{"nodes": [0]}],
        "nodes": [{"name": name, "mesh": 0}],
        "meshes": [{"primitives": [{"attributes": {"POSITION": position, "NORMAL": normal, "TEXCOORD_0": uv},
                                    "indices": index, "material": 0}]}],
        "materials": [{"name": material, "pbrMetallicRoughness": {"baseColorTexture": {"index": 0},
                                                                 "metallicFactor": 0.0}}],
        "textures": [{"source": 0, "sampler": 0}],
        "samplers": [{"magFilter": 9728, "minFilter": 9728, "wrapS": 33071, "wrapT": 33071}],
        "images": [{"bufferView": image, "mimeType": "image/png"}],
        "bufferViews": views,
        "accessors": accessors,
    }
    binary = b"".join(blobs)
    binary += b"\x00" * ((-len(binary)) % 4)
    document["buffers"] = [{"byteLength": len(binary)}]
    text = json.dumps(document, separators=(",", ":")).encode()
    text += b" " * ((-len(text)) % 4)
    chunks = struct.pack("<II", len(text), 0x4E4F534A) + text + struct.pack("<II", len(binary), 0x004E4942) + binary
    return struct.pack("<III", 0x46546C67, 2, 12 + len(chunks)) + chunks


def main():
    root = Path(__file__).resolve().parents[3]
    out = Path(sys.argv[1]) if len(sys.argv) > 1 else root / "packages/content/packs/game/props/trash_bin.glb"
    out.parent.mkdir(parents=True, exist_ok=True)
    out.write_bytes(glb(trash_bin(), atlas(), "trash_bin", "trash_bin", "packages/tooling/art/make_trash_bin.py"))
    print(out)


if __name__ == "__main__":
    main()
