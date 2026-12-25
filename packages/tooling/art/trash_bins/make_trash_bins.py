"""Builds the area trash bins, packages/content/packs/game/props/trash_bin_<bin>.glb, one for each entry of
field/trash_bins.yaml. They are our own low-poly models, each made of what its place is made of, with a painted
texture, the same paw sign and a contact shadow. They are in world space and units (100 = one collision cell,
+Y up) and stand on one cell around its middle, their sign to +Z. It needs Blender 4.5; the output is the same on
every run.

Usage: blender -b --factory-startup -P make_trash_bins.py -- [output folder] [bin,bin...]
"""

import importlib
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
PROPS = HERE.parents[3] / "packages/content/packs/game/props"
sys.path.insert(0, str(HERE))
sys.dont_write_bytecode = True

from kit.finish import finish  # noqa: E402 (the kit is found through the path above)
from kit.model import Bin  # noqa: E402


def every_area():
    return sorted(area.stem for area in (HERE / "areas").glob("*.py"))


def main():
    arguments = sys.argv[sys.argv.index("--") + 1 :] if "--" in sys.argv else []
    folder = Path(arguments[0]) if arguments else PROPS
    names = arguments[1].split(",") if len(arguments) > 1 else every_area()
    for name in names:
        trash_bin = Bin("trash_bin_" + name)
        importlib.import_module("areas." + name).build(trash_bin)
        finish(trash_bin, folder / f"trash_bin_{name}.glb")


if __name__ == "__main__":
    main()
