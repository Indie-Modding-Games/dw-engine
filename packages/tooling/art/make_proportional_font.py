#!/usr/bin/env python3
"""Builds the original skin's proportional font (apps/docs/architecture/ui.md, "Original look") from its glyph
sources: packages/tooling/art/proportional_font/glyphs.txt and condensed.txt become the game pack's
font/proportional.png (an atlas of 12 x 11 cells, ink opaque white) and font/proportional_meta.yaml (the glyphs, the
kerning pairs and the condensed lowercase), the files ui::BitmapFont reads.

Usage:
  python3 packages/tooling/art/make_proportional_font.py          writes both files
  python3 packages/tooling/art/make_proportional_font.py --check  fails when they differ from the sources
"""

from __future__ import annotations

import argparse
import struct
import sys
import zlib
from pathlib import Path

ROOT = Path(__file__).resolve().parents[3]
SOURCES = Path(__file__).resolve().parent / "proportional_font"
PACK = ROOT / "packages/content/packs/game/font"
ATLAS = PACK / "proportional.png"
META = PACK / "proportional_meta.yaml"

CELL_W, CELL_H = 12, 11
COLUMNS = 16
GAP = 1
SPACE_ADVANCE = 4
DIGITS = "0123456789"
# Characters the texts write that the font draws with another glyph's picture.
ALIASES = {"'": "’‘", '"': "“”", "–": "‐‑"}


def read_glyphs(path: Path) -> tuple[list[tuple[str, int | None, list[str]]], list[tuple[str, str, int]]]:
    glyphs: list[tuple[str, int | None, list[str]]] = []
    kerning: list[tuple[str, str, int]] = []
    lines = path.read_text(encoding="utf-8").splitlines()
    i = 0
    while i < len(lines):
        line = lines[i]
        i += 1
        if not line.strip() or line.startswith(";"):
            continue
        words = line.split(" ")
        if words[0] == "kern" and len(words) == 4:
            kerning.append((words[1], words[2], int(words[3])))
            continue
        if words[0] != "glyph" or len(words) not in (2, 3) or len(words[1]) != 1:
            sys.exit(f"{path.name}:{i}: expected `glyph CHAR [ADVANCE]` or `kern LEFTS RIGHTS DELTA`")
        rows = lines[i : i + CELL_H]
        i += CELL_H
        if len(rows) != CELL_H or any(len(r) > CELL_W or set(r) - {"#", "."} for r in rows):
            sys.exit(f"{path.name}: glyph {words[1]!r}: {CELL_H} rows of up to {CELL_W} '#' or '.'")
        glyphs.append((words[1], int(words[2]) if len(words) == 3 else None, [r.ljust(CELL_W, ".") for r in rows]))
    return glyphs, kerning


def ink_columns(rows: list[str]) -> list[int]:
    return [c for c in range(CELL_W) if any(r[c] == "#" for r in rows)]


def to_pixel(rows: list[str], advance: int | None) -> tuple[int, list[str]]:
    """The glyph with its ink at column 0 and an advance of its ink + GAP, or as drawn with an explicit advance."""
    cols = ink_columns(rows)
    if not cols:
        return (advance if advance is not None else SPACE_ADVANCE), rows
    left, right = cols[0], cols[-1]
    if advance is None:
        rows = [r[left:] + "." * left for r in rows]
        right -= left
        advance = right + 1 + GAP
    if advance < right + 1 + GAP:
        sys.exit(f"a glyph whose ink ends in column {right} needs an advance of at least {right + 1 + GAP}")
    return advance, rows


def tabular(digits: dict[str, tuple[int, list[str]]]) -> dict[str, tuple[int, list[str]]]:
    """Every digit at the widest digit's advance, its ink centred, so numbers line up in columns."""
    advance = max(a for a, _ in digits.values())
    out = {}
    for d, (_, rows) in digits.items():
        cols = ink_columns(rows)
        pad = (advance - GAP - (cols[-1] - cols[0] + 1)) // 2
        out[d] = (advance, ["." * pad + r[cols[0] :][: CELL_W - pad] for r in rows])
    return out


def ink_touches(left: tuple[int, list[str]], right: list[str], delta: int) -> int | None:
    """The first row where `right` drawn after `left` with the kerning `delta` would touch its ink, or None."""
    advance, rows = left
    for r in range(CELL_H):
        la = [c for c in range(CELL_W) if rows[r][c] == "#"]
        lb = [c for c in range(CELL_W) if right[r][c] == "#"]
        if la and lb and advance + delta + lb[0] - la[-1] < 2:
            return r
    return None


def kerning_pairs(kerning, placed) -> list[tuple[str, str, int]]:
    """The groups of pairs, refusing a character without a glyph and a pair whose ink would touch on some row."""
    pairs = {(a, b): delta for lefts, rights, delta in reversed(kerning) for a in lefts for b in rights}
    for (a, b), delta in pairs.items():
        if a not in placed or b not in placed:
            sys.exit(f"kern {a}{b}: {a if a not in placed else b!r} has no glyph")
        row = ink_touches(placed[a], placed[b][1], delta)
        if row is not None:
            sys.exit(f"kern {a}{b} {delta} makes their ink touch on row {row}")
    return kerning


def png(width: int, height: int, rgba: bytes) -> bytes:
    def chunk(kind: bytes, data: bytes) -> bytes:
        return struct.pack(">I", len(data)) + kind + data + struct.pack(">I", zlib.crc32(kind + data) & 0xFFFFFFFF)

    raw = b"".join(b"\x00" + rgba[y * width * 4 : (y + 1) * width * 4] for y in range(height))
    header = struct.pack(">IIBBBBB", width, height, 8, 6, 0, 0, 0)
    return b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", header) + chunk(b"IDAT", zlib.compress(raw, 9)) + chunk(b"IEND", b"")


def stamp(pixels: bytearray, width: int, x: int, y: int, rows: list[str]) -> None:
    """Draws a glyph's ink as opaque white into the atlas at its cell's top left."""
    for r, row in enumerate(rows):
        for c in (c for c, ink in enumerate(row) if ink == "#"):
            at = ((y + r) * width + x + c) * 4
            pixels[at : at + 4] = b"\xff\xff\xff\xff"


def quoted(text: str) -> str:
    return '"' + text.replace("\\", "\\\\").replace('"', '\\"') + '"'


def meta_lines(entry: tuple[str, str, int, int, int]) -> list[str]:
    """A glyph's meta entries: one for its character and, among the full glyphs, one per alias."""
    kind, char, x, y, advance = entry
    names = [char] + (list(ALIASES.get(char, "")) if kind == "glyphs" else [])
    fields = (f"  x: {x}", f"  y: {y}", f"  width: {advance}")
    return [line for name in names for line in (f"- character: {quoted(name)}", *fields)]


def build() -> tuple[bytes, str]:
    glyphs, kerning = read_glyphs(SOURCES / "glyphs.txt")
    condensed, _ = read_glyphs(SOURCES / "condensed.txt")
    placed = {char: to_pixel(rows, advance) for char, advance, rows in glyphs}
    placed.update(tabular({d: placed[d] for d in DIGITS}))
    narrow = {char: to_pixel(rows, None) for char, _, rows in condensed}
    kerning = kerning_pairs(kerning, placed)

    cells = [(" ", SPACE_ADVANCE, ["." * CELL_W] * CELL_H)] + [(c, a, r) for c, (a, r) in placed.items()]
    narrow_cells = [(c, a, r) for c, (a, r) in narrow.items()]
    count = len(cells) + len(narrow_cells)
    rows_of_cells = (count + COLUMNS - 1) // COLUMNS
    width, height = COLUMNS * CELL_W, rows_of_cells * CELL_H
    pixels = bytearray(width * height * 4)
    entries: list[tuple[str, str, int, int, int]] = []
    for index, (char, advance, rows) in enumerate(cells + narrow_cells):
        x, y = (index % COLUMNS) * CELL_W, (index // COLUMNS) * CELL_H
        stamp(pixels, width, x, y, rows)
        entries.append(("glyphs" if index < len(cells) else "condensed", char, x, y, advance))

    out = [
        "# Written by packages/tooling/art/make_proportional_font.py from packages/tooling/art/proportional_font/:",
        "# edit the sources and run it again. The original skin's proportional font (apps/docs/architecture/ui.md).",
        f"cell_width: {CELL_W}",
        f"cell_height: {CELL_H}",
        f"columns: {COLUMNS}",
        "# A space advances by its own glyph everywhere, the script's textboxes included.",
        "fixed_space: true",
    ]
    for section in ("glyphs", "condensed"):
        out.append(f"{section}:")
        out += [line for entry in entries if entry[0] == section for line in meta_lines(entry)]
    out.append("kerning:")
    for lefts, rights, delta in kerning:
        out += [f"- left: {quoted(lefts)}", f"  right: {quoted(rights)}", f"  delta: {delta}"]
    return png(width, height, bytes(pixels)), "\n".join(out) + "\n"


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--check", action="store_true", help="fail when the pack's files differ from the sources")
    args = parser.parse_args()
    atlas, meta = build()
    if args.check:
        stale = [p for p, data in ((ATLAS, atlas), (META, meta.encode())) if not p.exists() or p.read_bytes() != data]
        for path in stale:
            print(f"{path.relative_to(ROOT)} is out of date: run {Path(__file__).relative_to(ROOT)}", file=sys.stderr)
        return 1 if stale else 0
    PACK.mkdir(parents=True, exist_ok=True)
    ATLAS.write_bytes(atlas)
    META.write_text(meta, encoding="utf-8")
    print(f"{ATLAS.relative_to(ROOT)}, {META.relative_to(ROOT)}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
