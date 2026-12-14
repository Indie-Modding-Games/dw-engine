#!/usr/bin/env python3
"""usage: skin_sheet.py <screen> [--state <preset|route.yaml>] [--skins original,modern,pixel,devvago] --out <png>
                     [--content DIR] [--game PATH] [--size 1280x720] [--column 640] [--settle 20] [--keep DIR]
                     [--settings FILE]
                     [-- <game args>]

Renders one screen under each skin with the game itself and joins the captures side by side, the skin's name under
each column, in one PNG (apps/docs/guides/edit-menus.md#styling-a-new-screen-for-every-skin).

Each skin is one headless run of dwe-game (build/$PRESET/apps/game/dwe-game, ci by default) on an Xvfb display of
its own, with an autotest route (--ui-skin <skin>) and throwaway XDG folders, saves and captures: the player's
settings are never read or written. --state opens the screen: a preset (--state list shows them; a screen with a
preset needs none) or a route file whose top-level keys (main_menu, load_save, new_game...) and steps go before the
capture. The content comes from --content or DWE_CONTENT (a folder extracted with dwx). What follows -- goes to every
run of the game as is (--start room13 --story-stage stage_3 --mods <pack>...). --settings starts every run with a settings
file (the player's settings.yaml format, e.g. `stream_effects: true`), through the route's settings: key.
"""

from __future__ import annotations

import argparse
import os
import shutil
import subprocess
import sys
import tempfile
import time
from pathlib import Path

import yaml

ROOT = Path(__file__).resolve().parents[2]
FONT = ROOT / "packages/content/packs/game/ui/fonts/noto_sans_bold.ttf"
SKINS = "original,modern,pixel,devvago"
RUN_TIMEOUT = 240
IN_FIELD = {"wait": {"map": "twna01", "seconds": 1}}
PRESETS: dict[str, dict] = {
    "hud": {"steps": [{"wait": {"map": "twna01", "seconds": 2}}]},
    "pause_menu": {"steps": [IN_FIELD, {"menu": "open"}]},
    "partner_menu": {"steps": [IN_FIELD, {"menu": "open"}, {"menu_select": "open-partner"}]},
    "battle": {"steps": [IN_FIELD, {"script": 'battle("")'}, {"wait": {"shown": "battle", "seconds": 1}},
                         {"wait": {"setting": {"battle.phase": "fight"}, "seconds": 0.5, "timeout": 30}}]},
    "main_menu": {"main_menu": True, "steps": []},
    "save_slots": {"main_menu": True, "steps": [{"wait": {"shown": "main_menu", "seconds": 1}},
                                                {"menu_select": "play"}]},
}


def state_of(screen: str, state: str | None) -> dict:
    name = state or screen
    if name in PRESETS:
        return PRESETS[name]
    if state and Path(state).is_file():
        return yaml.safe_load(Path(state).read_text(encoding="utf-8")) or {}
    raise SystemExit(f"skin_sheet: no preset for {name}: give --state <route.yaml> with the steps that open "
                     f"{screen} (presets: {', '.join(PRESETS)})")


def route_of(screen: str, skin: str, state: dict, settle: float) -> dict:
    route = {key: value for key, value in state.items() if key != "steps"}
    route.update(name="sheet", timeout=RUN_TIMEOUT - 30)
    route.setdefault("device", "keyboard")
    route["steps"] = [{"wait": {"seconds": settle}}] + list(state.get("steps") or []) + [
        {"wait": {"shown": screen, "seconds": 1, "timeout": 60}},
        {"expect_setting": {"ui_skin": skin}},
        {"screenshot": skin},
    ]
    return route


def free_display(start: int) -> int:
    display = start
    while Path(f"/tmp/.X11-unix/X{display}").exists() or Path(f"/tmp/.X{display}-lock").exists():
        display += 1
    return display


def start_xvfb(display: int, size: str, log: Path) -> subprocess.Popen:
    width, height = size.split("x")
    xvfb = subprocess.Popen(["Xvfb", f":{display}", "-screen", "0", f"{width}x{height}x24", "-nolisten", "tcp"],
                            stdout=log.open("w"), stderr=subprocess.STDOUT)
    for _ in range(50):
        if Path(f"/tmp/.X11-unix/X{display}").exists():
            return xvfb
        if xvfb.poll() is not None:
            break
        time.sleep(0.1)
    xvfb.kill()
    raise SystemExit(f"skin_sheet: Xvfb :{display} did not start (log {log})")


def run_skin(args: argparse.Namespace, skin: str, state: dict, work: Path, display: int) -> Path | None:
    folder = work / skin
    for name in ("config", "data", "cache", "saves", "shots"):
        (folder / name).mkdir(parents=True, exist_ok=True)
    plan = route_of(args.screen, skin, state, args.settle)
    if args.settings:
        shutil.copyfile(args.settings, folder / "settings.yaml")
        plan = {"settings": "settings.yaml", **plan}
    route = folder / "route.yaml"
    route.write_text(yaml.safe_dump(plan, sort_keys=False), encoding="utf-8")
    env = dict(os.environ, DISPLAY=f":{display}", XDG_CONFIG_HOME=str(folder / "config"),
               XDG_DATA_HOME=str(folder / "data"), XDG_CACHE_HOME=str(folder / "cache"),
               ASAN_OPTIONS="detect_leaks=0")
    command = [str(args.game), "--content", str(args.content), "--lang", "en", "--size", args.size,
               "--ui-skin", skin, "--saves", str(folder / "saves"), "--autotest", str(route),
               "--shots", str(folder / "shots"), *args.game_args]
    log = folder / "run.log"
    try:
        subprocess.run(command, cwd=ROOT, env=env, stdin=subprocess.DEVNULL, stdout=log.open("w"),
                       stderr=subprocess.STDOUT, timeout=RUN_TIMEOUT, check=False)
    except subprocess.TimeoutExpired:
        print(f"skin_sheet: {skin}: timed out after {RUN_TIMEOUT} s (log {log})", file=sys.stderr)
    shots = sorted((folder / "shots").glob(f"sheet-*-{skin}-*.png"))
    if not shots:
        failure = [line for line in log.read_text(errors="replace").splitlines() if "autotest: FAIL" in line]
        print(f"skin_sheet: {skin}: no capture; {(failure or ['see the log'])[-1]} (log {log})", file=sys.stderr)
    return shots[-1] if shots else None


def join(columns: list[tuple[str, Path | None]], width: int, out: Path) -> None:
    from PIL import Image, ImageDraw, ImageFont

    images = [(skin, Image.open(path).convert("RGB") if path else None) for skin, path in columns]
    known = [image for _, image in images if image]
    height = round(width * known[0].height / known[0].width) if known else width * 9 // 16
    font = ImageFont.truetype(str(FONT), 28)
    label, gap = 48, 8
    sheet = Image.new("RGB", (len(images) * (width + gap) + gap, height + label + gap), (24, 24, 28))
    draw = ImageDraw.Draw(sheet)
    for index, (skin, image) in enumerate(images):
        left = gap + index * (width + gap)
        if image:
            sheet.paste(image.resize((width, height), Image.LANCZOS), (left, gap))
        else:
            draw.text((left + width // 2, gap + height // 2), "no capture", font=font, fill=(220, 80, 80), anchor="mm")
        draw.text((left + width // 2, gap + height + label // 2), skin, font=font, fill=(235, 235, 235), anchor="mm")
    out.parent.mkdir(parents=True, exist_ok=True)
    sheet.save(out)


def parse(argv: list[str]) -> argparse.Namespace:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("screen")
    parser.add_argument("--state")
    parser.add_argument("--skins", default=SKINS)
    parser.add_argument("--out", type=Path, required=True)
    parser.add_argument("--content", type=Path, default=os.environ.get("DWE_CONTENT"))
    parser.add_argument("--game", type=Path,
                        default=ROOT / "build" / os.environ.get("PRESET", "ci") / "apps/game/dwe-game")
    parser.add_argument("--size", default="1280x720")
    parser.add_argument("--settings", type=Path)
    parser.add_argument("--column", type=int, default=640)
    parser.add_argument("--display", type=int, default=94)
    parser.add_argument("--settle", type=float, default=20,
                        help="seconds the game runs before the state steps, while it upscales its textures")
    parser.add_argument("--keep", type=Path, help="keep each run's route, log and capture in this folder")
    split = argv.index("--") if "--" in argv else len(argv)
    args = parser.parse_args(argv[:split])
    args.game_args = argv[split + 1:]
    if args.screen == "list" or args.state == "list":
        raise SystemExit("presets: " + ", ".join(PRESETS))
    if not args.content or not Path(args.content).is_dir():
        raise SystemExit("skin_sheet: no content folder (--content or DWE_CONTENT)")
    if not args.game.is_file():
        raise SystemExit(f"skin_sheet: no game at {args.game} (PRESET=ci packages/tooling/dev.sh build)")
    args.content = Path(args.content).resolve()
    return args


def main(argv: list[str]) -> int:
    args = parse(argv)
    state = state_of(args.screen, args.state)
    work = Path(tempfile.mkdtemp(prefix="skin_sheet-"))
    display = free_display(args.display)
    xvfb = start_xvfb(display, args.size, work / "xvfb.log")
    try:
        columns = [(skin, run_skin(args, skin, state, work, display)) for skin in args.skins.split(",")]
    finally:
        xvfb.kill()
        xvfb.wait(timeout=10)
    join(columns, args.column, args.out)
    if args.keep:
        shutil.copytree(work, args.keep, dirs_exist_ok=True)
    shutil.rmtree(work, ignore_errors=True)
    missing = [skin for skin, path in columns if path is None]
    print(f"skin_sheet: {args.out}" + (f" (no capture for {', '.join(missing)})" if missing else ""))
    return 1 if missing else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
