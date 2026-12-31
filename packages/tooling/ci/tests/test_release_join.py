"""Tests of the computers added to a published release (packages/tooling/ci/release_join.py), on a fake GitHub."""

from __future__ import annotations

import json
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path
from unittest import mock

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import release_join  # noqa: E402

REPO = "o/r"
TAG = "v0.1.0-beta.9"


class FakeRelease:
    """The assets of one release and every gh call, in order."""

    def __init__(self, names):
        self.assets = {name: f"https://api/assets/{i}" for i, name in enumerate(names)}
        self.next_id = len(names)
        self.calls: list[list[str]] = []
        self.answers: list[str] = []
        self.contents = {"game-manifest.json": '{"packages": {"linux-x86_64": {}}}', "latest.json": '{"v": 1}'}

    def __call__(self, args):
        self.calls.append(args)
        if args[0] == "api" and args[1] == f"repos/{REPO}/releases/tags/{TAG}":
            return json.dumps({"assets": [{"name": n, "url": u} for n, u in self.assets.items()]})
        if args[:2] == ["api", "-X"]:
            url = args[3]
            name = next(n for n, u in self.assets.items() if u == url)
            answer = self.answers.pop(0) if self.answers else ""
            if answer == "refused":
                raise subprocess.CalledProcessError(1, args, stderr="HTTP 502")
            if args[2] == "DELETE":
                del self.assets[name]
            else:
                self.assets[args[5].removeprefix("name=")] = self.assets.pop(name)
            if answer == "lost":
                raise subprocess.CalledProcessError(1, args, stderr="HTTP 502")
            return ""
        if args[:2] == ["release", "download"]:
            folder = Path(args[args.index("-D") + 1])
            for name, text in self.contents.items():
                (folder / name).write_text(text, encoding="utf-8")
            return ""
        if args[:2] == ["release", "upload"]:
            name = Path(args[-1]).name
            self.assets[name] = f"https://api/assets/{self.next_id}"
            self.next_id += 1
            return ""
        raise AssertionError(args)

    def uploads(self):
        return [Path(c[-1]).name for c in self.calls if c[:2] == ["release", "upload"]]


class Join(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.folder = Path(self.tmp.name) / "dist"
        self.released = Path(self.tmp.name) / "released.txt"
        self.gh = FakeRelease(["dwe-game-linux.tar.xz", "game-manifest.json", "latest.json"])

    def tearDown(self):
        self.tmp.cleanup()

    def test_the_files_go_first_and_the_game_manifest_last(self):
        release_join.fetch(self.gh, REPO, TAG, self.folder, self.released)
        self.assertEqual(self.released.read_text().split(), ["dwe-game-linux.tar.xz", "game-manifest.json",
                                                              "latest.json"])
        (self.folder / "dwe-game-mac.tar.xz").write_text("mac")
        (self.folder / "dwe-game-mac.tar.xz.sig").write_text("sig")
        (self.folder / "game-manifest.json").write_text('{"packages": {"linux-x86_64": {}, "darwin-aarch64": {}}}')
        (self.folder / "latest.json").write_text('{"v": 2}')
        sent = release_join.upload(self.gh, REPO, TAG, self.folder)
        self.assertEqual(sent, ["dwe-game-mac.tar.xz", "dwe-game-mac.tar.xz.sig", "latest.json",
                                "game-manifest.json"])
        self.assertEqual(self.gh.uploads(), ["dwe-game-mac.tar.xz", "dwe-game-mac.tar.xz.sig", "latest.json.next",
                                             "game-manifest.json.next"])
        self.assertEqual(sorted(self.gh.assets), ["dwe-game-linux.tar.xz", "dwe-game-mac.tar.xz",
                                                  "dwe-game-mac.tar.xz.sig", "game-manifest.json", "latest.json"])

    def test_an_unchanged_manifest_is_not_replaced(self):
        release_join.fetch(self.gh, REPO, TAG, self.folder, self.released)
        (self.folder / "dwe-game-android.tar.xz").write_text("packs")
        (self.folder / "game-manifest.json").write_text('{"packages": {"android-aarch64": {}}}')
        sent = release_join.upload(self.gh, REPO, TAG, self.folder)
        self.assertEqual(sent, ["dwe-game-android.tar.xz", "game-manifest.json"])

    def test_the_old_manifest_stays_until_the_new_one_is_uploaded(self):
        release_join.fetch(self.gh, REPO, TAG, self.folder, self.released)
        (self.folder / "game-manifest.json").write_text('{"new": true}')
        old = self.gh.assets["game-manifest.json"]
        release_join.replace(self.gh, REPO, TAG, self.folder / "game-manifest.json")
        upload = next(i for i, c in enumerate(self.gh.calls) if c[:2] == ["release", "upload"])
        delete = next(i for i, c in enumerate(self.gh.calls) if c[:3] == ["api", "-X", "DELETE"] and c[3] == old)
        self.assertLess(upload, delete)
        self.assertNotEqual(self.gh.assets["game-manifest.json"], old)
        self.assertNotIn("game-manifest.json.next", self.gh.assets)

    def test_a_temporary_file_a_failed_run_left_is_replaced(self):
        self.gh.assets["game-manifest.json.next"] = "https://api/assets/99"
        release_join.fetch(self.gh, REPO, TAG, self.folder, self.released)
        (self.folder / "game-manifest.json").write_text('{"new": true}')
        release_join.replace(self.gh, REPO, TAG, self.folder / "game-manifest.json")
        self.assertIn(["api", "-X", "DELETE", "https://api/assets/99"], self.gh.calls)
        self.assertEqual(list(self.gh.assets).count("game-manifest.json"), 1)

    def replace_with(self, answers):
        release_join.fetch(self.gh, REPO, TAG, self.folder, self.released)
        (self.folder / "game-manifest.json").write_text('{"new": true}')
        self.gh.answers = answers
        with mock.patch.object(release_join.time, "sleep"):
            release_join.replace(self.gh, REPO, TAG, self.folder / "game-manifest.json")

    def test_an_error_after_the_change_was_made_does_not_leave_it_half_done(self):
        old = self.gh.assets["game-manifest.json"]
        self.replace_with(["lost", "lost"])
        self.assertNotEqual(self.gh.assets["game-manifest.json"], old)
        self.assertNotIn("game-manifest.json.next", self.gh.assets)

    def test_a_refused_change_is_tried_again(self):
        self.replace_with(["refused", "", "refused", "refused", ""])
        self.assertIn("game-manifest.json", self.gh.assets)
        self.assertNotIn("game-manifest.json.next", self.gh.assets)

    def test_a_change_that_is_always_refused_fails(self):
        with self.assertRaises(subprocess.CalledProcessError):
            self.replace_with(["refused"] * release_join.TRIES)
        self.assertIn("game-manifest.json", self.gh.assets)

    def test_a_release_without_its_manifests_is_refused(self):
        gh = FakeRelease(["dwe-game-linux.tar.xz"])
        with self.assertRaises(SystemExit):
            release_join.fetch(gh, REPO, TAG, self.folder, self.released)


if __name__ == "__main__":
    unittest.main()
