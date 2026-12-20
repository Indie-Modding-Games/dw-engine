#!/usr/bin/env python3
"""Draws the language box's flags (packages/ui_classic/packs/ui_classic/ui/flags/<language>.png): plain geometric flags, our own art,
3:2 and 144 x 96 pixels, which the original look shows at 72 x 48 dp. Each pixel averages 4 x 4 samples, so the edges
stay clean at any scale. Standard library only.

Usage: packages/tooling/art/make_flags.py [output folder]
"""

import math
import struct
import sys
import zlib
from pathlib import Path

WIDTH, HEIGHT = 144, 96
SAMPLES = 4


def union_flag(x, y):
    """The United Kingdom's flag, simplified: the red diagonals run down the middle of the white ones."""
    w, h = 3.0, 2.0
    blue, white, red = (1, 33, 105), (255, 255, 255), (200, 16, 46)
    cx, cy = x - w / 2, y - h / 2
    if abs(cx) < h / 10 or abs(cy) < h / 10:
        return red
    if abs(cx) < h / 6 or abs(cy) < h / 6:
        return white
    length = math.hypot(w, h)
    to_diagonal = min(abs(h * x - w * y), abs(h * x + w * y - w * h)) / length
    if to_diagonal < h / 30:
        return red
    if to_diagonal < h / 10:
        return white
    return blue


def spain_flag(_x, y):
    """Spain's flag without its coat of arms: red, yellow twice as tall, red."""
    red, yellow = (170, 21, 27), (241, 191, 0)
    return yellow if 0.5 <= y < 1.5 else red


def stripes(colors, vertical=False):
    """A flag of equal stripes, top to bottom or (vertical) hoist to fly."""

    def flag(x, y):
        at = x / 3.0 if vertical else y / 2.0
        return colors[min(len(colors) - 1, int(at * len(colors)))]

    return flag


def france_flag(x, y):
    """France's flag: blue, white and red, upright."""
    return stripes([(0, 38, 84), (255, 255, 255), (206, 17, 38)], vertical=True)(x, y)


def germany_flag(x, y):
    """Germany's flag: black, red and gold."""
    return stripes([(0, 0, 0), (221, 0, 0), (255, 206, 0)])(x, y)


def russia_flag(x, y):
    """Russia's flag: white, blue and red."""
    return stripes([(255, 255, 255), (0, 57, 166), (213, 43, 30)])(x, y)


def italy_flag(x, y):
    """Italy's flag: green, white and red, upright."""
    return stripes([(0, 140, 69), (244, 245, 240), (205, 33, 42)], vertical=True)(x, y)


def catalonia_flag(x, y):
    """Catalonia's flag: nine stripes, yellow and red, yellow at the top and the bottom."""
    yellow, red = (252, 221, 9), (218, 18, 26)
    return stripes([yellow, red] * 4 + [yellow])(x, y)


def indonesia_flag(x, y):
    """Indonesia's flag: red over white."""
    return stripes([(206, 17, 38), (255, 255, 255)])(x, y)


def seal_badge(ink, x, y):
    """A language read in many countries: no country's flag but a seal, a square of ink with rounded corners and a
    frame inside it, on paper white."""
    paper = (246, 241, 230)
    dx, dy = abs(x - 1.5), abs(y - 1.0)
    side, corner = 0.62, 0.12
    qx, qy = max(dx - (side - corner), 0.0), max(dy - (side - corner), 0.0)
    if math.hypot(qx, qy) >= corner:
        return paper
    frame = max(dx, dy)
    return paper if 0.42 < frame < 0.5 else ink


def traditional_chinese_badge(x, y):
    """Traditional Chinese, read in several places: a red seal."""
    return seal_badge((178, 34, 34), x, y)


def arabic_badge(x, y):
    """Arabic, read in many countries: a green seal."""
    return seal_badge((0, 98, 65), x, y)


def japan_flag(x, y):
    """Japan's flag: a red disc three fifths of the height across, in the middle of white."""
    return (188, 0, 45) if math.hypot(x - 1.5, y - 1.0) < 0.6 else (255, 255, 255)


def in_star(x, y, cx, cy, radius, angle):
    """Whether (x, y) is inside a five-pointed star centred at (cx, cy), one point towards `angle`."""
    inner = radius * math.sin(math.pi / 10) / math.sin(7 * math.pi / 10)
    points = []
    for i in range(10):
        r = radius if i % 2 == 0 else inner
        a = angle + i * math.pi / 5
        points.append((cx + r * math.cos(a), cy + r * math.sin(a)))
    inside = False
    for i, (x1, y1) in enumerate(points):
        x2, y2 = points[i - 1]
        if (y1 > y) != (y2 > y) and x < x1 + (y - y1) * (x2 - x1) / (y2 - y1):
            inside = not inside
    return inside


def in_polystar(x, y, cx, cy, outer, inner, points, angle):
    """Whether (x, y) is inside a star of `points` points between radii `inner` and `outer`, one point towards
    `angle`."""
    corners = []
    for i in range(2 * points):
        r = outer if i % 2 == 0 else inner
        a = angle + i * math.pi / points
        corners.append((cx + r * math.cos(a), cy + r * math.sin(a)))
    inside = False
    for i, (x1, y1) in enumerate(corners):
        x2, y2 = corners[i - 1]
        if (y1 > y) != (y2 > y) and x < x1 + (y - y1) * (x2 - x1) / (y2 - y1):
            inside = not inside
    return inside


def china_flag(x, y):
    """China's flag: red with a large yellow star and four small ones turned towards it, on the
    flag's 30 x 20 grid."""
    red, yellow = (238, 28, 37), (255, 255, 0)
    unit = 0.1
    big = (5 * unit, 5 * unit)
    if in_star(x, y, big[0], big[1], 3 * unit, -math.pi / 2):
        return yellow
    for gx, gy in ((10, 2), (12, 4), (12, 7), (10, 9)):
        cx, cy = gx * unit, gy * unit
        towards = math.atan2(big[1] - cy, big[0] - cx)
        if in_star(x, y, cx, cy, unit, towards):
            return yellow
    return red


def ukraine_flag(x, y):
    """Ukraine's flag: blue over yellow."""
    return stripes([(0, 87, 183), (255, 215, 0)])(x, y)


def vietnam_flag(x, y):
    """Vietnam's flag: red with a yellow five-pointed star in the middle, its points on a circle three fifths of the
    height across."""
    if in_star(x, y, 1.5, 1.0, 0.6, -math.pi / 2):
        return (255, 255, 0)
    return (218, 37, 29)


def poland_flag(x, y):
    """Poland's flag: white over red."""
    return stripes([(255, 255, 255), (220, 20, 60)])(x, y)


def netherlands_flag(x, y):
    """The Netherlands' flag: red, white and blue."""
    return stripes([(174, 28, 40), (255, 255, 255), (33, 70, 139)])(x, y)


def turkey_flag(x, y):
    """Turkey's flag on its official construction (G = height = 2 units): the white crescent between a circle of
    diameter G/2 centred G/2 from the hoist and one of diameter 0.4 G set 1/16 G further out, and the star of
    diameter G/4 centred a third of G beyond the inner circle's centre, one point towards the hoist."""
    red, white = (227, 10, 23), (255, 255, 255)
    g = 2.0
    if math.hypot(x - 0.5 * g, y - 1.0) < 0.25 * g and math.hypot(x - 0.5625 * g, y - 1.0) >= 0.2 * g:
        return white
    if in_star(x, y, 0.5625 * g + g / 3, 1.0, 0.125 * g, math.pi):
        return white
    return red


def malaysia_flag(x, y):
    """Malaysia's flag, simplified: fourteen red and white stripes and the blue canton over the top eight with the
    yellow crescent and fourteen-pointed star."""
    red, white, blue, yellow = (204, 0, 1), (255, 255, 255), (1, 0, 102), (255, 204, 0)
    stripe_height = 2.0 / 14
    if x < 1.5 and y < 8 * stripe_height:
        cy = 4 * stripe_height
        if math.hypot(x - 0.56, y - cy) < 0.42 and math.hypot(x - 0.66, y - cy) >= 0.36:
            return yellow
        if in_polystar(x, y, 1.12, cy, 0.3, 0.13, 14, -math.pi / 2):
            return yellow
        return blue
    return red if int(y / stripe_height) % 2 == 0 else white


def philippines_flag(x, y):
    """The Philippines' flag: blue over red, the white triangle at the hoist with the yellow eight-rayed sun and the
    three stars at its corners."""
    blue, red, white, yellow = (0, 56, 168), (206, 17, 38), (255, 255, 255), (252, 209, 22)
    tip = math.sqrt(3)
    if x < tip * (1 - abs(y - 1.0)):
        cx, cy = tip / 3, 1.0
        r = math.hypot(x - cx, y - cy)
        ray = (math.atan2(y - cy, x - cx) % (math.pi / 4)) - math.pi / 8
        if r < 0.2 or (r < 0.42 and abs(ray) < 0.17 * (1 - r / 0.42) + 0.03):
            return yellow
        for sx, sy in ((0.17, 0.24), (0.17, 1.76), (1.42, 1.0)):
            if in_star(x, y, sx, sy, 0.11, -math.pi / 2):
                return yellow
        return white
    return blue if y < 1.0 else red


def portugal_flag(x, y):
    """Portugal's flag, simplified: green at the hoist and red, two fifths to three, the yellow sphere's ring on the
    line between them round the red shield with its white middle."""
    green, red, yellow, white = (4, 106, 56), (218, 41, 28), (255, 227, 0), (255, 255, 255)
    cx, cy = 1.2, 1.0
    if abs(x - cx) < 0.22 and -0.26 < y - cy < 0.2 or math.hypot(x - cx, y - cy - 0.2) < 0.22 and y > cy + 0.2:
        inner = abs(x - cx) < 0.12 and -0.16 < y - cy < 0.2 or math.hypot(x - cx, y - cy - 0.2) < 0.12 and y > cy + 0.2
        return white if inner else red
    if 0.4 < math.hypot(x - cx, y - cy) < 0.5:
        return yellow
    return green if x < cx else red


def nordic_cross(field, centre_u, layers):
    """A Nordic cross flag: the field, then each cross over the last (color, half width across, half height up),
    centred centre_u of the width from the hoist and in the middle of the height."""

    def flag(x, y):
        color = field
        for cross, half_u, half_v in layers:
            if abs(x / 3.0 - centre_u) <= half_u or abs(y / 2.0 - 0.5) <= half_v:
                color = cross
        return color

    return flag


def sweden_flag(x, y):
    """Sweden's flag: a yellow cross on blue, 5-2-9 by 4-2-4."""
    return nordic_cross((0, 106, 167), 6 / 16, [((254, 204, 0), 1 / 16, 1 / 10)])(x, y)


def denmark_flag(x, y):
    """Denmark's flag: a white cross on red, 12-4-21 by 12-4-12."""
    return nordic_cross((200, 16, 46), 14 / 37, [((255, 255, 255), 2 / 37, 2 / 28)])(x, y)


def norway_flag(x, y):
    """Norway's flag: a blue cross bordered white on red, 6-1-2-1-12 by 6-1-2-1-6."""
    layers = [((255, 255, 255), 2 / 22, 2 / 16), ((0, 32, 91), 1 / 22, 1 / 16)]
    return nordic_cross((186, 12, 47), 8 / 22, layers)(x, y)


def finland_flag(x, y):
    """Finland's flag: a blue cross on white, 5-3-10 by 4-3-4."""
    return nordic_cross((255, 255, 255), 6.5 / 18, [((0, 47, 108), 1.5 / 18, 1.5 / 11)])(x, y)


def greece_flag(x, y):
    """Greece's flag: nine blue and white stripes, and a white cross on blue in the canton five stripes tall."""
    blue, white = (13, 94, 175), (255, 255, 255)
    stripe = 2.0 / 9
    if x < 5 * stripe and y < 5 * stripe:
        cross = abs(x - 2.5 * stripe) < stripe / 2 or abs(y - 2.5 * stripe) < stripe / 2
        return white if cross else blue
    return blue if int(y / stripe) % 2 == 0 else white


def serbia_flag(x, y):
    """Serbia's civil flag: red, blue and white."""
    return stripes([(198, 54, 60), (12, 64, 118), (255, 255, 255)])(x, y)


def thailand_flag(x, y):
    """Thailand's flag: red, white, a blue stripe twice as tall, white and red."""
    red, white, blue = (165, 25, 49), (255, 255, 255), (45, 42, 74)
    band = y / 2.0 * 6
    return red if band < 1 or band >= 5 else (white if band < 2 or band >= 4 else blue)


def brazil_flag(x, y):
    """Brazil's flag, simplified: the yellow rhombus and the blue globe with its white band, without
    the stars and the motto."""
    green, yellow, blue, white = (0, 151, 57), (254, 221, 0), (1, 33, 105), (255, 255, 255)
    cx, cy = 1.5, 1.0
    if math.hypot(x - cx, y - cy) < 0.5:
        band = math.hypot(x - 1.9, y - 2.5)
        return white if 1.47 < band < 1.54 else blue
    if abs(x - cx) / (cx - 0.255) + abs(y - cy) / (cy - 0.243) < 1.0:
        return yellow
    return green


def korea_flag(x, y):
    """South Korea's flag: the red and blue taegeuk, its axis on the flag's diagonal, and the four
    black trigrams at the corners (geon, gam, gon, ri), on the official proportions."""
    white, red, blue, black = (255, 255, 255), (205, 46, 58), (0, 71, 160), (0, 0, 0)
    cx, cy = 1.5, 1.0
    diameter = 1.0
    dx, dy = x - cx, y - cy
    # u along the diagonal from the upper hoist corner to the lower fly corner, v across it.
    length = math.hypot(3.0, 2.0)
    ux, uy = 3.0 / length, 2.0 / length
    u, v = dx * ux + dy * uy, -dx * uy + dy * ux
    if math.hypot(u, v) < diameter / 2:
        if math.hypot(u + diameter / 4, v) < diameter / 4:
            return red
        if math.hypot(u - diameter / 4, v) < diameter / 4:
            return blue
        return red if v < 0 else blue
    # The trigrams, each on a diagonal: bars across it, from the circle's edge a quarter diameter
    # out; a bar is a twelfth of the diameter thick, with a 24th between bars and in a broken bar.
    bar, gap = diameter / 12, diameter / 24
    other = (-ux, uy)  # the other diagonal, from the lower hoist corner to the upper fly one
    for (ax, ay), sign, lines in (
        ((ux, uy), -1, (1, 1, 1)),  # geon, upper hoist
        ((ux, uy), 1, (0, 0, 0)),  # gon, lower fly
        (other, 1, (0, 1, 0)),  # gam, upper fly
        (other, -1, (1, 0, 1)),  # ri, lower hoist
    ):
        along = sign * (dx * ax + dy * ay)
        across = -dx * ay + dy * ax
        start = diameter / 2 + diameter / 4
        if abs(across) >= diameter / 4:
            continue
        for i, solid in enumerate(lines):
            low = start + i * (bar + gap)
            if low <= along < low + bar and (solid or abs(across) >= gap / 2):
                return black
    return white


FLAGS = {
    "en": union_flag,
    "es": spain_flag,
    "pt": brazil_flag,
    "fr": france_flag,
    "de": germany_flag,
    "ru": russia_flag,
    "zh": china_flag,
    "ko": korea_flag,
    "ja": japan_flag,
    "it": italy_flag,
    "ca": catalonia_flag,
    "id": indonesia_flag,
    "zh_hant": traditional_chinese_badge,
    "pl": poland_flag,
    "nl": netherlands_flag,
    "tr": turkey_flag,
    "uk": ukraine_flag,
    "vi": vietnam_flag,
    "ms": malaysia_flag,
    "fil": philippines_flag,
    "pt_pt": portugal_flag,
    "sv": sweden_flag,
    "da": denmark_flag,
    "nb": norway_flag,
    "fi": finland_flag,
    "el": greece_flag,
    "sr": serbia_flag,
    "th": thailand_flag,
    "ar": arabic_badge,
}


def sample(flag, px, py):
    """A pixel's color: the average of SAMPLES x SAMPLES points of the flag."""
    total = [0, 0, 0]
    for sy in range(SAMPLES):
        for sx in range(SAMPLES):
            x = (px + (sx + 0.5) / SAMPLES) / WIDTH * 3.0
            y = (py + (sy + 0.5) / SAMPLES) / HEIGHT * 2.0
            color = flag(x, y)
            for channel in range(3):
                total[channel] += color[channel]
    return bytes(round(value / SAMPLES**2) for value in total)


def render(flag):
    rows = []
    for py in range(HEIGHT):
        row = bytearray([0])
        for px in range(WIDTH):
            row += sample(flag, px, py) + b"\xff"
        rows.append(bytes(row))
    return b"".join(rows)


def png(pixels):
    def chunk(kind, data):
        return struct.pack(">I", len(data)) + kind + data + struct.pack(">I", zlib.crc32(kind + data))

    header = struct.pack(">IIBBBBB", WIDTH, HEIGHT, 8, 6, 0, 0, 0)
    return (
        b"\x89PNG\r\n\x1a\n"
        + chunk(b"IHDR", header)
        + chunk(b"IDAT", zlib.compress(pixels, 9))
        + chunk(b"IEND", b"")
    )


def main():
    folder = Path(sys.argv[1]) if len(sys.argv) > 1 else Path(__file__).parents[3] / "packages/ui_classic/packs/ui_classic/ui/flags"
    folder.mkdir(parents=True, exist_ok=True)
    for language, flag in FLAGS.items():
        (folder / f"{language}.png").write_bytes(png(render(flag)))
        print(folder / f"{language}.png")


if __name__ == "__main__":
    main()
