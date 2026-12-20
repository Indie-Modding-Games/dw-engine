"""Tests of the skin look check (packages/tooling/ci/skin_look.py)."""

from __future__ import annotations

import contextlib
import io
import sys
import tempfile
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))

import skin_look  # noqa: E402
from skin_look_rules import Matcher, parse_rcss, parse_rml  # noqa: E402

UI = "packages/ui_classic/packs/ui_classic/ui"
LIST = Path("skin_look.yaml")
DOCUMENT = """<rml><head><link type="text/rcss" href="structure.rcss"/></head>
<body><div id="panel"><p id="title">Title</p><span class="row" id="row-0"></span><div id="gone"><b id="inner"/></div>
</div></body></rml>"""
STRUCTURE = """#panel { background-color: #101010; }
#title { color: #ffffff; }
.row { color: #cccccc; }
#gone { display: none; }
#inner { color: #ff0000; }
"""


class SkinLookTests(unittest.TestCase):
    def setUp(self):
        self.folder = tempfile.TemporaryDirectory()
        self.root = Path(self.folder.name)
        self.write("packages/tooling/ci/skin_coverage.yaml", "base_skins: [base]\ninherit: []\n")
        self.write(f"{UI}/menu/document.rml", DOCUMENT)
        self.write(f"{UI}/menu/structure.rcss", STRUCTURE)
        self.skin("base", None)
        self.skin("classic", "base", "#panel { background-color: #202020; }\n#title { color: #ffff00; }\n")

    def tearDown(self):
        self.folder.cleanup()

    def write(self, path: str, text: str) -> None:
        (self.root / path).parent.mkdir(parents=True, exist_ok=True)
        (self.root / path).write_text(text, encoding="utf-8")

    def skin(self, skin_id: str, extends: str | None, sheet: str | None = None) -> None:
        lines = [f"id: {skin_id}"] + ([f"extends: {extends}"] if extends else [])
        if sheet is not None:
            lines += ["screens:", "  menu: {styles: [menu/style]}"]
            self.write(f"{UI}/skins/{skin_id}/menu/style.rcss", sheet)
        self.write(f"{UI}/skins/{skin_id}/skin.yaml", "\n".join(lines) + "\n")

    def check(self, entries: str = "") -> tuple[int, str]:
        self.write(str(LIST), f"allow:\n{entries}" if entries else "allow: []\n")
        output = io.StringIO()
        with contextlib.redirect_stdout(output):
            status = skin_look.check(self.root, LIST, False)
        return status, output.getvalue()

    def test_a_generic_rule_the_skin_does_not_restyle_fails_naming_the_rule_and_the_element(self):
        status, output = self.check()
        self.assertEqual(status, 1)
        self.assertIn("ui/menu/structure.rcss `.row` gives its look to elements the skins classic do not restyle:"
                      " menu span#row-0.row", output)
        self.assertNotIn("`#title`", output)
        self.assertNotIn("`#panel`", output)

    def test_an_element_a_display_none_hides_is_left_out_with_its_children(self):
        _, output = self.check()
        self.assertNotIn("#inner", output)

    def test_the_base_skin_itself_is_not_checked(self):
        _, output = self.check()
        self.assertNotIn("skins base", output)
        self.assertIn("1 skins", output)

    def test_a_listed_rule_passes_and_baseline_counts_as_debt(self):
        status, output = self.check("  - {sheet: menu/structure.rcss, selector: .row, skins: [classic], reason: baseline}\n")
        self.assertEqual((status, output),
                         (0, "skin look: 1 screens in 1 skins, 0 rules allowed, 1 baseline rules still to restyle\n"))

    def test_a_broken_or_stale_entry_is_reported(self):
        status, output = self.check("  - {sheet: menu/structure.rcss, selector: .row, skins: [retro], reason: ''}\n")
        self.assertEqual(status, 1)
        self.assertIn("no skin retro", output)
        self.assertIn("the reason is empty", output)
        status, output = self.check("  - {sheet: menu/structure.rcss, selector: .row, skins: [classic], reason: x}\n"
                                    "  - {sheet: menu/structure.rcss, selector: '#title', skins: [classic], reason: x}\n")
        self.assertEqual(status, 0)
        self.assertIn("remove their entries: menu/structure.rcss #title", output)

    def test_a_class_the_ui_lua_sets_is_a_state_the_rule_may_need(self):
        element = next(e for e in parse_rml(DOCUMENT).elements if e.id == "row-0")
        rule = parse_rcss(".row.held { color: #fff; }", "s")[0]
        self.assertFalse(Matcher(lambda cls: False).selector(rule.selector, element).ok)
        found = Matcher(lambda cls: cls == "held").selector(rule.selector, element)
        self.assertEqual((found.ok, found.anchored, found.states), (True, True, (".held",)))


if __name__ == "__main__":
    unittest.main()
