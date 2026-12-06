"""The budget's verdicts and the synthetic species (packages/testing/perf)."""

from __future__ import annotations

import sys
import tempfile
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))

import perf_budget  # noqa: E402
import species_gen  # noqa: E402

BASELINE = {"sim_frame": {"value": 2.0}, "species_memory": {"value": 40.0}}


class Verdicts(unittest.TestCase):
    def test_a_number_within_the_margin_passes(self) -> None:
        self.assertIsNone(perf_budget.judge("sim_frame", {"value": 2.4}, BASELINE))
        self.assertIsNone(perf_budget.judge("species_memory", {"value": 43.9}, BASELINE))

    def test_a_number_over_the_margin_names_the_metric_and_the_limit(self) -> None:
        problem = perf_budget.judge("species_memory", {"value": 48.0}, BASELINE)
        self.assertIsNotNone(problem)
        self.assertIn("species_memory: 48.000 MiB is 20% over main's 40.000 (limit 44.000", problem)

    def test_a_metric_without_a_baseline_fails(self) -> None:
        self.assertIn("no baseline", perf_budget.judge("startup", {"value": 1.0}, BASELINE))

    def test_times_are_divided_by_their_own_calibration(self) -> None:
        pairs = [(0.5, 1.0e-6), (1.0, 2.0e-6), (0.25, 0.6e-6)]
        self.assertAlmostEqual(perf_budget.normalized("sim_frame", pairs), 2.0)
        self.assertAlmostEqual(perf_budget.normalized("species_memory", [(9.0, 30.0), (1.0, 31.0)]), 30.5)

    def test_the_baseline_has_every_metric(self) -> None:
        baseline = perf_budget.json.loads(perf_budget.BASELINE.read_text(encoding="utf-8"))
        self.assertLessEqual(set(perf_budget.MARGINS), set(baseline))


class SyntheticSpecies(unittest.TestCase):
    def test_folders_come_in_lines_with_a_load_order(self) -> None:
        with tempfile.TemporaryDirectory() as folder:
            out = Path(folder) / "species"
            species_gen.main(["folders", str(out), "--count", "7"])
            folders = sorted(path.name for path in out.iterdir() if path.is_dir())
            self.assertEqual(folders, [f"perf.s{number:04d}" for number in range(7)])
            self.assertFalse((out / "perf.s0005/evolution.yaml").exists())
            self.assertIn("species: perf.s0005", (out / "perf.s0006/evolution.yaml").read_text())
            self.assertIn("  - perf.s0006\n", (out / "load_order.yaml").read_text())

    def test_the_pack_has_a_row_per_species(self) -> None:
        with tempfile.TemporaryDirectory() as folder:
            out = Path(folder) / "pack"
            species_gen.main(["pack", str(out), "--count", "3"])
            self.assertEqual((out / "data/digimon.yaml").read_text().count('- id: "perf:'), 3)
            self.assertEqual((out / "data/raise.yaml").read_text().count('- digimon: "perf:'), 3)


if __name__ == "__main__":
    unittest.main()
