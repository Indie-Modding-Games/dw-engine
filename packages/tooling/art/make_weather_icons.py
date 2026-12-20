#!/usr/bin/env python3
"""Draws the nine weather icons of each UI skin (packages/ui_classic/packs/ui_classic/ui/skins/<skin>/assets/weather/<kind>.png):
clear, cloudy, light and heavy rain, light and heavy snow, fog, storm and wind, our own art. The shapes are the same for
every skin; each skin draws them its own way: modern flat and smooth, devvago bold with a dark outline, original as
flat 16-pixel sprites in the original's text colours with a drop shadow, pixel as 16-pixel sprites with a black rim and
a highlight. Every icon is 64 x 64. Standard library only.

Usage: packages/tooling/art/make_weather_icons.py [skins folder]
"""

import math
import struct
import sys
import zlib
from pathlib import Path

SIZE = 64
GRID = 16
SAMPLES = 4
KINDS = ["clear", "cloudy", "light_rain", "heavy_rain", "light_snow", "heavy_snow", "fog", "storm", "wind"]


def circle(cx, cy, r):
    return lambda x, y: math.hypot(x - cx, y - cy) - r


def capsule(ax, ay, bx, by, r):
    def distance(x, y):
        dx, dy = bx - ax, by - ay
        t = max(0.0, min(1.0, ((x - ax) * dx + (y - ay) * dy) / (dx * dx + dy * dy)))
        return math.hypot(x - ax - t * dx, y - ay - t * dy) - r

    return distance


def arc(cx, cy, radius, start, end, r):
    def distance(x, y):
        angle = math.atan2(y - cy, x - cx)
        if start <= angle <= end:
            return abs(math.hypot(x - cx, y - cy) - radius) - r
        ends = [(cx + radius * math.cos(a), cy + radius * math.sin(a)) for a in (start, end)]
        return min(math.hypot(x - ex, y - ey) for ex, ey in ends) - r

    return distance


def polygon(points):
    def distance(x, y):
        inside = False
        best = float("inf")
        for i, (ax, ay) in enumerate(points):
            bx, by = points[i - 1]
            if (ay > y) != (by > y) and x < (bx - ax) * (y - ay) / (by - ay) + ax:
                inside = not inside
            best = min(best, capsule(ax, ay, bx, by, 0.0)(x, y))
        return -best if inside else best

    return distance


def union(*shapes):
    return lambda x, y: min(shape(x, y) for shape in shapes)


def moved(shape, dx, dy):
    return lambda x, y: shape(x - dx, y - dy)


def sun(cx=0.5, cy=0.5, r=0.19):
    rays = [
        capsule(cx + (r + 0.08) * math.cos(a), cy + (r + 0.08) * math.sin(a),
                cx + (r + 0.18) * math.cos(a), cy + (r + 0.18) * math.sin(a), 0.035)
        for a in (i * math.pi / 4 for i in range(8))
    ]
    return circle(cx, cy, r), union(*rays)


def cloud(dy=0.0):
    return moved(union(circle(0.34, 0.58, 0.15), circle(0.53, 0.47, 0.2), circle(0.71, 0.6, 0.13),
                       capsule(0.3, 0.64, 0.74, 0.64, 0.09)), 0.0, dy)


def drops(count):
    places = [(0.38, 0.8), (0.62, 0.8)] if count == 2 else [(0.28, 0.78), (0.44, 0.86), (0.6, 0.78), (0.76, 0.86)]
    return union(*[capsule(x + 0.03, y - 0.06, x - 0.02, y + 0.04, 0.035) for x, y in places])


def flakes(count):
    places = [(0.38, 0.82), (0.64, 0.82)] if count == 2 else [(0.26, 0.8), (0.44, 0.88), (0.6, 0.8), (0.78, 0.88)]
    arms = []
    for x, y in places:
        for a in (0.0, math.pi / 3, 2 * math.pi / 3):
            arms.append(capsule(x - 0.06 * math.cos(a), y - 0.06 * math.sin(a),
                                x + 0.06 * math.cos(a), y + 0.06 * math.sin(a), 0.022))
    return union(*arms)


def layers_of(kind, colours):
    """The icon's layers, back to front: (shape, colour name)."""
    if kind == "clear":
        disc, rays = sun()
        return [(rays, "sun"), (disc, "sun")]
    if kind == "cloudy":
        disc, rays = sun(0.66, 0.34, 0.14)
        return [(union(disc, rays), "sun"), (cloud(0.06), "cloud")]
    if kind in ("light_rain", "heavy_rain"):
        heavy = kind == "heavy_rain"
        return [(cloud(-0.14), "dark" if heavy else "cloud"), (drops(4 if heavy else 2), "rain")]
    if kind in ("light_snow", "heavy_snow"):
        heavy = kind == "heavy_snow"
        return [(cloud(-0.14), "dark" if heavy else "cloud"), (flakes(4 if heavy else 2), "snow")]
    if kind == "fog":
        lines = union(capsule(0.2, 0.62, 0.8, 0.62, 0.045), capsule(0.28, 0.76, 0.72, 0.76, 0.045),
                      capsule(0.16, 0.9, 0.62, 0.9, 0.04))
        return [(cloud(-0.2), "cloud"), (lines, "fog")]
    if kind == "storm":
        bolt = polygon([(0.56, 0.5), (0.38, 0.76), (0.5, 0.76), (0.42, 0.96), (0.66, 0.66), (0.53, 0.66), (0.62, 0.5)])
        return [(cloud(-0.14), "dark"), (bolt, "bolt")]
    if kind == "wind":
        gusts = union(arc(0.62, 0.3, 0.1, -math.pi, 0.9 * math.pi / 2, 0.04), capsule(0.14, 0.4, 0.62, 0.4, 0.04),
                      arc(0.72, 0.52, 0.08, -math.pi, 0.9 * math.pi / 2, 0.04), capsule(0.2, 0.6, 0.72, 0.6, 0.04),
                      arc(0.52, 0.8, 0.1, -0.9 * math.pi / 2, math.pi, 0.04), capsule(0.1, 0.7, 0.52, 0.7, 0.04))
        return [(gusts, "wind")]
    raise ValueError(kind)


STYLES = {
    "modern": {
        "pixel": False, "outline": 0.0,
        "colours": {"sun": (255, 201, 74), "cloud": (232, 239, 246), "dark": (150, 163, 184), "rain": (90, 180, 255),
                    "snow": (255, 255, 255), "fog": (196, 206, 218), "bolt": (255, 214, 64), "wind": (200, 232, 248)},
        "shade": 0.82,
    },
    "devvago": {
        "pixel": False, "outline": 0.055, "rim": (22, 30, 58),
        "colours": {"sun": (255, 178, 36), "cloud": (246, 248, 255), "dark": (118, 128, 168), "rain": (56, 156, 255),
                    "snow": (226, 246, 255), "fog": (176, 190, 214), "bolt": (255, 226, 40), "wind": (130, 220, 255)},
        "shade": 0.78,
    },
    "original": {
        "pixel": True, "outline": 0, "shadow": (16, 16, 24),
        "colours": {"sun": (255, 243, 113), "cloud": (208, 208, 208), "dark": (128, 128, 144), "rain": (40, 138, 208),
                    "snow": (240, 240, 240), "fog": (178, 178, 178), "bolt": (255, 243, 113), "wind": (178, 178, 178)},
        "shade": 0.8,
    },
    "pixel": {
        "pixel": True, "outline": 1, "rim": (5, 12, 26),
        "colours": {"sun": (255, 208, 64), "cloud": (242, 240, 225), "dark": (126, 140, 170), "rain": (88, 176, 247),
                    "snow": (255, 255, 255), "fog": (182, 196, 214), "bolt": (255, 222, 60), "wind": (182, 228, 247)},
        "shade": 0.8,
    },
}


def shaded(colour, factor):
    return tuple(int(c * factor) for c in colour)


def sample_colour(layers, style, x, y):
    colour = None
    for shape, name in layers:
        d = shape(x, y)
        base = style["colours"][name]
        if d < 0:
            colour = shaded(base, style["shade"]) if d > -0.03 and y > 0.5 else base
        elif d < style["outline"]:
            colour = style["rim"]
    return colour


def smooth_pixel(layers, style, px, py):
    total = [0.0, 0.0, 0.0, 0.0]
    points = [((px + (sx + 0.5) / SAMPLES) / SIZE, (py + (sy + 0.5) / SAMPLES) / SIZE)
              for sy in range(SAMPLES) for sx in range(SAMPLES)]
    for x, y in points:
        colour = sample_colour(layers, style, x, y)
        if colour is not None:
            total = [total[0] + colour[0], total[1] + colour[1], total[2] + colour[2], total[3] + 1]
    if total[3] == 0:
        return (0, 0, 0, 0)
    return tuple(int(c / total[3]) for c in total[:3]) + (int(255 * total[3] / len(points)),)


def smooth_icon(kind, style):
    layers = layers_of(kind, style["colours"])
    return [[smooth_pixel(layers, style, px, py) for px in range(SIZE)] for py in range(SIZE)]


LETTERS = {"S": "sun", "C": "cloud", "D": "dark", "R": "rain", "W": "snow", "F": "fog", "B": "bolt", "G": "wind"}
BLANK = "................"
CLOUD = ["......CCCC......", ".....CCCCCC.....", "..CCCCCCCCCC....", ".CCCCCCCCCCCCC..", "CCCCCCCCCCCCCCC.",
         "CCCCCCCCCCCCCCCC", "CCCCCCCCCCCCCCCC", ".CCCCCCCCCCCCCC."]


def cloud_rows(letter, below):
    return [BLANK] + [row.replace("C", letter) for row in CLOUD] + [BLANK] + below + [BLANK] * (6 - len(below))


# The 16-pixel sprites of the original and pixel skins, row by row (letters: LETTERS; dots are clear).
SPRITES = {
    "clear": [BLANK, ".......SS.......", "..S....SS....S..", "...S........S...", "......SSSS......",
              ".....SSSSSS.....", "....SSSSSSSS....", "SS..SSSSSSSS..SS", "SS..SSSSSSSS..SS", "....SSSSSSSS....",
              ".....SSSSSS.....", "......SSSS......", "...S........S...", "..S....SS....S..", ".......SS.......",
              BLANK],
    "cloudy": [BLANK, "..........S.....", ".......S..S..S..", "........SSSS....", ".......SSSSSS...",
               ".....CCC.SSSSSS.", "....CCCCC.SSSS..", "..CCCCCCCCCSS...", ".CCCCCCCCCCC.S..", ".CCCCCCCCCCCC...",
               "CCCCCCCCCCCCCC..", "CCCCCCCCCCCCCC..", ".CCCCCCCCCCCC...", BLANK, BLANK, BLANK],
    "light_rain": cloud_rows("C", [".....R......R...", "....R......R....", "...R......R....."]),
    "heavy_rain": cloud_rows("D", ["..R...R...R...R.", ".R...R...R...R..", BLANK, "....R...R...R...",
                                   "...R...R...R...."]),
    "light_snow": cloud_rows("C", ["....W......W....", "...WWW....WWW...", "....W......W...."]),
    "heavy_snow": cloud_rows("D", ["..W.....W.......", ".WWW...WWW...W..", "..W.....W...WWW.", ".....W.......W..",
                                   "....WWW........."]),
    "fog": [BLANK] + CLOUD[:6] + [BLANK, "..FFFFFFFFFFFF..", BLANK, "FFFFFFFFFFFF....", BLANK,
                                  "...FFFFFFFFFFFFF", BLANK, BLANK, BLANK],
    "storm": cloud_rows("D", ["........BB......", ".......BB.......", "......BBBBB.....", "........BB......",
                              ".......BB.......", ".......B........"]),
    "wind": [BLANK, BLANK, "..........GGG...", ".............G..", "GGGGGGGGGGGGG...", BLANK, "...........GGG..",
             "..............G.", ".GGGGGGGGGGGGG..", BLANK, "GGGGGGGGGGG.....", "...........G....",
             ".........GG.....", BLANK, BLANK, BLANK],
}


def pixel_cell(sprite, filled, style, gx, gy):
    def at(x, y):
        return 0 <= x < GRID and 0 <= y < GRID and filled[y][x]

    if filled[gy][gx]:
        base = style["colours"][LETTERS[sprite[gy][gx]]]
        if style["outline"] and not at(gx, gy - 1):
            return tuple(min(255, c + 40) for c in base)
        if not at(gx, gy + 1):
            return shaded(base, style["shade"])
        return base
    if style["outline"] and any(at(gx + dx, gy + dy) for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1))):
        return style["rim"]
    if "shadow" in style and at(gx - 1, gy - 1):
        return style["shadow"]
    return None


def pixel_icon(kind, style):
    sprite = SPRITES[kind]
    filled = [[cell != "." for cell in row] for row in sprite]
    out = [[pixel_cell(sprite, filled, style, gx, gy) for gx in range(GRID)] for gy in range(GRID)]
    scale = SIZE // GRID
    return [[(out[py // scale][px // scale] + (255,)) if out[py // scale][px // scale] else (0, 0, 0, 0)
             for px in range(SIZE)] for py in range(SIZE)]


def write_png(path, pixels):
    raw = b"".join(b"\x00" + bytes(c for pixel in row for c in pixel) for row in pixels)

    def chunk(tag, data):
        return struct.pack(">I", len(data)) + tag + data + struct.pack(">I", zlib.crc32(tag + data) & 0xFFFFFFFF)

    header = struct.pack(">IIBBBBB", SIZE, SIZE, 8, 6, 0, 0, 0)
    path.write_bytes(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", header) + chunk(b"IDAT", zlib.compress(raw, 9)) +
                     chunk(b"IEND", b""))


def main():
    root = Path(sys.argv[1]) if len(sys.argv) > 1 else \
        Path(__file__).resolve().parents[2] / "ui_classic" / "packs" / "ui_classic" / "ui" / "skins"
    for skin, style in STYLES.items():
        folder = root / skin / "assets" / "weather"
        folder.mkdir(parents=True, exist_ok=True)
        for kind in KINDS:
            write_png(folder / f"{kind}.png", pixel_icon(kind, style) if style["pixel"] else smooth_icon(kind, style))


if __name__ == "__main__":
    main()
