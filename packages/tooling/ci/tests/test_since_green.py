"""Tests of what changed since a job last passed (packages/tooling/ci/since_green.py)."""

from __future__ import annotations

import contextlib
import io
import json
import subprocess
import sys
import tempfile
import unittest
import zipfile
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))

import since_green  # noqa: E402

REPO = "owner/game"
OWN, FORK = 1, 2


def zipped(listing: str) -> bytes:
    data = io.BytesIO()
    with zipfile.ZipFile(data, "w") as kept:
        kept.writestr(since_green.LIST_NAME, listing)
    return data.getvalue()


class FakeApi:
    """The artifacts of one name: (created, listing, head repository, expired, workflow)."""

    def __init__(self, *kept: tuple[str, str, int, bool, str]):
        self.kept = kept

    def __call__(self, path: str) -> bytes:
        if "artifacts?name=" in path:
            return json.dumps({"artifacts": [
                {"id": i, "created_at": created, "expired": expired,
                 "workflow_run": {"id": i, "repository_id": OWN, "head_repository_id": head}}
                for i, (created, _, head, expired, _) in enumerate(self.kept)]}).encode()
        if path.endswith("/zip"):
            return zipped(self.kept[int(path.split("/")[-2])][1])
        return json.dumps({"path": self.kept[int(path.split("/")[-1])][4]}).encode()


def green(created: str, listing: str, *, head: int = OWN, expired: bool = False,
          workflow: str = since_green.CI_WORKFLOW) -> tuple[str, str, int, bool, str]:
    return created, listing, head, expired, workflow


class SinceGreenTests(unittest.TestCase):
    def test_a_file_differs_when_its_contents_its_mode_or_its_presence_do(self):
        before = since_green.parse("a1 100644 same.md\nb1 100644 edited.cpp\nc1 100644 run.sh\nd1 100644 gone file.md\n")
        now = since_green.parse("a1 100644 same.md\nb2 100644 edited.cpp\nc1 100755 run.sh\ne1 160000 packages/ui\n")
        self.assertEqual(since_green.differing(before, now), ["edited.cpp", "gone file.md", "packages/ui", "run.sh"])

    def test_the_newest_list_counts(self):
        api = FakeApi(green("2026-01-01", "a1 100644 old"), green("2026-01-02", "a1 100644 new"))
        self.assertEqual(since_green.newest_green(api, REPO, "x"), {"new": "a1 100644"})

    def test_lists_of_forks_other_workflows_and_expired_ones_do_not_count(self):
        for ignored in ({"head": FORK}, {"expired": True}, {"workflow": ".github/workflows/other.yml"}):
            self.assertIsNone(since_green.newest_green(FakeApi(green("2026-01-01", "a1 100644 a", **ignored)), REPO, "x"))

    def test_a_checkout_is_compared_with_the_kept_list(self):
        with tempfile.TemporaryDirectory() as folder:
            def git(*args: str) -> None:
                subprocess.run(["git", "-C", folder, "-c", "user.name=t", "-c", "user.email=t@t", *args], check=True,
                               capture_output=True)
            git("init")
            Path(folder, "a.txt").write_text("1")
            Path(folder, "b.txt").write_text("1")
            git("add", ".")
            git("commit", "-m", "one")
            kept = Path(folder, "kept")
            self.assertEqual(since_green.main(["--root", folder, "save", str(kept)]), 0)
            Path(folder, "b.txt").write_text("2")
            git("commit", "-am", "two")
            ask = ["--root", folder, "changed", "--repo", REPO, "--pr", "7", "--job", "tests"]
            printed = io.StringIO()
            with contextlib.redirect_stdout(printed):
                self.assertEqual(since_green.main(ask, FakeApi(green("2026-01-01", kept.read_text()))), 0)
            self.assertEqual(printed.getvalue(), "b.txt\n")
            self.assertEqual(since_green.main(ask, FakeApi()), since_green.NOTHING_PASSED)


if __name__ == "__main__":
    unittest.main()
