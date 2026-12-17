"""Tests of the CI timing report (packages/tooling/ci/ci_minutes.py)."""

from __future__ import annotations

import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import ci_minutes  # noqa: E402


def job(name: str, start: str, end: str, *, labels=("ubuntu-24.04",), conclusion: str = "success") -> dict:
    return {"name": name, "started_at": start, "completed_at": end, "labels": list(labels), "conclusion": conclusion}


class Summary(unittest.TestCase):
    def test_wall_last_job_and_runner_minutes(self):
        jobs = [job("plan", "2026-12-16T16:00:00Z", "2026-12-16T16:01:00Z"),
                job("game (linux-x86_64, ubuntu-24.04)", "2026-12-16T16:01:00Z", "2026-12-16T16:11:00Z"),
                job("game (darwin-aarch64, macos-15, arm64)", "2026-12-16T16:01:00Z", "2026-12-16T16:31:00Z",
                    labels=("macos-15",)),
                job("skipped", "2026-12-16T16:00:00Z", "2026-12-16T18:00:00Z", conclusion="skipped")]
        summary = ci_minutes.run_summary(jobs)
        self.assertEqual(summary["wall"], 31)
        self.assertEqual(summary["last"], "game (darwin-aarch64)")
        self.assertEqual(summary["runner"], {"linux": 11, "macos": 30})
        self.assertEqual(summary["jobs"]["game (linux-x86_64)"], 10)

    def test_no_job_ran(self):
        self.assertIsNone(ci_minutes.run_summary([{"name": "x", "started_at": None, "completed_at": None}]))

    def test_percentile(self):
        self.assertEqual(ci_minutes.percentile([], .5), 0)
        self.assertEqual(ci_minutes.percentile([5, 1, 3], .5), 3)
        self.assertEqual(ci_minutes.percentile(list(range(1, 11)), .9), 9)


class Report(unittest.TestCase):
    def test_filters_dates_and_reads_successful_runs_only(self):
        calls = []

        def api(args):
            calls.append(args)
            if args[:2] == ["run", "list"]:
                return [{"databaseId": 1, "conclusion": "success", "createdAt": "2026-12-10T10:00:00Z",
                         "event": "pull_request"},
                        {"databaseId": 2, "conclusion": "failure", "createdAt": "2026-12-11T10:00:00Z",
                         "event": "pull_request"},
                        {"databaseId": 3, "conclusion": "success", "createdAt": "2026-12-01T10:00:00Z",
                         "event": "pull_request"}]
            return {"jobs": [job("linux", "2026-12-10T10:00:00Z", "2026-12-10T10:20:00Z")]}

        report = ci_minutes.workflow_report(api, "o/r", "ci.yml", "2026-12-07", "2026-12-17", 50, [])
        self.assertEqual(report["runs"], 2)
        self.assertEqual(report["conclusions"], {"success": 1, "failure": 1})
        self.assertEqual([s["id"] for s in report["success"]], [1])
        self.assertEqual(sum(1 for c in calls if c[0] == "api"), 1)
        text = "\n".join(ci_minutes.describe(report))
        self.assertIn("p50 20.0", text)


if __name__ == "__main__":
    unittest.main()
