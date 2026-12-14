"""The CJK fonts make_fonts.py cuts and the characters each one's common set holds."""

# The CJK fonts: the language whose texts they draw first, Noto Sans CJK's face in the collection, the Fusion Pixel
# file and family (None: no pixel cut, the Noto cut stands in), and the legacy encoding whose characters are the common
# set.
CJK = {
    "sc": {"language": "zh", "noto": "Noto Sans CJK SC", "fusion": "zh_hans", "encoding": "gb2312",
           "pixel": "Fusion Pixel 12px Prop zh-Hans"},
    "tc": {"language": "zh_hant", "noto": "Noto Sans CJK TC", "fusion": None, "encoding": "big5", "pixel": None},
    "jp": {"language": "ja", "noto": "Noto Sans CJK JP", "fusion": "ja", "encoding": "euc_jp",
           "pixel": "Fusion Pixel 12px Prop ja"},
    "kr": {"language": "ko", "noto": "Noto Sans CJK KR", "fusion": "ko", "encoding": "euc_kr",
           "pixel": "Fusion Pixel 12px Prop ko"},
}
# The Noto cuts the pixel chains use where a language has no pixel cut.
STAND_INS = {spec["noto"] for spec in CJK.values() if spec["pixel"] is None}
CJK_BLOCKS = [(0x1100, 0x11FF), (0x2E80, 0x2FDF), (0x3000, 0x33FF), (0x3400, 0x4DBF), (0x4E00, 0x9FFF), (0xA960, 0xA97F),
              (0xAC00, 0xD7FF), (0xF900, 0xFAFF), (0xFE30, 0xFE4F), (0xFF00, 0xFFEF)]


def is_cjk(code):
    """Whether a character is one the CJK fonts are for: CJK symbols, kana, Hangul, ideographs, full-width forms."""
    return any(low <= code <= high for low, high in CJK_BLOCKS)


def big5_set():
    """Big5's symbols (lead bytes 0xA1 to 0xA3) and its common hanzi (0xA4 to 0xC6, the 5,401 of level 1)."""
    found = set()
    for lead in range(0xA1, 0xC7):
        for trail in [*range(0x40, 0x7F), *range(0xA1, 0xFF)]:
            try:
                text = bytes([lead, trail]).decode("big5")
            except UnicodeDecodeError:
                continue
            found.update(ord(c) for c in text if is_cjk(ord(c)))
    return found


def encoding_set(encoding):
    """The CJK characters of a two-byte EUC encoding: every lead and trail byte from 0xA1 to 0xFE. For Korean, the
    hanja rows (0xCA to 0xFD) are left out: Korean text does not use them."""
    if encoding == "big5":
        return big5_set()
    found = set()
    for lead in range(0xA1, 0xFF):
        if encoding == "euc_kr" and 0xCA <= lead <= 0xFD:
            continue
        text = "".join(bytes([lead, trail]).decode(encoding, errors="ignore") for trail in range(0xA1, 0xFF))
        found.update(ord(c) for c in text if is_cjk(ord(c)))
    return found


def noto_number(collection, family):
    """The number of a Noto Sans CJK family's face in the collection."""
    from fontTools.ttLib import TTCollection

    for number, font in enumerate(TTCollection(collection).fonts):
        if family in {r.toUnicode() for r in font["name"].names if r.nameID == 1}:
            return number
    raise SystemExit(f"{collection} has no {family}")
