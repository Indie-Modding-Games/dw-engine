"""Tests of the release manifests' checks (packages/tooling/package/release_manifest.py)."""

from __future__ import annotations

import argparse
import hashlib
import json
import sys
import tempfile
import unittest
from pathlib import Path
from unittest import mock

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))

import release_manifest  # noqa: E402

PLATFORMS = {"linux-x86_64", "windows-x86_64", "darwin-aarch64", "darwin-x86_64"}


class LatestKeys(unittest.TestCase):
    def test_plain_keys(self):
        self.assertEqual(release_manifest.latest_key_problems(set(PLATFORMS), PLATFORMS), [])

    def test_installer_keys_of_a_computer(self):
        keys = PLATFORMS | {"linux-x86_64-deb", "linux-x86_64-appimage"}
        self.assertEqual(release_manifest.latest_key_problems(keys, PLATFORMS), [])

    def test_installer_key_without_its_plain_key(self):
        keys = (PLATFORMS - {"linux-x86_64"}) | {"linux-x86_64-deb"}
        self.assertEqual(len(release_manifest.latest_key_problems(keys, PLATFORMS)), 1)

    def test_installer_key_of_another_computer(self):
        keys = PLATFORMS | {"linux-aarch64-deb"}
        self.assertEqual(len(release_manifest.latest_key_problems(keys, PLATFORMS)), 1)

    def test_missing_computer(self):
        keys = PLATFORMS - {"darwin-x86_64"}
        self.assertEqual(len(release_manifest.latest_key_problems(keys, PLATFORMS)), 1)


REPO = "owner/game"
FILES = {"dwe-launcher.AppImage", "dwe-launcher.deb"}


class BundleUrls(unittest.TestCase):
    def check(self, url):
        return release_manifest.bundle_url_problem("linux-x86_64", url, REPO, FILES)

    def test_download_url_of_a_folder_file(self):
        self.assertIsNone(self.check(f"https://github.com/{REPO}/releases/download/v0.1.0-beta.9/dwe-launcher.deb"))

    def test_api_asset_url(self):
        self.assertIsNone(self.check(f"https://api.github.com/repos/{REPO}/releases/assets/715331005"))

    def test_download_url_of_another_file(self):
        self.assertIsNotNone(self.check(f"https://github.com/{REPO}/releases/download/v0.1.0-beta.9/other.deb"))

    def test_other_repository(self):
        self.assertIsNotNone(self.check("https://github.com/someone/else/releases/download/v1/dwe-launcher.deb"))
        self.assertIsNotNone(self.check("https://api.github.com/repos/someone/else/releases/assets/1"))


class PacksOnlyPackage(unittest.TestCase):
    """The phone's packs are in game-manifest.json but not in latest.json (no launcher for them)."""

    def run_check(self, packs_only):
        with tempfile.TemporaryDirectory() as tmp:
            folder = Path(tmp) / "dist"
            folder.mkdir()
            packages = {}
            for key in ("linux-x86_64", "android-aarch64"):
                asset = folder / f"dwe-game-0.1.0-beta.1-{key}.tar.xz"
                asset.write_bytes(b"x" * (2 << 20))
                (folder / (asset.name + ".sig")).write_text("sig-" + key, encoding="utf-8")
                packages[key] = {"asset": asset.name, "size": asset.stat().st_size,
                                 "sha256": hashlib.sha256(asset.read_bytes()).hexdigest(),
                                 "signature": "sig-" + key}
            (folder / "game-manifest.json").write_text(json.dumps(
                {"schema": 1, "version": "0.1.0-beta.1", "commit": "abcdef0", "extractor_version": 1,
                 "packages": packages}), encoding="utf-8")
            (Path(tmp) / "key.pub").write_text("key", encoding="utf-8")
            args = argparse.Namespace(folder=str(folder), pubkey=str(Path(tmp) / "key.pub"),
                                      platform=["linux-x86_64"], packs_only=packs_only, latest=None,
                                      repo=REPO, commit="abcdef0")
            with mock.patch.object(release_manifest, "verify_signature", return_value=""):
                release_manifest.check(args)

    def test_named_packs_only_package_passes(self):
        self.run_check(["android-aarch64"])

    def test_unnamed_extra_package_fails(self):
        with self.assertRaises(SystemExit):
            self.run_check([])


class HasPackage(unittest.TestCase):
    def run_main(self, key):
        with tempfile.TemporaryDirectory() as tmp:
            manifest = Path(tmp) / "game-manifest.json"
            manifest.write_text(json.dumps({"packages": {"android-aarch64": {}}}), encoding="utf-8")
            argv = ["release_manifest.py", "has-package", "--manifest", str(manifest), key]
            with mock.patch.object(sys, "argv", argv), self.assertRaises(SystemExit) as exit_:
                release_manifest.main()
            return exit_.exception.code

    def test_named_package_exits_zero(self):
        self.assertEqual(self.run_main("android-aarch64"), 0)

    def test_missing_package_exits_one(self):
        self.assertEqual(self.run_main("linux-x86_64"), 1)


if __name__ == "__main__":
    unittest.main()
