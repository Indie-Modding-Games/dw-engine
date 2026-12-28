"""What the booth is made of: weathered planks, worn blue paint over rust, wooden shingles, porcelain and cloth."""

from types import SimpleNamespace

from mathutils import Vector


def mix(booth, plan):
    """The booth's paints by name; the planks and the shingles come in several tones."""
    lit = tuple(plan.lantern + Vector((34, 0, 12)) * plan.part), 250 * plan.whole
    lamp = (*lit, (1.5, 0.95, 0.42))
    stripes = [plan.rod * 0.34 + i * 36 * plan.thick for i in range(plan.count(4))]
    clean = {"soil_height": -20}
    upright = {"scale": 0.16, "stretch": (1, 1, 0.09), "contrast": 1.5, "lamplight": lamp}
    level = {"scale": 0.16, "stretch": (0.09, 1, 1), "contrast": 1.5, "lamplight": lamp, **clean}
    slope = {"scale": 0.15, "stretch": (0.16, 1, 0.16), "contrast": 1.5, "edge": 0.55, **clean}
    blue = {"scale": 0.09, "contrast": 1.2, "edge": 0.7, "edge_colour": "8fb9c4", "flakes": ("b05a2c", 0.41, 0.05)}

    def worn(name, dark, base, light, **options):
        return booth.paint(name, dark, base, light, **options)

    return SimpleNamespace(
        planks=[worn("plank_a", "7a5434", "b08355", "d2a878", soil="4a4a24", soil_height=16, **upright),
                worn("plank_b", "6e5038", "a07a54", "c49c74", soil="4a4a24", soil_height=22, **upright),
                worn("plank_c", "845a34", "be8c56", "dcb27c", soil="4a4a24", soil_height=12, **upright)],
        boards=worn("board", "7c5a3c", "ac8258", "cca67c", **level),
        shingles=[worn("shingle_a", "7a5038", "b27c56", "dcae84", **slope),
                  worn("shingle_b", "8a5434", "c6824e", "e8b07c", **slope),
                  worn("shingle_c", "705c50", "a08a78", "c8b4a0", **slope),
                  worn("shingle_moss", "6a5c38", "a08e54", "c4b47c", flakes=("88ac44", 0.5, 0.06), **slope)],
        under=worn("under", "3a281c", "543a28", "6c4c34", scale=0.1, lamplight=lamp, edge=0, **clean),
        blue=worn("blue", "1e4a60", "2e6c86", "4a90a6", lamplight=lamp, soil="4a4a24", soil_height=8, **blue),
        tin=worn("tin", "2c6272", "4590a0", "78b8bc", **blue, **clean),
        china=worn("china", "d4d6cc", "f0f0e6", "fffffa", scale=0.04, edge=0.4,
                   lamplight=(*lit, (0.5, 0.36, 0.2)), **clean),
        water=worn("water", "4c94ac", "74bccc", "a4dce0", scale=0.1, edge=0, **clean),
        seat=worn("seat", "dcdcd0", "f6f4ea", "ffffff", scale=0.04, edge=0.3, sunlit=True, **clean),
        cloth=worn("cloth", "c4beaa", "ece4cc", "fff8e4", scale=0.05, edge=0.2, lamplight=lamp,
                   sunlit=True,
                   bands=[(low, low + 17 * plan.thick, "c4503c") for low in stripes], **clean),
        paper=worn("paper", "dcd8cc", "f6f2e8", "ffffff", scale=0.05, sunlit=True, **clean),
        steel=worn("steel", "6c7478", "98a2a4", "c8d0d0", scale=0.08, flakes=("a8623c", 0.3, 0.08), **clean),
        iron=worn("iron", "24262a", "383c42", "5c6268", scale=0.1, **clean),
        dark=worn("dark", "140e0a", "1c140e", "241a12", edge=0, **clean),
        grass=worn("grass", "4c7424", "709c38", "9cc454", scale=0.12, sunlit=True, **clean),
        glow=worn("glow", "ffc030", "ffd658", "fff098", scale=0.12, edge=0, glows=True, **clean),
        moon=worn("moon", "ffc030", "ffd658", "fff098", scale=0.12, edge=0, glows=True, coated=False,
                  **clean),
    )
