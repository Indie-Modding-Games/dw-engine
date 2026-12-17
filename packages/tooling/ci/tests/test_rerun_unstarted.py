"""Tests of the re-run of runs GitHub never started (packages/tooling/ci/rerun_unstarted.py), on the jobs of real
failed runs."""

from __future__ import annotations

import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))

from rerun_unstarted import decide  # noqa: E402

NOT_ACQUIRED = "The job was not acquired by Runner of type hosted even after multiple attempts"
EXIT_1 = "Process completed with exit code 1."


def job(id_: int, name: str, conclusion: str, failed_step: str | None = None) -> dict:
    steps = [{"name": failed_step, "conclusion": "failure"}] if failed_step else []
    return {"id": id_, "name": name, "conclusion": conclusion, "steps": steps}


class Decide(unittest.TestCase):
    def test_a_macos_runner_never_acquired_and_the_publish_it_starved_are_re_run(self):
        # Release run 47830639342.
        jobs = [job(1, "plan", "success"), job(2, "launcher (macos, macos-15)", "cancelled"),
                job(3, "publish", "failure", "Check that every computer was built")]
        rerun, reason = decide(jobs, {2: [NOT_ACQUIRED], 3: [EXIT_1]})
        self.assertTrue(rerun)
        self.assertIn("launcher (macos, macos-15)", reason)

    def test_a_mac_never_acquired_and_the_late_publish_it_starved_are_re_run(self):
        jobs = [job(1, "publish", "success"), job(2, "game-mac (darwin-aarch64)", "cancelled"),
                job(3, "publish-mac", "failure", "Check that every computer was built")]
        rerun, reason = decide(jobs, {2: [NOT_ACQUIRED], 3: [EXIT_1]})
        self.assertTrue(rerun)
        self.assertIn("game-mac (darwin-aarch64)", reason)

    def test_the_weekly_build_without_a_mac_is_re_run(self):
        # Release run 49386388735 (scheduled: nothing to publish).
        jobs = [job(1, "game (darwin-x86_64)", "cancelled"),
                job(2, "game (darwin-aarch64)", "cancelled"), job(3, "publish", "skipped")]
        self.assertTrue(decide(jobs, {1: [NOT_ACQUIRED], 2: [NOT_ACQUIRED]})[0])

    def test_a_failed_test_is_never_re_run(self):
        # Platform check run 49421026723.
        rerun, reason = decide([job(1, "windows", "failure", "Launcher tests")], {1: [EXIT_1]})
        self.assertFalse(rerun)
        self.assertIn("windows", reason)

    def test_a_real_failure_beside_an_unstarted_job_is_never_re_run(self):
        jobs = [job(1, "android / build (host)", "failure", "Build"), job(2, "launcher (macos, macos-15)", "cancelled"),
                job(3, "publish", "failure", "Check that every computer was built")]
        self.assertFalse(decide(jobs, {1: [EXIT_1], 2: [NOT_ACQUIRED], 3: [EXIT_1]})[0])

    def test_publish_failing_elsewhere_is_a_real_failure(self):
        # Release run 46526459750: Sign the APKs.
        jobs = [job(1, "launcher (macos, macos-15)", "cancelled"), job(2, "publish", "failure", "Sign the APKs")]
        self.assertFalse(decide(jobs, {1: [NOT_ACQUIRED], 2: [EXIT_1]})[0])

    def test_a_publish_failure_alone_is_not_re_run(self):
        jobs = [job(1, "publish", "failure", "Check that every computer was built")]
        self.assertFalse(decide(jobs, {1: [EXIT_1]})[0])

    def test_a_cancelled_job_without_the_annotation_is_a_real_failure(self):
        self.assertFalse(decide([job(1, "game (linux-x86_64)", "cancelled")], {1: []})[0])


if __name__ == "__main__":
    unittest.main()
