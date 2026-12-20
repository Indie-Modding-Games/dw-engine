"""Tests of release.yml's publish checks (packages/tooling/ci/publish_checks.py)."""

from __future__ import annotations

import os
import subprocess
import sys
import tempfile
import unittest
import zipfile
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))

import publish_checks  # noqa: E402

SCRIPT = Path(__file__).resolve().parents[1] / "publish_checks.py"
RELEASE = "a" * 64
DEBUG = "b" * 64
# apksigner verify --print-certs, as the build-tools before and after 35 print it.
OLD_FORMAT = f"""Signer #1 certificate DN: CN=dwe
Signer #1 certificate SHA-256 digest: {RELEASE}
Signer #1 certificate SHA-1 digest: {'c' * 40}
Signer #1 certificate MD5 digest: {'d' * 32}
"""
NEW_FORMAT = f"""Signer (minSdkVersion=24, maxSdkVersion=2147483647) certificate DN: CN=dwe
V3.0 Signer: certificate SHA-256 digest: {RELEASE}
V3.0 Signer: certificate SHA-1 digest: {'c' * 40}
WARNING: META-INF/com/android/build/gradle/app-metadata.properties not protected by signature.
"""
TWO_SIGNERS = OLD_FORMAT + f"Signer #2 certificate SHA-256 digest: {DEBUG}\n"


def complete(root: Path) -> None:
    for kind, name in publish_checks.wanted():
        folder = root / f"{kind}-{name}"
        folder.mkdir(parents=True)
        (folder / f"{name}.bin").write_text("x")


class Built(unittest.TestCase):
    def test_every_computer_built_gives_the_game_platforms(self):
        with tempfile.TemporaryDirectory() as tmp:
            complete(Path(tmp))
            summary, missing, platforms = publish_checks.built(Path(tmp), {"TAG": "v0.1.0-beta.7"})
        self.assertEqual(missing, [])
        self.assertEqual(platforms, list(publish_checks.GAME_PLATFORMS))
        self.assertIn("## Release v0.1.0-beta.7", summary)
        self.assertNotIn("**Not published**", "\n".join(summary))

    def test_a_launcher_github_never_started_is_missing(self):
        with tempfile.TemporaryDirectory() as tmp:
            complete(Path(tmp))
            for file in (Path(tmp) / "launcher-macos").iterdir():
                file.unlink()
            summary, missing, _ = publish_checks.built(Path(tmp), {})
        self.assertEqual(missing, ["launcher macos"])
        self.assertIn("| launcher | macos | **MISSING** |", summary)

    def test_the_summary_says_where_the_files_came_from(self):
        env = {"PACKAGES_RUN": "42", "PROMOTED": " ".join(publish_checks.GAME_PLATFORMS),
               "GITHUB_SERVER_URL": "https://github.com", "GITHUB_REPOSITORY": "o/r",
               "LAUNCHER": "reuse", "PREVIOUS": "v0.1.0-beta.6"}
        with tempfile.TemporaryDirectory() as tmp:
            complete(Path(tmp))
            summary, _, _ = publish_checks.built(Path(tmp), env)
        line = summary[2]
        self.assertIn("[42](https://github.com/o/r/actions/runs/42);", line)
        self.assertIn("launcher reused from v0.1.0-beta.6.", line)
        env["LAUNCHER"] = "fetch"
        with tempfile.TemporaryDirectory() as tmp:
            complete(Path(tmp))
            summary, _, _ = publish_checks.built(Path(tmp), env)
        self.assertIn("launcher fetched from dw-launcher.", summary[2])

    def test_a_partial_promotion_says_which_packages_were_built_here(self):
        env = {"PACKAGES_RUN": "42", "PROMOTED": "linux-x86_64 windows-x86_64",
               "GITHUB_SERVER_URL": "https://github.com", "GITHUB_REPOSITORY": "o/r"}
        with tempfile.TemporaryDirectory() as tmp:
            complete(Path(tmp))
            summary, missing, _ = publish_checks.built(Path(tmp), env)
        self.assertEqual(missing, [])
        self.assertIn("for linux-x86_64, windows-x86_64, the others built in this run", summary[2])
        self.assertIn("| game | linux-x86_64 | promoted: linux-x86_64.bin |", summary)
        self.assertIn("| game | darwin-aarch64 | built: darwin-aarch64.bin |", summary)

    def test_a_promoted_computer_that_did_not_arrive_is_missing(self):
        env = {"PACKAGES_RUN": "42", "PROMOTED": "linux-x86_64 windows-x86_64"}
        with tempfile.TemporaryDirectory() as tmp:
            complete(Path(tmp))
            for file in (Path(tmp) / "game-windows-x86_64").iterdir():
                file.unlink()
            _, missing, _ = publish_checks.built(Path(tmp), env)
        self.assertEqual(missing, ["game windows-x86_64"])

    def test_a_group_of_computers_is_checked_on_its_own(self):
        with tempfile.TemporaryDirectory() as tmp:
            complete(Path(tmp))
            for file in (Path(tmp) / "game-darwin-x86_64").iterdir():
                file.unlink()
            summary, missing, platforms = publish_checks.built(
                Path(tmp), {"TAG": "v1"}, ("linux-x86_64", "windows-x86_64"), ("linux", "windows"))
        self.assertEqual((missing, platforms), ([], ["linux-x86_64", "windows-x86_64"]))
        self.assertEqual(summary[0], "## Release v1: linux-x86_64, windows-x86_64, linux, windows")
        self.assertNotIn("darwin", "\n".join(summary))

    def test_the_command_writes_the_output_only_when_nothing_is_missing(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp) / "artifacts"
            complete(root)
            output, summary = Path(tmp) / "output", Path(tmp) / "summary"
            env = dict(os.environ, GITHUB_OUTPUT=str(output), GITHUB_STEP_SUMMARY=str(summary), TAG="v1")
            run = subprocess.run([sys.executable, "-B", str(SCRIPT), "built", "--artifacts", str(root)], env=env,
                                 capture_output=True, text=True, check=False)
            self.assertEqual(run.returncode, 0, run.stderr)
            self.assertEqual(output.read_text(), "platforms=" + " ".join(publish_checks.GAME_PLATFORMS) + "\n")
            (root / "game-darwin-x86_64" / "darwin-x86_64.bin").unlink()
            output.unlink()
            run = subprocess.run([sys.executable, "-B", str(SCRIPT), "built", "--artifacts", str(root)], env=env,
                                 capture_output=True, text=True, check=False)
            self.assertEqual(run.returncode, 1)
            self.assertIn("Missing: game darwin-x86_64; nothing of", run.stderr)
            self.assertFalse(output.exists())
            self.assertIn("**Not published**", summary.read_text())


class ApkFiles(unittest.TestCase):
    def test_an_apk_needs_the_game_of_its_abi(self):
        names = ["lib/arm64-v8a/libdwe-game.so", "lib/arm64-v8a/libdwx.so", "assets/packs/game.pak",
                 "assets/EXTRACTOR_VERSION", "AndroidManifest.xml"]
        self.assertEqual(publish_checks.apk_missing(names, "arm64-v8a"), [])
        self.assertEqual(publish_checks.apk_missing(names, "x86_64"),
                         ["lib/x86_64/libdwe-game.so", "lib/x86_64/libdwx.so"])

    def test_the_command_reads_the_zip(self):
        with tempfile.TemporaryDirectory() as tmp:
            apk = Path(tmp) / "app.apk"
            with zipfile.ZipFile(apk, "w") as out:
                out.writestr("lib/x86_64/libdwe-game.so", "x")
                out.writestr("assets/packs/game.pak", "x")
                out.writestr("assets/EXTRACTOR_VERSION", "1")
            run = subprocess.run([sys.executable, "-B", str(SCRIPT), "apk-files", "--apk", str(apk), "--abi", "x86_64"],
                                 capture_output=True, text=True, check=False)
        self.assertEqual(run.returncode, 1)
        self.assertIn("has no lib/x86_64/libdwx.so", run.stderr)


class ApkSigners(unittest.TestCase):
    def test_both_apksigner_formats_name_the_signer(self):
        self.assertEqual(publish_checks.signer_digests(OLD_FORMAT), {RELEASE})
        self.assertEqual(publish_checks.signer_digests(NEW_FORMAT), {RELEASE})
        self.assertIsNone(publish_checks.signers_problem(OLD_FORMAT, 0, RELEASE))
        self.assertIsNone(publish_checks.signers_problem(NEW_FORMAT, 0, RELEASE))

    def test_the_debug_key_or_a_second_signer_is_refused(self):
        self.assertIn(DEBUG, publish_checks.signers_problem(OLD_FORMAT.replace(RELEASE, DEBUG), 0, RELEASE))
        self.assertIsNotNone(publish_checks.signers_problem(TWO_SIGNERS, 0, RELEASE))
        self.assertIn("no certificate", publish_checks.signers_problem("DOES NOT VERIFY\n", 0, RELEASE))

    def test_a_failed_verify_is_refused_whatever_it_printed(self):
        self.assertIn("exited with 1", publish_checks.signers_problem(OLD_FORMAT, 1, RELEASE))


if __name__ == "__main__":
    unittest.main()
