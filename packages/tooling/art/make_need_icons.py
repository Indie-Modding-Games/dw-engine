#!/usr/bin/env python3
"""Draws the modern skin's need icons (packages/ui_classic/packs/ui_classic/ui/skins/modern/assets/need_icons.png) for the shared
need bubble styles (ui/hud/need_bubble.rcss): meal, toilet, tiredness drop, first aid, sickness, the low HP heart and
MP orb, the scold mark, the evolving arrows and the sleep's three "Z". The skins with the original's pictures use those
under the same sprite names; these stand in where a skin has none. Our own pixel art in the pixel skin's palette, each
art pixel a 4 x 4 block; skin.yaml cuts it at 0.75 dp per pixel and prints the sprite rects this script reports.

Usage: packages/tooling/art/make_need_icons.py [output file]
"""

import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import make_field_alerts as art  # noqa: E402

art.PALETTE.update({"g": (96, 176, 72), "G": (52, 120, 48), "R": (160, 40, 40)})

DROP = [
    "....K....",
    "...KlK...",
    "...KlK...",
    "..KluuK..",
    "..KluuK..",
    ".KlwuuuK.",
    ".KluuuUK.",
    "KluuuuUUK",
    "KuuuuuUUK",
    "KuuuuUUUK",
    ".KUUUUUK.",
    "..KKKKK..",
]

FIRST_AID = [
    "...KKKKKK...",
    "..KCCCCCCK..",
    ".KCCCrrCCCK.",
    "KCCCCrrCCCCK",
    "KCCrrrrrrCCK",
    "KCCRRrrRRCCK",
    "KCCCCrrCCCCK",
    "KCCCCRRCCCCK",
    ".KCCCCCCCCK.",
    "..KCCCCCCK..",
    "...KKKKKK...",
]

GERM = [
    "....K..K....",
    "...KgKKgK...",
    "..KggggggK..",
    ".KggggggggK.",
    "KgggKggKgggK",
    "KgggKggKgggK",
    "KggggggggggK",
    "KgggKKKKgggK",
    ".KggKggKggK.",
    "..KGGGGGGK..",
    "...KKKKKK...",
]

HEART = [
    ".KKK...KKK.",
    "KrrrK.KrrrK",
    "KrwrrKrrrrK",
    "KrwrrrrrrRK",
    "KrrrrrrrrRK",
    ".KrrrrrrRK.",
    "..KrrrrRK..",
    "...KrrRK...",
    "....KRK....",
    ".....K.....",
    "...........",
]

ORB = [
    "...KKKKK...",
    "..KuuuuuK..",
    ".KuwwluuUK.",
    "KuwlluuuuUK",
    "KulluuuuuUK",
    "KuluuuuuuUK",
    "KuuuuuuuuUK",
    "KuuuuuuuUUK",
    ".KuuuuuUUK.",
    "..KUUUUUK..",
    "...KKKKK...",
]

SCOLD = [
    ".KK....KK.",
    "KrrK..KrrK",
    "KrK....KrK",
    ".K......K.",
    "..........",
    "..........",
    ".K......K.",
    "KrK....KrK",
    "KrrK..KrrK",
    ".KK....KK.",
]

EVOLVING = [
    "...K.......K....",
    "..KyK.....KyK...",
    ".KyyyK...KyyyK..",
    "KyyyyyK.KyyyyyK.",
    "..KyK.....KyK...",
    "..KyK.....KyK...",
    "..KyK.....KyK...",
    "..KKK.....KKK...",
]

Z_BIG = ["KKKKKK", "....KK", "...KK.", "..KK..", ".KK...", "KKKKKK"]
Z_SMALL = ["KKKK", "..K.", ".K..", "KKKK"]

# name, art, cell column (in 16-pixel art cells), cell row (in 8-pixel half cells), cell side in art pixels. The sleep's
# pieces keep their whole 8-pixel cell, as the bubble places each inside the icon; the others are cut to the drawing.
ICONS = [
    ("need-hunger", art.MEAL, 0, 0, 16),
    ("need-toilet", art.TOILET, 1, 0, 16),
    ("need-tired-1", DROP, 2, 0, 16),
    ("need-injured", FIRST_AID, 3, 0, 16),
    ("need-sick", GERM, 4, 0, 16),
    ("battle-hp", HEART, 5, 0, 16),
    ("battle-mp", ORB, 6, 0, 16),
    ("menu-scold", SCOLD, 7, 0, 16),
    ("need-evolving", EVOLVING, 8, 0, 16),
    ("need-sleep", Z_BIG, 18, 0, 8),
    ("need-sleep-1", Z_SMALL, 18, 1, 8),
    ("need-sleep-2", Z_SMALL, 19, 0, 8),
]


def paint(pixels, drawing, x0, y0):
    for y, line in enumerate(drawing):
        for x, key in enumerate(line):
            if art.PALETTE[key] is not None:
                art.draw_cell(pixels, x0 + x * art.SCALE, y0 + y * art.SCALE, art.PALETTE[key])


def main():
    out = Path(sys.argv[1]) if len(sys.argv) > 1 else Path(__file__).resolve().parents[3] / (
        "packages/ui_classic/packs/ui_classic/ui/skins/modern/assets/need_icons.png")
    side = art.CELL * art.SCALE
    width, height = side * 10, side
    pixels = [[0] * (width * 4) for _ in range(height)]
    for name, drawing, column, row, cell in ICONS:
        cell_left = column * side // (16 // cell)
        cell_top = row * side // 2
        x0 = cell_left + (cell - len(drawing[0])) // 2 * art.SCALE
        y0 = cell_top + (cell - len(drawing)) // 2 * art.SCALE
        paint(pixels, drawing, x0, y0)
        if cell == 8:
            rect = [cell_left, cell_top, cell * art.SCALE, cell * art.SCALE]
        else:
            rect = [x0, y0, len(drawing[0]) * art.SCALE, len(drawing) * art.SCALE]
        print(f"      {name}: {rect}")
    out.write_bytes(art.png(width, height, pixels))


if __name__ == "__main__":
    main()
