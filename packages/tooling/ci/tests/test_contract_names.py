"""Tests of the UI contract's names check (packages/tooling/ci/contract_names.py, name_expressions.py)."""

from __future__ import annotations

import contextlib
import io
import sys
import tempfile
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))

import contract_names  # noqa: E402
import name_expressions  # noqa: E402

CONTRACT = """format: 1
id_sets:
  - name: field
    summary: "The fields of a slot."
    values: [name, count]
files:
  - contract/shop.yaml
"""

ROW = """  - kind: Setting
    name: "{name}"
    value: Number
    summary: "A row."
"""

PUBLISHER = """
namespace {
constexpr std::string_view RowsList = "shop.row";
std::string rowName(std::size_t index, std::string_view field) {
  return std::format("{}.{}.{}", RowsList, index, field);
}
void addRow(ScreenSettings& out, std::size_t index) {
  const auto add = [&](std::string_view field, ui::UiValue value) {
    out.push_back({.name = rowName(index, field), .value = std::move(value)});
  };
  add("price", 1.0);
  add(index == 0 ? "first" : "count", 2.0);
}
} // namespace
void show(ui::Ui& ui) {
  ScreenSettings out{{.name = "shop.phase", .value = 1.0}};
  arguments.push_back({.name = "partner", .value = name});
  ui.setSetting(std::string{"shop."} + "money", 3.0);
  publish(ui, out, "shop.revision");
}
"""

SCRIPT = """
local function number(name)
  return tonumber(ui.setting(name)) or 0
end
local function draw(document)
  for row = 0, 5 do
    local prefix = "shop.row." .. row .. "."
    number(prefix .. "price")
    ui.setting(string.format("shop.slot.%d.name", row))
  end
  ui.send(open and "shop_close" or "shop_open")
end
"""


def names(path: str, text: str) -> set[str]:
    sources = name_expressions.Sources({path: text})
    sites = contract_names.called(sources, contract_names.LUA_CALLS) if path.endswith(".lua") \
        else contract_names.cpp_sites(sources)
    return {contract_names.shown(name) for name in contract_names.names_of(sources, sites)}


class NameExpressionTests(unittest.TestCase):
    def test_cpp_names_come_from_constants_helpers_and_lambdas(self):
        self.assertEqual(names("shop.cpp", PUBLISHER), {"shop.row.*.price", "shop.row.*.first", "shop.row.*.count",
                                                        "shop.phase", "shop.money", "shop.revision"})

    def test_lua_names_come_from_locals_formats_and_callers(self):
        self.assertEqual(names("shop.lua", SCRIPT),
                         {"shop.row.*.price", "shop.slot.*.name", "shop_close", "shop_open"})

    def test_a_loop_variable_is_not_a_constant(self):
        found = names("shop.lua", 'local id = "shop.phase"\nfor _, name in ipairs(list) do\n  ui.setting(name)\nend\n')
        self.assertEqual(found, {"*"})


class CoversTests(unittest.TestCase):
    def test_a_placeholder_is_one_part_of_the_name(self):
        row = f"shop.row.{contract_names.HOLE}.name"
        self.assertTrue(contract_names.covers(row, f"shop.row.{name_expressions.ANY}.name"))
        self.assertTrue(contract_names.covers(row, "shop.row.12.name"))
        self.assertFalse(contract_names.covers(row, "shop.row.1.2.name"))
        self.assertFalse(contract_names.covers(row, "shop.row.1.price"))


class CheckTests(unittest.TestCase):
    ROWS = ("shop.phase", "shop.money", "shop.revision", "shop.row.<n>.price", "shop.row.<n>.first",
            "shop.row.<n>.count")

    def setUp(self):
        self.folder = tempfile.TemporaryDirectory()
        self.root = Path(self.folder.name)
        self.write("packages/content/packs/ui/contract.yaml", CONTRACT)
        self.write("apps/game/src/shop.cpp", PUBLISHER)
        self.write("packages/tooling/ci/contract_names.yaml", "[]\n")
        self.write_rows(self.ROWS)

    def tearDown(self):
        self.folder.cleanup()

    def write(self, path: str, text: str) -> None:
        (self.root / path).parent.mkdir(parents=True, exist_ok=True)
        (self.root / path).write_text(text, encoding="utf-8")

    def write_rows(self, rows) -> None:
        self.write("packages/content/packs/ui/contract/shop.yaml",
                   "screen: shop\nentries:\n" + "".join(ROW.format(name=name) for name in rows))

    def check(self) -> tuple[int, str]:
        output = io.StringIO()
        with contextlib.redirect_stdout(output):
            status = contract_names.main(["--root", str(self.root)])
        return status, output.getvalue()

    def test_every_name_with_a_row_passes(self):
        self.assertEqual(self.check(), (0, ""))

    def test_a_name_without_a_row_fails_with_its_place(self):
        self.write_rows(name for name in self.ROWS if name != "shop.money")
        status, output = self.check()
        self.assertEqual(status, 1)
        self.assertIn("error: shop.money: no row in the UI contract (apps/game/src/shop.cpp:18)", output)

    def test_a_name_left_out_passes_and_an_unused_one_fails(self):
        self.write_rows(name for name in self.ROWS if name != "shop.row.<n>.first")
        self.write("packages/tooling/ci/contract_names.yaml", "- name: shop.row.*.first\n  reason: a test\n")
        self.assertEqual(self.check()[0], 0)
        self.write_rows(self.ROWS)
        self.assertEqual(self.check()[0], 0)
        (self.root / "packages/ui_classic/packs").mkdir(parents=True)
        with self.assertRaisesRegex(SystemExit, "nothing uses shop.row"):
            self.check()


if __name__ == "__main__":
    unittest.main()
