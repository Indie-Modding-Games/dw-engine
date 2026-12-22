"""Tests of the files release.yml's publish jobs reuse (packages/tooling/ci/release_files.py), on a fake GitHub."""

from __future__ import annotations

import sys
import tempfile
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import release_files  # noqa: E402

ENV = {"GITHUB_REPOSITORY": "o/r", "PACKAGES_RUN": "42", "TREE": "abc", "PREVIOUS": "v0.1.0-beta.8",
       "PROMOTED": "linux-x86_64 windows-x86_64 darwin-aarch64"}


class Recorder:
    def __init__(self, answers=None):
        self.calls: list[list[str]] = []
        self.answers = answers or {}

    def __call__(self, args):
        self.calls.append(args)
        for prefix, answer in self.answers.items():
            if " ".join(args).startswith(prefix):
                return answer
        return ""


class Files(unittest.TestCase):
    def test_only_the_promoted_packages_of_this_group_are_fetched(self):
        gh = Recorder()
        with tempfile.TemporaryDirectory() as tmp:
            got = release_files.promoted(gh, ENV, ["darwin-aarch64", "darwin-x86_64"], Path(tmp))
        self.assertEqual(got, ["darwin-aarch64"])
        self.assertEqual(gh.calls[0][:6], ["run", "download", "42", "-R", "o/r", "-n"])
        self.assertEqual(gh.calls[0][6], "package-darwin-aarch64-abc")

    def test_the_previous_launcher_files_go_to_one_folder_per_system(self):
        gh = Recorder()
        release_files.main(["launcher", "--systems", "macos android", "--dir", "artifacts"], gh, ENV)
        self.assertEqual(gh.calls[0], ["release", "download", "v0.1.0-beta.8", "-R", "o/r", "-D",
                                       "artifacts/launcher-macos", "-p", "dwe-launcher*.dmg*",
                                       "-p", "dwe-launcher*.app.tar.gz*"])
        self.assertEqual(gh.calls[1][6], "artifacts/launcher-android")

    def test_a_named_release_is_fetched_instead_of_the_previous_one(self):
        gh = Recorder()
        release_files.main(["launcher", "--systems", "linux", "--dir", "artifacts",
                            "--repo", "o/launcher", "--tag", "v0.1.29"], gh, ENV)
        self.assertEqual(gh.calls[0][:6], ["release", "download", "v0.1.29", "-R", "o/launcher", "-D"])

    def test_orphan_tags_are_the_older_ones_without_a_release(self):
        refs = "\n".join(f"refs/tags/v0.1.0-beta.{n}" for n in (3, 7, 8, 9, 10, 11)) + "\nrefs/tags/v0.1.0-beta.x\n"
        gh = Recorder({"api repos/o/r/git/matching-refs": refs,
                       "release list": "v0.1.0-beta.8\nv0.1.0-beta.10\nv0.1.0-beta.3\n"})
        self.assertEqual(release_files.orphan_tags(gh, "o/r", "v0.1.0-beta.10", keep=5),
                         ["v0.1.0-beta.7", "v0.1.0-beta.9"])

    def test_orphan_tags_stay_in_their_series(self):
        refs = "refs/tags/v1.0.0-release.8\nrefs/tags/v1.0.0-preview.9\nrefs/tags/v1.0.0-release.10\n"
        gh = Recorder({"api repos/o/r/git/matching-refs": refs, "release list": ""})
        self.assertEqual(release_files.orphan_tags(gh, "o/r", "v1.0.0-release.10", keep=5), ["v1.0.0-release.8"])
        self.assertIn("repos/o/r/git/matching-refs/tags/v1.0.0-release.", gh.calls[0])

    def test_the_command_deletes_them_only_when_asked(self):
        gh = Recorder({"api repos/o/r/git/matching-refs": "refs/tags/v0.1.0-beta.9\n", "release list": ""})
        release_files.main(["orphan-tags", "--before", "v0.1.0-beta.10"], gh, ENV)
        self.assertFalse(any("DELETE" in c for c in gh.calls))
        release_files.main(["orphan-tags", "--before", "v0.1.0-beta.10", "--delete"], gh, ENV)
        self.assertIn(["api", "-X", "DELETE", "repos/o/r/git/refs/tags/v0.1.0-beta.9"], gh.calls)


if __name__ == "__main__":
    unittest.main()
