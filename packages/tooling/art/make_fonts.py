#!/usr/bin/env python3
# /// script
# dependencies = ["fonttools"]
# ///
"""Makes the UI's fonts for the languages beyond Latin (apps/docs/architecture/ui.md#fonts) and checks that every text of the
packs has its glyphs.

- ui/fonts/pixel_body.ttf and pixel_small.ttf get the ranges of PIXEL_RANGES (Latin Extended-A, Vietnamese, Greek,
  Cyrillic, Thai, Arabic letters and presentation forms, punctuation) from the public-domain X11 misc-fixed fonts they
  come from (9x15 bold and 7x13 bold), one square of 64 units per pixel. Pixel Small takes Vietnamese from 7x13 made
  bold (each body from 7x13 bold or doubled inwards, each mark doubled where it stays apart) and Arabic from 9x15
  bold. Combining marks get no advance; in left-to-right scripts their ink sits over the letter before them.
- ui/fonts/cjk/noto_sans_cjk_{sc,tc,jp,kr}.otf and pixel_cjk_{sc,jp,kr}.otf: Noto Sans CJK and Fusion Pixel 12px
  proportional (OFL), cut down to each language's common characters (GB 2312, Big5's symbols and common hanzi, JIS X
  0208, KS X 1001's Hangul and symbols) plus every character the packs' texts of that language use and the languages'
  own names. Traditional Chinese has no pixel cut yet: its Noto cut stands in.
- ui/fonts/noto_sans_{thai,arabic}_{regular,bold}.ttf: Noto Sans Thai and Noto Sans Arabic (OFL), cut down to their
  blocks (Arabic with its presentation forms) and the characters of the packs' Thai and Arabic texts.

The CJK subsets drop GSUB/GPOS and hinting; the Thai and Arabic ones keep GSUB, GPOS and GDEF for HarfBuzz. `check`
finds a text's character outside these sets; running `make` again adds it. --packs adds pack roots (a
packages/content/packs folder or a checkout holding one) whose texts count too; `check` then reports their languages.

Usage:
  uv run packages/tooling/art/make_fonts.py make [--fusion <folder of the Fusion Pixel 12px proportional .otf files>]
      [--noto-cjk <.ttc>] [--noto-thai <Regular .ttf>] [--noto-arabic <Regular .ttf>] [--misc <folder>] [--packs ...]
      [--only tc ...]   (just these CJK cuts, leaving the pixel families, the scripts and the other cuts as they are)
  uv run packages/tooling/art/make_fonts.py check [--packs <folder>...]
"""

import argparse
import gzip
import re
import struct
import sys
import unicodedata
from pathlib import Path

from cjk_sets import CJK, STAND_INS, encoding_set, is_cjk, noto_number

ROOT = Path(__file__).resolve().parents[3]
FONTS = ROOT / "packages/content/packs/game/ui/fonts"
PACKS = ROOT / "packages/content/packs"

UNITS_PER_PIXEL = 64
# What the pixel families gain from misc-fixed: Latin Extended-A, Vietnamese and the Romanian commas, the combining
# marks Vietnamese is written with, Greek, Cyrillic (with the Ukrainian ghe), Thai, the general punctuation, the euro,
# the numero sign and Arabic.
VIETNAMESE = [(0x01A0, 0x01A1), (0x01AF, 0x01B0), (0x1EA0, 0x1EF9)]
ARABIC = [(0x0600, 0x06FF), (0xFB50, 0xFDFF), (0xFE70, 0xFEFC)]
PIXEL_RANGES = [(0x0100, 0x017F), *VIETNAMESE, (0x0218, 0x021B), (0x0300, 0x0303), (0x0309, 0x0309), (0x0323, 0x0323),
                (0x0370, 0x03FF), (0x0400, 0x045F), (0x0490, 0x0491), (0x0E01, 0x0E5B), (0x2010, 0x203A), (0x20AC, 0x20AC),
                (0x2116, 0x2116), *ARABIC]
# Each pixel family's misc-fixed sources, the first that has a character drawing it: (file, ranges, how).
PIXEL_SOURCES = {
    "pixel_body.ttf": [("9x15B.pcf.gz", PIXEL_RANGES, "as is")],
    "pixel_small.ttf": [("7x13B.pcf.gz", PIXEL_RANGES, "as is"), ("7x13.pcf.gz", VIETNAMESE, "bold"),
                        ("9x15B.pcf.gz", ARABIC, "as is")],
}

# Glyphs drawn again over misc-fixed's where its bold cells blur two Cyrillic letters together
# (apps/docs/architecture/ui.md#fonts), or drawn where it has none: (advance, left, ascent, rows) in pixels, as
# read_pcf gives them; the rows are split on spaces, "#" for ink.


def drawn(advance, left, ascent, rows):
    return (advance, left, ascent, [[pixel == "#" for pixel in row] for row in rows.split()])


SMALL_I = "##...## ##...## ##...## ##..### ##.#.## ###..## ##...## ##...## ##...##"
SMALL_LOWER_I = "##...## ##...## ##..### ##.#.## ###..## ##...##"
PIXEL_REDRAWN = {
    "pixel_body.ttf": {
        0x043C: drawn(9, 0, 7, ".##...##. .###.###. .##.#.##. .##...##. .##...##. .##...##. .##...##."),
        0x044D: drawn(9, 0, 7, "..#####.. .##...##. ......##. ...#####. ......##. .##...##. ..#####.."),
    },
    "pixel_small.ttf": {
        0x0418: drawn(8, 0, 9, SMALL_I),
        0x0419: drawn(8, 0, 11, "##...## .#####. " + SMALL_I),
        0x040D: drawn(8, 0, 11, "..##... ...##.. " + SMALL_I),
        0x0438: drawn(8, 0, 6, SMALL_LOWER_I),
        0x0439: drawn(8, 0, 9, ".##.##. ..###.. ....... " + SMALL_LOWER_I),
        0x045D: drawn(8, 0, 9, "..##... ...##.. ....... " + SMALL_LOWER_I),
        0x043C: drawn(8, 0, 6, "##...## ###.### ##.#.## ##...## ##...## ##...##"),
        0x044D: drawn(7, 0, 6, ".####.. ##..##. ..####. ....##. ##..##. .####.."),
    },
}
# Glyphs taken from another character of the same source: the Cyrillic letters misc-fixed draws as Latin ones, where
# it lacks them, and the alef and waw with hamza forms 9x15 bold has swapped.
LOOKALIKES = {0x0400: 0x00C8, 0x0450: 0x00E8}
SWAPPED = {0xFE85: 0xFE87, 0xFE86: 0xFE88, 0xFE87: 0xFE85, 0xFE88: 0xFE86}

# The smooth faces of the scripts HarfBuzz shapes: their language and blocks, with the spaces, joiners and the dotted
# circle shaping uses.
SHAPING = [0x20, 0xA0, 0x200B, 0x200C, 0x200D, 0x200E, 0x200F, 0x25CC]
SCRIPTS = {"thai": ("th", [(0x0E01, 0x0E5B)]),
           "arabic": ("ar", [(0x0600, 0x06FF), (0x0750, 0x077F), (0xFB50, 0xFDFF), (0xFE70, 0xFEFF)])}


def pack_roots(extra):
    """The repo's packs and the extra roots, each a packages/content/packs folder."""
    roots = [Path(root) for root in extra or []]
    return [PACKS] + [root / "packages/content/packs" if (root / "packages/content").is_dir() else root for root in roots]


def texts_of(language, roots, other_names=True):
    """The characters of a language's texts: its localization tables, its game texts and its translation pack (comment
    lines left out, as nothing draws them); without other_names, also without the other languages' names for
    themselves."""
    chars = set()
    for root in roots:
        folders = [root / "game/localization" / language, root / "game/text" / language, root / f"{language}-translation"]
        for path in (path for folder in folders if folder.is_dir() for path in folder.rglob("*.yaml")):
            lines = path.read_text(encoding="utf-8").splitlines()
            lines = [line for line in lines if not line.lstrip().startswith("#")]
            if not other_names:
                lines = [line for line in lines if not other_name(line, language)]
            chars.update(ord(c) for line in lines for c in line)
    return chars


def other_name(line, language):
    """Whether a line of language.yaml is another language's name for itself (native.<code>)."""
    return line.startswith("native.") and not line.startswith(f"native.{language}:")


def languages(roots):
    folders = (root / "game/localization" for root in roots)
    return sorted({p.name for folder in folders if folder.is_dir() for p in folder.iterdir() if p.is_dir()})


def own_names(roots):
    """The characters of every language's name for itself, which every language box shows."""
    paths = (path for root in roots for path in (root / "game/localization").glob("*/language.yaml"))
    return {ord(c) for path in paths for c in path.read_text(encoding="utf-8")}


def charset(key, roots):
    spec = CJK[key]
    chars = encoding_set(spec["encoding"])
    texts = texts_of(spec["language"], roots)
    chars |= {c for c in texts | own_names(roots) if is_cjk(c)}
    # A symbol of the language's texts that the main face lacks (such as the arrow of a price change) comes with
    # the language's own face, so both chains draw it.
    main = cmap_of(FONTS / "noto_sans_regular.ttf")
    chars |= {c for c in texts if c >= 0x80 and c not in main}
    if key == "kr":
        chars |= set(range(0x3131, 0x318F))  # the compatibility jamo the name entry shows
    if key == "jp":
        chars |= set(range(0x3041, 0x3097)) | set(range(0x30A1, 0x30FF))  # every kana the name entry shows
    return chars


def read_pcf(path):
    """The glyphs of a PCF bitmap font: codepoint -> (advance, left, ascent, rows of 0/1)."""
    data = gzip.open(path).read() if str(path).endswith(".gz") else Path(path).read_bytes()
    if data[:4] != b"\x01fcp":
        raise SystemExit(f"{path}: not a PCF font")
    (count,) = struct.unpack("<I", data[4:8])
    tables = {kind: offset for kind, _, _, offset in struct.iter_unpack("<IIII", data[8 : 8 + 16 * count])}

    def table(kind):
        (fmt,) = struct.unpack("<I", data[tables[kind] : tables[kind] + 4])
        return fmt, (">" if fmt & 4 else "<"), tables[kind] + 4

    fmt, end, at = table(1 << 2)
    if fmt & 0x100:
        (n,) = struct.unpack(end + "H", data[at : at + 2])
        metrics = [tuple(b - 0x80 for b in data[at + 2 + 5 * i : at + 7 + 5 * i]) for i in range(n)]
    else:
        (n,) = struct.unpack(end + "I", data[at : at + 4])
        metrics = [struct.unpack(end + "hhhhhH", data[at + 4 + 12 * i : at + 16 + 12 * i])[:5] for i in range(n)]
    fmt, end, at = table(1 << 3)
    (n,) = struct.unpack(end + "I", data[at : at + 4])
    offsets = struct.unpack(end + f"{n}I", data[at + 4 : at + 4 + 4 * n])
    sizes = struct.unpack(end + "4I", data[at + 4 + 4 * n : at + 20 + 4 * n])
    bits = data[at + 20 + 4 * n : at + 20 + 4 * n + sizes[fmt & 3]]
    pad, msb = 1 << (fmt & 3), bool(fmt & 8)
    _, end, at = table(1 << 5)
    min2, max2, min1, max1, _ = struct.unpack(end + "5H", data[at : at + 10])
    columns = max2 - min2 + 1
    total = columns * (max1 - min1 + 1)
    glyphs = {}
    for k, index in enumerate(struct.unpack(end + f"{total}H", data[at + 10 : at + 10 + 2 * total])):
        if index == 0xFFFF:
            continue
        left, right, advance, ascent, descent = metrics[index]
        stride, start = ((right - left + pad * 8 - 1) // (pad * 8)) * pad, offsets[index]
        rows = [
            [(bits[start + y * stride + x // 8] >> ((7 - x % 8) if msb else (x % 8))) & 1 for x in range(right - left)]
            for y in range(ascent + descent)
        ]
        glyphs[(min1 + k // columns) * 256 + min2 + k % columns] = (advance, left, ascent, rows)
    return glyphs


def pixels_of(glyph):
    """A glyph's ink as (row, column) pixels, row 0 the one standing on the baseline."""
    _, left, ascent, rows = glyph
    return {(ascent - 1 - y, left + x) for y, row in enumerate(rows) for x, ink in enumerate(row) if ink}


def glyph_of(advance, pixels):
    top, bottom = max(y for y, _ in pixels), min(y for y, _ in pixels)
    left, right = min(x for _, x in pixels), max(x for _, x in pixels)
    return (advance, left, top + 1, [[(y, x) in pixels for x in range(left, right + 1)] for y in range(top, bottom - 1, -1)])


def strokes(pixels):
    """The separate strokes of a glyph: its pixels joined by a side or a corner."""
    left, found = set(pixels), []
    while left:
        todo = [left.pop()]
        found.append(set(todo))
        while todo:
            y, x = todo.pop()
            near = {(y + dy, x + dx) for dy in (-1, 0, 1) for dx in (-1, 0, 1)} & left
            left -= near
            found[-1] |= near
            todo += near
    return found


def touching(one, other):
    return any((y + dy, x + dx) in other for y, x in one for dy, dx in ((0, 0), (0, 1), (0, -1), (1, 0), (-1, 0)))


def runs(pixels):
    return sorted(y for y, x in pixels if (y, x - 1) not in pixels)


def doubled_inwards(pixels):
    """Each stroke one pixel wider towards its middle, as 7x13 bold widens 7x13, without closing a gap."""
    out = set(pixels)
    for stroke in strokes(pixels):
        middle = (min(x for _, x in stroke) + max(x for _, x in stroke)) / 2
        for y, x in sorted(stroke):
            step = 1 if x <= middle else -1
            if (y, x + step) not in out and (y, x + 2 * step) not in out:
                out.add((y, x + step))
    return out


def base_letter(code):
    decomposed = unicodedata.normalize("NFD", chr(code))
    return decomposed[0], chr(0x031B) in decomposed


def letter_rows(regular, code):
    """The rows a letter's body takes in 7x13: lower when it carries a mark above, as the accented capitals are."""
    letter = base_letter(code)[0]
    marked = any(chr(mark) in unicodedata.normalize("NFD", chr(code)) for mark in (0x300, 0x301, 0x302, 0x303, 0x306, 0x309))
    reference = (chr(0x0131) if letter == "i" else unicodedata.normalize("NFC", letter + chr(0x0301))) if marked else letter
    reference = reference if len(reference) == 1 and ord(reference) in regular else letter
    body = [p for stroke in strokes(pixels_of(regular[ord(reference)])) if any(y == 0 for y, _ in stroke) for p in stroke]
    return min(y for y, _ in body), max(y for y, _ in body)


def bold_body(code, regular, bold, body, rows):
    """7x13 bold's own body for the letter, when one of its glyphs has the same body as 7x13 draws it here."""
    for other in (c for c in sorted(set(regular) & set(bold)) if c < 0x2000 and base_letter(c) == base_letter(code)):
        if {(y, x) for y, x in pixels_of(regular[other]) if rows[0] <= y <= rows[1]} == body:
            return {(y, x) for y, x in pixels_of(bold[other]) if rows[0] <= y <= rows[1]}
    return None


def placed_mark(mark, others, heavy, light, advance):
    """A mark doubled where that keeps it apart from the rest, else as thin as 7x13 draws it; None if it collides."""
    grown = mark | {(y, x + 1) for y, x in mark if (y, x - 1) not in mark and (y, x + 1) not in mark}
    fits = max(x for _, x in grown) <= max(advance - 2, max(x for _, x in mark))
    apart = not touching(grown, others) and (touching(mark, light) or not touching(grown, heavy))
    if fits and apart and runs(grown) == runs(mark):
        return grown
    return None if mark & heavy else mark


def made_bold(code, regular, bold, advance):
    """A 7x13 letter in 7x13 bold's weight: its body from 7x13 bold or doubled inwards, its marks as placed_mark."""
    pixels, horned, rows = pixels_of(regular[code]), base_letter(code)[1], letter_rows(regular, code)
    body = {(y, x) for y, x in pixels if rows[0] <= y <= rows[1]}
    horn = {(y, x) for y, x in pixels if horned and x >= advance - 2 and (y, x) not in body}
    stem = {(y, x) for y, x in body if horned and x >= advance - 2}
    heavy = (bold_body(code, regular, bold, body, rows) or doubled_inwards(body - stem) | stem) | horn
    marks = strokes(pixels - body - horn)
    out = set(heavy)
    for mark in marks:
        placed = placed_mark(mark, set().union(*(m for m in marks if m is not mark)), heavy, body | horn, advance)
        if placed is None:
            return regular[code]
        out |= placed
    return glyph_of(advance, out)


def pixel_glyph(rows, left, ascent):
    """A TrueType glyph of a bitmap: one clockwise rectangle per run of set pixels in a row, as the existing glyphs."""
    from fontTools.pens.ttGlyphPen import TTGlyphPen

    pen = TTGlyphPen(None)
    for y, row in enumerate(rows):
        top, bottom = (ascent - y) * UNITS_PER_PIXEL, (ascent - y - 1) * UNITS_PER_PIXEL
        for start in (x for x, ink in enumerate(row) if ink and (x == 0 or not row[x - 1])):
            end = next((x for x in range(start, len(row)) if not row[x]), len(row))
            x0, x1 = (left + start) * UNITS_PER_PIXEL, (left + end) * UNITS_PER_PIXEL
            pen.moveTo((x0, bottom))
            for point in ((x0, top), (x1, top), (x1, bottom)):
                pen.lineTo(point)
            pen.closePath()
    return pen.glyph()


def pixel_source(name, code, sources, misc):
    """The glyph a pixel family takes for a character: redrawn, or from the first source that has it, a combining
    mark without advance and, in left-to-right scripts, with its ink over the letter before it."""
    glyph = PIXEL_REDRAWN.get(name, {}).get(code)
    for file, ranges, how in (s for s in sources if glyph is None and any(lo <= code <= hi for lo, hi in s[1])):
        glyphs = misc[file]
        wanted = SWAPPED.get(code, code if code in glyphs else LOOKALIKES.get(code, code))
        if wanted in glyphs:
            first = misc[sources[0][0]]
            glyph = made_bold(code, glyphs, first, first[ord("a")][0]) if how == "bold" else glyphs[wanted]
            break
    if glyph is None or unicodedata.category(chr(code)) != "Mn":
        return glyph
    advance, left, ascent, rows = glyph
    return (0, left if any(lo <= code <= hi for lo, hi in ARABIC) else left - advance, ascent, rows)


def extend_pixel_font(path, sources, misc):
    from fontTools.ttLib import TTFont

    font, name = TTFont(path), Path(path).name
    cmap, order, added = font.getBestCmap(), list(font.getGlyphOrder()), 0
    for code in sorted({code for _, ranges, _ in sources for low, high in ranges for code in range(low, high + 1)}):
        source = None if code in cmap and code not in PIXEL_REDRAWN.get(name, {}) else pixel_source(name, code, sources, misc)
        if source is None:
            continue
        advance, left, ascent, rows = source
        glyph_name, glyph = f"uni{code:04X}", pixel_glyph(rows, left, ascent)
        font["glyf"][glyph_name] = glyph
        glyph.recalcBounds(font["glyf"])
        font["hmtx"][glyph_name] = (advance * UNITS_PER_PIXEL, glyph.xMin if glyph.numberOfContours else 0)
        order += [] if glyph_name in order else [glyph_name]
        for table in filter(lambda table: table.isUnicode(), font["cmap"].tables):
            table.cmap[code] = glyph_name
        added += 1
    font.setGlyphOrder(order)
    font["glyf"].glyphOrder = order
    font["maxp"].numGlyphs = len(order)
    font.save(path)
    return added


def subset(source, output, chars, font_number=0, shaping=False):
    from fontTools import subset as fs
    from fontTools.ttLib import TTFont

    options = fs.Options(layout_features=["*"] if shaping else [], hinting=False, desubroutinize=False,
                         name_IDs=[0, 1, 2, 3, 4, 5, 6, 13, 14], notdef_outline=True, font_number=font_number)
    font = fs.load_font(str(source), options)
    subsetter = fs.Subsetter(options)
    subsetter.populate(unicodes=sorted(chars))
    subsetter.subset(font)
    dropped = ("DSIG",) if shaping else ("GSUB", "GPOS", "GDEF", "BASE", "VORG", "vhea", "vmtx", "DSIG")
    for table in (table for table in dropped if table in font):
        del font[table]
    output.parent.mkdir(parents=True, exist_ok=True)
    fs.save_font(font, str(output), options)
    return len(TTFont(output).getBestCmap())


def make_scripts(arguments, roots):
    for script, (language, blocks) in SCRIPTS.items():
        chars = set(SHAPING) | texts_of(language, roots) | {code for low, high in blocks for code in range(low, high + 1)}
        regular = Path(getattr(arguments, f"noto_{script}"))
        for weight, source in (("regular", regular), ("bold", regular.with_name(regular.name.replace("Regular", "Bold")))):
            output = FONTS / f"noto_sans_{script}_{weight}.ttf"
            covered = subset(source, output, chars, shaping=True)
            print(f"{output.name}: {covered} characters, {output.stat().st_size // 1024} KiB")


def make(arguments):
    roots = pack_roots(arguments.packs)
    if arguments.only:
        make_cjk(arguments, roots)
        return
    misc = {file: read_pcf(Path(arguments.misc) / file) for file in {f for s in PIXEL_SOURCES.values() for f, _, _ in s}}
    for name, sources in PIXEL_SOURCES.items():
        added = extend_pixel_font(FONTS / name, sources, misc)
        print(f"{name}: {added} glyphs added from {', '.join(file for file, _, _ in sources)}")
    make_scripts(arguments, roots)
    if arguments.fusion is None:
        return
    make_cjk(arguments, roots)


def make_cjk(arguments, roots):
    for key, spec in CJK.items():
        if arguments.only and key not in arguments.only:
            continue
        chars = charset(key, roots)
        noto = FONTS / "cjk" / f"noto_sans_cjk_{key}.otf"
        covered = subset(arguments.noto_cjk, noto, chars, noto_number(arguments.noto_cjk, spec["noto"]))
        print(f"{noto.name}: {covered} characters, {noto.stat().st_size // 1024} KiB")
        if spec["fusion"] is None:
            continue
        if arguments.fusion is None:
            raise SystemExit(f"{key}: its pixel cut needs --fusion")
        fusion = Path(arguments.fusion) / f"fusion-pixel-12px-proportional-{spec['fusion']}.otf"
        pixel = FONTS / "cjk" / f"pixel_cjk_{key}.otf"
        covered = subset(fusion, pixel, chars)
        print(f"{pixel.name}: {covered} characters, {pixel.stat().st_size // 1024} KiB")


def families():
    """The characters of each family under ui/fonts, as FreeType names it: those every weight of it has."""
    from fontTools.ttLib import TTFont

    found = {}
    for font in (TTFont(p) for p in sorted(FONTS.rglob("*")) if p.suffix in (".ttf", ".otf")):
        family, cmap = font["name"].getDebugName(1), set(font.getBestCmap())
        found[family] = found.get(family, cmap) & cmap
    return found


def chains():
    """Each family's faces in fallbacks.yaml, the family first."""
    found, current = {}, []
    for line in (FONTS / "fallbacks.yaml").read_text(encoding="utf-8").splitlines():
        if listed := re.search(r"families:\s*\[(.*)\]", line):
            current = re.findall(r'"([^"]+)"', listed.group(1))
            found.update({family: [family] for family in current})
        elif face := re.search(r'family:\s*"([^"]+)"', line):
            for family in current:
                found[family].append(face.group(1))
    return found


def chain_report(language, used, have, chain):
    """The characters of a language a chain lacks (for the pixel families, those no pixel face draws), by the face that
    draws them instead."""
    pixel = chain[0].startswith("Pixel")
    drawn = [face for face in chain if not pixel or "Pixel" in face or face in STAND_INS]
    missing = sorted(used - set().union(*(have.get(face, set()) for face in drawn)))
    by = {}
    for c in missing:
        by.setdefault(next((face for face in chain if c in have.get(face, set())), "no face"), []).append(c)
    for face, chars in by.items():
        shown = " ".join(f"U+{c:04X}({chr(c)})" for c in chars[:24]) + (" ..." if len(chars) > 24 else "")
        print(f"{language}: {len(chars)} characters without a {chain[0]} glyph, drawn by {face}: {shown}")
    return len(missing)


def check(arguments):
    roots = pack_roots(arguments.packs)
    have = families()
    # The story's button marks (○ △ □) are drawn as button prompts, not as letters (UiPrompts.hpp).
    ignored = {0x09, 0x0A, 0x0D, 0x200B, 0xFEFF, 0x25A1, 0x25B3, 0x25CB}
    problems = 0
    for language in languages(roots[1:] if arguments.packs else roots):
        used = {c for c in texts_of(language, roots) if c >= 0x20 and c not in ignored}
        problems += sum(chain_report(language, used, have, chain) for chain in chains().values())
    # Each language's CJK font must hold every CJK character of that language, so its regional forms draw them. The
    # other languages' names for themselves need only some face of the chain (above), as they are not that language.
    for spec in CJK.values():
        own = have[spec["noto"]] & have[spec["pixel"] or spec["noto"]]
        texts = texts_of(spec["language"], roots, other_names=False)
        missing = sorted(c for c in texts if is_cjk(c) and c not in own)
        if missing:
            problems += len(missing)
            print(f"{spec['language']}: {len(missing)} characters outside its own fonts (run make again)")
    print(f"{problems} problems")
    return 1 if problems else 0


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    commands = parser.add_subparsers(dest="command", required=True)
    making = commands.add_parser("make")
    making.add_argument("--fusion")
    making.add_argument("--noto-cjk", default="/usr/share/fonts/opentype/noto/NotoSansCJK-Regular.ttc")
    making.add_argument("--noto-thai", default="/usr/share/fonts/truetype/noto/NotoSansThai-Regular.ttf")
    making.add_argument("--noto-arabic", default="/usr/share/fonts/truetype/noto/NotoSansArabic-Regular.ttf")
    making.add_argument("--misc", default="/usr/share/fonts/X11/misc")
    making.add_argument("--only", nargs="+", choices=sorted(CJK))
    for command in (making, commands.add_parser("check")):
        command.add_argument("--packs", nargs="*")
    arguments = parser.parse_args()
    if arguments.command == "make":
        make(arguments)
        return 0
    return check(arguments)


if __name__ == "__main__":
    sys.exit(main())
