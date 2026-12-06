"""Tests of the oracle's comparison of state traces (packages/tooling/oracle_compare.py) on made-up traces.

The traces are made up by oracle/make_fixtures.py into a temporary folder: no trace goes in the repository. The
comparison on the saved captures of the original runs in the local gate (test_oracle_saved_traces.py).
"""

from __future__ import annotations

import json
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
sys.path.insert(0, str(Path(__file__).resolve().parent / "oracle"))

import make_fixtures  # noqa: E402
import oracle_compare  # noqa: E402

TRACES = tempfile.TemporaryDirectory()
FIXTURES = Path(TRACES.name)
SCRIPT = Path(oracle_compare.__file__)


def setUpModule():
    make_fixtures.write_all(FIXTURES)


def tearDownModule():
    TRACES.cleanup()


def frames(name):
    return oracle_compare.load(FIXTURES / name)[1]


def compare(reference, dwe, align):
    return oracle_compare.compare(frames(reference), frames(dwe), align,
                                  dict(oracle_compare.DEFAULT_TOLERANCE), 0.0)


def diverged(report):
    return {f["field"]: f["first_divergence"] for f in report["fields"] if f["first_divergence"]}


def hp_events(report, side, fighter):
    return [(e["t"], e["from"], e["to"]) for e in report["stats"][side].get(fighter, []) if e["stat"] == "hp"]


class AlignmentTests(unittest.TestCase):
    def test_each_alignment_finds_its_point_in_both_traces(self):
        cases = [("walk-reference.jsonl", "walk-dwe.jsonl", "input", 10 / 60, 0.5),
                 ("walk-reference.jsonl", "walk-dwe.jsonl", "move", 12 / 60, 0.5),
                 ("fight-reference.jsonl", "fight-dwe.jsonl", "battle", 0.5, 0.25),
                 ("fight-reference.jsonl", "fight-dwe.jsonl", "fight", 1.5, 0.75)]
        for reference, dwe, align, at_reference, at_dwe in cases:
            with self.subTest(align=align):
                self.assertAlmostEqual(oracle_compare.align_point(frames(reference), align), at_reference)
                self.assertAlmostEqual(oracle_compare.align_point(frames(dwe), align), at_dwe)

    def test_a_trace_without_the_point_has_none(self):
        self.assertIsNone(oracle_compare.align_point(frames("walk-reference.jsonl"), "battle"))
        self.assertIsNone(oracle_compare.align_point(frames("fight-reference.jsonl"), "input"))


class FieldTests(unittest.TestCase):
    def test_the_same_walk_sampled_at_another_rate_and_start_does_not_diverge(self):
        for align in ("input", "move"):
            with self.subTest(align=align):
                self.assertEqual(diverged(compare("walk-reference.jsonl", "walk-dwe.jsonl", align)), {})

    def test_a_drift_past_the_tolerance_is_reported_at_its_first_frame(self):
        report = compare("walk-reference.jsonl", "walk-dwe-drift.jsonl", "input")
        found = diverged(report)
        self.assertEqual(set(found), {"player.pos"})
        self.assertEqual(found["player.pos"]["t"], 1.0)
        self.assertEqual(found["player.pos"]["diff"], 30.0)

    def test_a_drift_within_a_wider_tolerance_is_not_reported(self):
        tolerance = dict(oracle_compare.DEFAULT_TOLERANCE, **{"player.pos": 40.0})
        report = oracle_compare.compare(frames("walk-reference.jsonl"), frames("walk-dwe-drift.jsonl"), "input",
                                        tolerance, 0.0)
        self.assertEqual(diverged(report), {})

    def test_the_motion_events_start_together_and_keep_the_speed(self):
        motion = compare("walk-reference.jsonl", "walk-dwe.jsonl", "input")["motion"]["player"]
        self.assertEqual(motion["reference"]["mean_speed"], 600.0)
        self.assertEqual(motion["dwe"]["mean_speed"], 600.0)
        self.assertEqual(motion["reference"]["events"][0]["t"], motion["dwe"]["events"][0]["t"])


class FightTests(unittest.TestCase):
    def test_a_fight_paired_by_battle_frame_does_not_diverge(self):
        report = compare("fight-reference.jsonl", "fight-dwe.jsonl", "fight")
        self.assertEqual(diverged(report), {})
        self.assertEqual(hp_events(report, "reference", "1"), [(0.95, 100, 90), (1.45, 90, 80)])
        self.assertEqual(hp_events(report, "dwe", "1"), hp_events(report, "reference", "1"))

    def test_a_hit_that_takes_other_hp_is_reported_at_its_battle_frame(self):
        report = compare("fight-reference.jsonl", "fight-dwe-hp.jsonl", "fight")
        found = diverged(report)
        self.assertEqual(set(found), {"fighter1.hp"})
        self.assertEqual(found["fighter1.hp"]["t"], 1.45)
        self.assertEqual((found["fighter1.hp"]["reference"], found["fighter1.hp"]["dwe"]), (80, 75))
        self.assertEqual(hp_events(report, "dwe", "1")[-1], (1.45, 90, 75))

    def test_aligned_by_the_battle_start_a_shorter_opening_shows_as_a_late_hit(self):
        found = diverged(compare("fight-reference.jsonl", "fight-dwe.jsonl", "battle"))
        self.assertEqual(set(found), {"fighter0.hp", "fighter1.hp"})
        self.assertEqual(found["fighter1.hp"]["t"], 1.45)


class CommandLineTests(unittest.TestCase):
    def run_script(self, reference, dwe, align, folder):
        report = Path(folder) / "report.json"
        done = subprocess.run([sys.executable, "-B", str(SCRIPT), str(FIXTURES / reference), str(FIXTURES / dwe),
                               "--align", align, "--json", str(report)],
                              capture_output=True, text=True, check=False, timeout=120)
        return done, json.loads(report.read_text())

    def test_the_exit_code_and_the_report_say_whether_the_traces_diverge(self):
        with tempfile.TemporaryDirectory() as folder:
            same, report = self.run_script("walk-reference.jsonl", "walk-dwe.jsonl", "input", folder)
            self.assertEqual(same.returncode, 0, same.stderr)
            self.assertIn("Sin divergencias", same.stdout)
            self.assertEqual(report["align"], "input")
            drift, report = self.run_script("walk-reference.jsonl", "walk-dwe-drift.jsonl", "input", folder)
            self.assertEqual(drift.returncode, 1, drift.stderr)
            self.assertIn("player.pos: primera divergencia a 1.0 s", drift.stdout)
            self.assertEqual(diverged(report)["player.pos"]["t"], 1.0)

    def test_a_missing_alignment_point_stops_the_comparison(self):
        with tempfile.TemporaryDirectory() as folder:
            done = subprocess.run([sys.executable, "-B", str(SCRIPT), str(FIXTURES / "walk-reference.jsonl"),
                                   str(FIXTURES / "walk-dwe.jsonl"), "--align", "fight",
                                   "--json", str(Path(folder) / "report.json")],
                                  capture_output=True, text=True, check=False, timeout=120)
        self.assertNotEqual(done.returncode, 0)
        self.assertIn("no alignment point (fight)", done.stderr)


if __name__ == "__main__":
    unittest.main()
