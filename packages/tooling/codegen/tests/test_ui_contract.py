"""The UI contract's generator (packages/tooling/codegen/ui_contract.py) and its YAML reader."""

from __future__ import annotations

import sys
import tempfile
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))

import contract_c  # noqa: E402
import contract_yaml  # noqa: E402
import ui_contract  # noqa: E402

SCREEN = """# A screen.
screen: bird
entries:
  - kind: Setting
    name: "bird.cursor"
    value: Number
    summary: "The row, \\"quoted\\" and caf\\u00e9."
  # A command.
  - kind: Command
    name: "bird_action"
    value: Text
    summary: "A move."
  - kind: Event
    name: "bird.changed"
    source: "bird.revision"
    summary: "It changed."
  - kind: Option
    name: "bird_speed"
    value: Text
    summary: "How fast the bird flies."
"""


def write_contract(folder: Path, screen: str = SCREEN) -> Path:
    (folder / "contract").mkdir()
    (folder / "contract" / "bird.yaml").write_text(screen, encoding="utf-8")
    index = folder / "contract.yaml"
    index.write_text("format: 1\nfiles:\n  - contract/bird.yaml\n", encoding="utf-8")
    return index


class YamlTests(unittest.TestCase):
    def test_reads_lists_of_scalars_and_mappings(self) -> None:
        document = contract_yaml.parse(SCREEN, Path("bird.yaml"))
        self.assertEqual(document["screen"], "bird")
        self.assertEqual(document["entries"][0]["summary"], 'The row, "quoted" and café.')
        self.assertEqual(len(document["entries"]), 4)

    def test_reads_flow_lists_of_words(self) -> None:
        document = contract_yaml.parse('a: [8, need, "x, y"]\nb: []\n', Path("x.yaml"))
        self.assertEqual(document, {"a": ["8", "need", "x, y"], "b": []})

    def test_rejects_what_the_subset_lacks(self) -> None:
        for text in ("a: 'single'\n", "a: [1, [2]]\n", "a: [1, 2\n", "a: word # comment\n",
                     "a:\n  - b: 1\n  - c\n    d: 2\n",
                     'a: "open\n', "a: 1\na: 2\n", "  - outside\n"):
            with self.subTest(text=text), self.assertRaises(contract_yaml.ContractYamlError):
                contract_yaml.parse(text, Path("x.yaml"))


class GeneratorTests(unittest.TestCase):
    def test_reads_entries_with_defaults(self) -> None:
        with tempfile.TemporaryDirectory() as folder:
            entries = ui_contract.read_contract(write_contract(Path(folder)))
        self.assertEqual([entry.kind for entry in entries], ["Setting", "Command", "Event", "Option"])
        self.assertEqual(entries[2].value, "Table")
        self.assertEqual(entries[2].source, "bird.revision")

    def test_rejects_duplicates_unknown_kinds_and_half_placeholders(self) -> None:
        twice = SCREEN + '  - kind: Command\n    name: "bird_action"\n    summary: "Again."\n'
        unknown = SCREEN.replace("kind: Setting", "kind: Gadget")
        half = SCREEN.replace("bird.cursor", "bird.row<n>")
        for screen in (twice, unknown, half):
            with self.subTest(screen=screen[-40:]), tempfile.TemporaryDirectory() as folder:
                with self.assertRaises(contract_yaml.ContractYamlError):
                    ui_contract.read_contract(write_contract(Path(folder), screen))

    def test_writes_ids_and_constants(self) -> None:
        with tempfile.TemporaryDirectory() as folder:
            entries = ui_contract.read_contract(write_contract(Path(folder)))
        header = ui_contract.cpp_header(entries)
        self.assertIn("  BirdAction,\n", header)
        self.assertIn('    "bird_action",\n', header)
        options = ui_contract.cpp_header(entries, ui_contract.OPTION_IDS)
        self.assertIn("enum class OptionId : std::uint16_t {\n  BirdSpeed,\n};", options)
        self.assertNotIn("BirdAction", options)
        self.assertNotIn("BirdSpeed", header)
        lua = ui_contract.lua_constants(entries)
        self.assertIn('commands = {\n  BirdAction = "bird_action",\n}', lua)
        self.assertIn('option_ids = {\n  BirdSpeed = "bird_speed",\n}', lua)
        self.assertIn(r'"The row, \"quoted\" and caf\303\251."', ui_contract.cpp_table(ui_contract.Contract(entries, {}, [])))

    def test_the_c_codes_match_the_shared_types_header(self) -> None:
        types = (ui_contract.ROOT / ui_contract.TYPES_HEADER).read_text(encoding="utf-8")
        contract_c.check_shared_types(types)
        with self.assertRaises(contract_yaml.ContractYamlError):
            contract_c.check_shared_types(types.replace("DWE_UI_V_STR = 8", "DWE_UI_V_STR = 9"))

    def test_the_lua_check_fails_on_a_stale_file(self) -> None:
        with tempfile.TemporaryDirectory() as folder:
            index = write_contract(Path(folder))
            lua = Path(folder) / "commands.lua"
            arguments = ["lua", "--contract", str(index), "--out", str(lua)]
            self.assertEqual(ui_contract.main(arguments), 0)
            self.assertEqual(ui_contract.main([*arguments, "--check"]), 0)
            lua.write_text("commands = {}\n", encoding="utf-8")
            self.assertEqual(ui_contract.main([*arguments, "--check"]), 1)

    def test_the_game_contract_reads(self) -> None:
        entries = ui_contract.read_contract(Path(__file__).resolve().parents[4] / "packages/content/packs/ui/contract.yaml")
        self.assertIn("bird_action", ui_contract.names_of(entries, "Command"))
        self.assertIn("vsync", ui_contract.names_of(entries, "Option"))


if __name__ == "__main__":
    unittest.main()
