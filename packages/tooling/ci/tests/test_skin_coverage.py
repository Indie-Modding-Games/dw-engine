"""Tests of the skin coverage check (packages/tooling/ci/skin_coverage.py)."""

from __future__ import annotations

import contextlib
import io
import sys
import tempfile
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))

import skin_coverage  # noqa: E402

UI = Path("ui")
LIST = Path("skin_coverage.yaml")


class SkinCoverageTests(unittest.TestCase):
    def setUp(self):
        self.folder = tempfile.TemporaryDirectory()
        self.root = Path(self.folder.name)
        self.skin("base", None, ["menu", "notice"])
        self.skin("classic", "base", ["menu"])
        self.skin("retro", "classic", [])
        for screen in ("menu", "notice"):
            self.write(f"ui/{screen}/document.rml", "<rml/>")
        self.write("ui/skins/base/theme.rcss", "")

    def tearDown(self):
        self.folder.cleanup()

    def write(self, path: str, text: str) -> None:
        (self.root / path).parent.mkdir(parents=True, exist_ok=True)
        (self.root / path).write_text(text, encoding="utf-8")

    def skin(self, skin_id: str, extends: str | None, screens: list[str]) -> None:
        lines = [f"id: {skin_id}"] + ([f"extends: {extends}"] if extends else []) + ["screens:"]
        lines += [f"  {screen}: {{styles: [{screen}/style]}}" for screen in screens]
        self.write(f"ui/skins/{skin_id}/skin.yaml", "\n".join(lines) + "\n")

    def check(self, entries: str = "") -> tuple[int, str]:
        self.write(str(LIST), f"base_skins: [base]\ninherit:\n{entries}")
        output = io.StringIO()
        with contextlib.redirect_stdout(output):
            status = skin_coverage.check(self.root, UI, LIST)
        return status, output.getvalue()

    def test_a_skin_styles_a_screen_with_its_own_sheet(self):
        skins = skin_coverage.skins_of(self.root / UI)
        self.assertTrue(skin_coverage.covered(skins, {"base"}, "classic", "menu"))

    def test_a_skin_inherits_the_sheet_of_a_skin_in_its_extends_chain(self):
        skins = skin_coverage.skins_of(self.root / UI)
        self.assertTrue(skin_coverage.covered(skins, {"base"}, "retro", "menu"))

    def test_the_base_skins_sheet_does_not_style_a_skin_that_extends_it(self):
        skins = skin_coverage.skins_of(self.root / UI)
        self.assertFalse(skin_coverage.covered(skins, {"base"}, "classic", "notice"))
        self.assertTrue(skin_coverage.covered(skins, {"base"}, "base", "notice"))

    def test_an_uncovered_screen_fails_naming_the_skins_and_where_to_style_it(self):
        status, output = self.check()
        self.assertEqual(status, 1)
        self.assertIn("the screen ui/notice has no style of its own in the skins classic, retro", output)
        self.assertIn("ui/skins/<skin>/notice/style.rcss", output)
        self.assertIn("skin_sheet.py notice", output)
        self.assertNotIn("ui/menu", output)

    def test_an_inherit_list_entry_passes_and_baseline_counts_as_debt(self):
        status, output = self.check("  - {screen: notice, skin: classic, reason: baseline}\n"
                                    "  - {screen: notice, skin: retro, reason: the same box}\n")
        self.assertEqual((status, output),
                         (0, "skin coverage: 2 screens in 3 skins, 1 inherited, 1 baseline pairs still to style\n"))

    def test_a_broken_or_stale_entry_is_reported(self):
        status, output = self.check("  - {screen: notice, skin: classic, reason: baseline}\n"
                                    "  - {screen: notice, skin: retro, reason: ''}\n"
                                    "  - {screen: gone, skin: retro, reason: old}\n"
                                    "  - {screen: menu, skin: classic, reason: old}\n")
        self.assertEqual(status, 1)
        self.assertIn("(notice, retro): the reason is empty", output)
        self.assertIn("no screen ui/gone/document.rml", output)
        self.assertIn("styled now, remove their entries: menu/classic", output)


if __name__ == "__main__":
    unittest.main()
