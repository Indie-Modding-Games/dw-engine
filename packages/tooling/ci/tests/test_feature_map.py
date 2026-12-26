"""Tests of the feature map's check (packages/tooling/ci/feature_map.py)."""

from __future__ import annotations

import contextlib
import io
import sys
import tempfile
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))

import feature_map  # noqa: E402

ENTRY = """- id: save.load
  module: save
  reach: "Save at a machine and load the slot"
  proof:
    unit: [packages/game/save/tests/slots_tests.cpp]
    e2e: []
  evidence: "the loaded game"
"""


class FeatureMapTests(unittest.TestCase):
    def setUp(self):
        self.folder = tempfile.TemporaryDirectory()
        self.root = Path(self.folder.name)
        self.write("packages/game/save/CMakeLists.txt", "dwe_add_module(save LAYER game)\n")
        self.write("packages/game/save/tests/slots_tests.cpp", "")
        (self.root / "apps").mkdir()

    def tearDown(self):
        self.folder.cleanup()

    def write(self, path: str, text: str) -> None:
        (self.root / path).parent.mkdir(parents=True, exist_ok=True)
        (self.root / path).write_text(text, encoding="utf-8")

    def check(self, text: str) -> tuple[int, str]:
        self.write("packages/tooling/ci/features.yaml", text)
        output = io.StringIO()
        with contextlib.redirect_stdout(output):
            status = feature_map.check(self.root, Path("packages/tooling/ci/features.yaml"))
        return status, output.getvalue()

    def test_an_entry_with_every_field_and_existing_proof_passes(self):
        self.assertEqual(self.check(ENTRY), (0, "packages/tooling/ci/features.yaml: 1 features\n"))

    def test_a_missing_proof_file_or_module_fails(self):
        status, output = self.check(ENTRY.replace("slots_tests", "gone_tests").replace("module: save", "module: x"))
        self.assertEqual(status, 1)
        self.assertIn("its proof packages/game/save/tests/gone_tests.cpp does not exist", output)
        self.assertIn("its module x is not a package", output)

    def test_a_feature_without_proof_is_a_counted_gap(self):
        status, output = self.check(ENTRY.replace("[packages/game/save/tests/slots_tests.cpp]", "[]"))
        self.assertEqual(status, 0)
        self.assertIn("warning: 1 features have no test yet: save.load", output)


if __name__ == "__main__":
    unittest.main()
