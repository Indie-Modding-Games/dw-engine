#!/usr/bin/env python3
"""Writes the made-up state traces of test_oracle_compare.py into a folder (the test writes them into a temporary one).

walk: a field walk; the reference samples every vblank (60 Hz), dwe every logic tick (20 Hz) and starts later.
  walk-dwe.jsonl follows the reference; walk-dwe-drift.jsonl puts the player 30 units off from 1 s after the input.
fight: a battle; the reference plays a battle frame every 3 vblanks, dwe one per tick and counts one frame more.
  fight-dwe.jsonl follows the reference; in fight-dwe-hp.jsonl the enemy's second hit takes 15 HP instead of 10.
"""
import json
import sys
from pathlib import Path

DPAD_UP = 0x1000
SPEED = 600.0  # units a second
START_DELAY = 2 / 60  # the player starts moving two vblanks after the input


def write(folder, name, hz, frames):
    lines = [json.dumps({"meta": True, "hz": hz})] + [json.dumps(frame, separators=(",", ":")) for frame in frames]
    (Path(folder) / name).write_text("\n".join(lines) + "\n")


def walker(t_input, t, drift_from=None):
    t_rel = t - t_input
    x = round(max(0.0, t_rel - START_DELAY) * SPEED)
    if drift_from is not None and t_rel >= drift_from:
        x += 30
    return {"x": x, "z": 0, "yaw": 1024}


def walk(hz, count, input_frame, drift_from=None):
    t_input = input_frame / hz
    frames = []
    for f in range(count):
        player = walker(t_input, f / hz, drift_from)
        partner = {"x": walker(t_input, f / hz)["x"] - 200, "z": 0, "yaw": 1024}
        frames.append({"f": f, "mode": "field", "map": "test01", "in": DPAD_UP if f >= input_frame else 0,
                       "player": player, "partner": partner, "npcs": [{"id": 3, "x": 500, "z": 500}]})
    return frames


def enemy_hp(frame, second_hit):
    return 100 - (10 if frame >= 20 else 0) - (second_hit if frame >= 30 else 0)


def fighters(frame, second_hit):
    return [{"x": 0, "z": 0, "hp": 100 - (5 if frame >= 25 else 0), "mp": 50},
            {"x": 0, "z": 900, "hp": enemy_hp(frame, second_hit), "mp": 50}]


def reference_fight():
    frames = []
    for f in range(210):
        rec = {"f": f, "mode": "battle" if f >= 30 else "field", "map": "test01", "in": 0,
               "player": {"x": 0, "z": -300, "yaw": 0}}
        if f >= 30:
            state = 3 if f < 60 else 2 if f < 90 else 1
            frame = 1 + (f - 90) // 3 if f >= 90 else 0
            rec["game_state"] = state
            rec["battle"] = {"frame": frame, "fighters": fighters(frame, 10)}
        frames.append(rec)
    return frames


def dwe_fight(second_hit):
    frames = []
    for f in range(75):
        rec = {"f": f, "mode": "battle" if f >= 5 else "field", "map": "test01", "in": 0,
               "player": {"x": 0, "z": -300, "yaw": 0}}
        if f >= 5:
            fight = f >= 15
            played = f - 15 + 1 if fight else 0
            rec["battle"] = {"phase": "fight" if fight else "opening", "frame": played + 1 if fight else 0,
                             "fighters": fighters(played, second_hit)}
        frames.append(rec)
    return frames


def write_all(folder):
    write(folder, "walk-reference.jsonl", 60, walk(60, 120, 10))
    write(folder, "walk-dwe.jsonl", 20, walk(20, 40, 10))
    write(folder, "walk-dwe-drift.jsonl", 20, walk(20, 40, 10, drift_from=1.0))
    write(folder, "fight-reference.jsonl", 60, reference_fight())
    write(folder, "fight-dwe.jsonl", 20, dwe_fight(10))
    write(folder, "fight-dwe-hp.jsonl", 20, dwe_fight(15))


if __name__ == "__main__":
    if len(sys.argv) != 2:
        sys.exit("usage: make_fixtures.py <folder>")
    write_all(sys.argv[1])
