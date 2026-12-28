"""Builds the extra toilets' booth in its four sizes, packages/content/packs/game/props/toilet_booth*.glb: our own
model of an outdoor booth of worn planks with a pitched shingle roof, an open front with its curtain drawn aside, a
toilet, and a lantern and a moon that keep their light at night. They are in world space and units (100 = one collision
cell, +Y up) and stand around their origin, the open front to +Z, as field/extra_toilets.yaml places them. It needs
Blender 4.5; the output is the same on every run.

Usage: blender -b --factory-startup -P make_toilet_booth.py -- [output folder [name...]]
"""

import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path[:0] = [str(HERE), str(HERE.parent / "trash_bins")]
sys.dont_write_bytecode = True

import fittings  # noqa: E402 (found through the path above, as the bins' kit)
import house  # noqa: E402
import paints  # noqa: E402
from kit.finish import finish  # noqa: E402
from kit.model import Bin  # noqa: E402
from plan import SIZES, Plan  # noqa: E402
from plaque import plaque_pixels  # noqa: E402


def build(name, out):
    plan = Plan(*SIZES[name])
    booth = Bin(name, seed=1108)
    booth.generator = "packages/tooling/art/toilet_booth"
    booth.atlas = round(512 * plan.whole / 1.3 / 64) * 64
    booth.tones, booth.sign_image, booth.gain = 255, plaque_pixels, 1.25
    booth.accents = [(255, 200, 64), (255, 220, 100), (255, 244, 180), (252, 252, 246), (236, 236, 226)]
    booth.shadow = (*(at * plan.whole for at in (162, 150, -22, 4)), 0.36)
    booth.shadow_roundness = 5
    booth.halo_tint = (0.27, 0.155, 0.05)
    paint = paints.mix(booth, plan)
    house.build(booth, paint, plan)
    fittings.build(booth, paint, plan)
    middle = (4, -(plan.half - 2), plan.eave + 32 * plan.whole)
    booth.sign(middle, lean=24, size=46 * plan.whole**0.85, paint=paint.blue)
    finish(booth, out)


def main():
    arguments = sys.argv[sys.argv.index("--") + 1 :] if "--" in sys.argv else []
    folder = Path(arguments[0]) if arguments else HERE.parents[2] / "content/packs/game/props"
    for name in arguments[1:] or SIZES:
        build(name, folder / f"{name}.glb")


if __name__ == "__main__":
    main()
