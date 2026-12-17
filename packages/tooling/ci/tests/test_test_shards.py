"""Tests of the split of the ctest entries over CI's test machines (packages/tooling/ci/test_shards.py)."""

from __future__ import annotations

import json
import sys
import tempfile
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import test_shards  # noqa: E402

LISTING = {"tests": [{"name": n} for n in
                     ("ui.1", "ui.2", "ui.3", "ui.shards", "game.1", "game.2", "game.chaos", "core", "new one")]}
TIMINGS = {"ui.1": 600, "ui.2": 500, "ui.3": 100, "ui.shards": 1, "game.1": 400, "game.2": 300, "game.chaos": 90,
           "core": 10}


class Split(unittest.TestCase):
    def test_every_entry_lands_in_one_part_longest_first(self):
        with tempfile.TemporaryDirectory() as folder:
            out = Path(folder)
            summary = test_shards.plan(LISTING, 3, out, TIMINGS, set(), {"game.chaos"})
            parts = [(out / f"part-{n}.txt").read_text().splitlines() for n in (1, 2, 3)]
            self.assertEqual(parts[0][0], "ui.1")
            self.assertEqual(parts[1][0], "ui.2")
            self.assertEqual(parts[2][0], "game.1")
            self.assertEqual(sorted(sum(parts, [])), sorted(n["name"] for n in LISTING["tests"] if n["name"] != "game.chaos"))
            self.assertEqual(test_shards.check(LISTING, out, set(), {"game.chaos"}), [])
            self.assertEqual(json.loads((out / "plan.json").read_text())[0]["part"], 1)
            self.assertEqual(len(summary), 3)

    def test_an_unknown_entry_takes_the_median(self):
        self.assertEqual(test_shards.estimate(["core", "ui.3", "new one"], TIMINGS)["new one"], 55)
        self.assertEqual(test_shards.estimate(["new one"], {})["new one"], test_shards.DEFAULT_SECONDS)

    def test_a_smoke_suite_keeps_its_first_slice_and_its_check(self):
        names = test_shards.selected([t["name"] for t in LISTING["tests"]], {"ui"}, set())
        self.assertEqual([n for n in names if n.startswith("ui")], ["ui.1", "ui.shards"])
        self.assertIn("game.2", names)

    def test_check_finds_a_missing_or_doubled_entry(self):
        with tempfile.TemporaryDirectory() as folder:
            out = Path(folder)
            (out / "part-1.txt").write_text("ui.1\nui.1\ncore\n")
            problems = test_shards.check({"tests": [{"name": "ui.1"}, {"name": "ui.2"}, {"name": "core"}]}, out,
                                         set(), set())
            self.assertEqual(problems, ["ui.1: in 2 parts", "ui.2: in 0 parts"])

    def test_timings_come_from_junit_and_the_printed_log(self):
        with tempfile.TemporaryDirectory() as folder:
            junit = Path(folder) / "junit.xml"
            junit.write_text('<testsuite><testcase name="ui.1" time="61.5"/>'
                             '<testcase name="assets: the user\'s disc: x" time="0.2"/></testsuite>')
            log = Path(folder) / "ctest.log"
            log.write_text("2026-12-16T20:39:57Z  12/255 Test  #12: game.1 ......   Passed  420.10 sec\n"
                           "2026-12-16T20:39:58Z  13/255 Test  #13: core ...........***Skipped   0.22 sec\n")
            self.assertEqual(test_shards.measured([junit], [log]), {"ui.1": 61.5, "game.1": 420.1, "core": 0.22})


if __name__ == "__main__":
    unittest.main()
