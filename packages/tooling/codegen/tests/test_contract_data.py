"""The UI contract's ids, typed fields and C and TypeScript outputs (packages/tooling/codegen/contract_ids.py,
contract_fields.py, contract_c.py and contract_ts.py through ui_contract.py)."""

from __future__ import annotations

import contextlib
import io
import sys
import tempfile
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))

import contract_c  # noqa: E402
import contract_ids  # noqa: E402
import contract_yaml  # noqa: E402
import ui_contract  # noqa: E402

INDEX = """format: 1
id_sets:
  - name: field
    summary: "The fields of a row."
    values: [label, value]
  - name: commands
    summary: "The commands."
    of: Command
files:
  - contract/bird.yaml
"""
SCREEN = """screen: bird
entries:
  - kind: Setting
    name: "bird.speed"
    value: Number
    number: q16
    unit: world
    min: 0
    max: 4
    summary: "How fast."
  - kind: Setting
    name: "bird.row.<n>.<id>"
    value: Text
    index: [8, field]
    text: enum
    set: field
    summary: "A row."
  - kind: Command
    name: "bird_action"
    value: Text
    text: literal
    max: 16
    summary: "A move."
  - kind: Query
    name: "bird.where"
    value: Table
    signature: "bird.where() -> table"
    summary: "Where it is."
"""
SECOND = """screen: perch
tiers: [T2]
entries:
  - kind: Setting
    name: "bird.speed"
    value: Boolean
    summary: "The same name on another screen."
"""
REPOSITORY = Path(__file__).resolve().parents[4]


class Folder:
    def __init__(self, screen: str = SCREEN, second: str | None = None) -> None:
        self.temporary = tempfile.TemporaryDirectory()
        self.root = Path(self.temporary.name)
        (self.root / "contract").mkdir()
        index = INDEX
        if second is not None:
            index += "  - contract/perch.yaml\n"
            (self.root / "contract" / "perch.yaml").write_text(second, encoding="utf-8")
        self.write_screen(screen)
        self.index = self.root / "contract.yaml"
        self.index.write_text(index, encoding="utf-8")
        self.lock = self.root / "contract.ids"

    def write_screen(self, text: str) -> None:
        (self.root / "contract" / "bird.yaml").write_text(text, encoding="utf-8")

    def run(self, *arguments: str) -> tuple[int, str]:
        output = io.StringIO()
        with contextlib.redirect_stderr(output), contextlib.redirect_stdout(output):
            status = ui_contract.main([*arguments, "--contract", str(self.index)])
        return status, output.getvalue()

    def ids(self) -> dict[str, tuple[int, bool]]:
        return {line.name: (line.id, line.retired) for line in contract_ids.read(self.lock)}


class IdTests(unittest.TestCase):
    def setUp(self) -> None:
        self.folder = Folder()
        self.addCleanup(self.folder.temporary.cleanup)

    def test_ids_are_given_in_order_and_kept_when_entries_move_or_go(self) -> None:
        self.assertEqual(self.folder.run("ids")[0], 0)
        self.assertEqual(self.folder.ids()["bird_action"], (3, False))
        moved = SCREEN.replace('  - kind: Setting\n    name: "bird.speed"',
                               '  - kind: Report\n    name: "bird.seen"', 1)
        self.folder.write_screen(moved)
        self.assertEqual(self.folder.run("ids", "--check")[0], 1)
        self.assertEqual(self.folder.run("ids")[0], 0)
        self.assertEqual(self.folder.ids(), {"bird.speed": (1, True), "bird.row.<n>.<id>": (2, False),
                                             "bird_action": (3, False), "bird.where": (4, False),
                                             "bird.seen": (5, False)})
        self.folder.write_screen(SCREEN)
        self.assertEqual(self.folder.run("ids")[0], 0)
        self.assertEqual(self.folder.ids()["bird.speed"], (1, False))
        self.assertEqual(self.folder.ids()["bird.seen"], (5, True))

    def test_a_pinned_id_that_would_change_fails(self) -> None:
        self.folder.run("ids")
        self.folder.write_screen(SCREEN.replace('name: "bird_action"', 'name: "bird_action"\n    id: 9'))
        status, output = self.folder.run("ids")
        self.assertEqual(status, 1)
        self.assertIn("an existing id would change", output)
        self.assertEqual(self.folder.run("cpp", "--out", str(self.folder.root / "out"))[0], 1)

    def test_cpp_needs_an_up_to_date_lock(self) -> None:
        status, output = self.folder.run("cpp", "--out", str(self.folder.root / "out"))
        self.assertEqual(status, 1)
        self.assertIn("ui_contract.py ids", output)

    def test_a_hand_edited_lock_out_of_order_fails(self) -> None:
        self.folder.lock.write_text("2\tbird\tSetting\tbird.speed\n1\tbird\tCommand\tbird_action\n", encoding="utf-8")
        self.assertEqual(self.folder.run("ids", "--check")[0], 1)

    def test_an_older_lock_whose_lines_lost_their_id_is_reported(self) -> None:
        old = [contract_ids.IdLine(1, "bird", "Setting", "bird.speed"), contract_ids.IdLine(2, "bird", "Command", "x")]
        new = [contract_ids.IdLine(1, "bird", "Setting", "bird.speed"), contract_ids.IdLine(3, "bird", "Command", "x")]
        self.assertEqual(contract_ids.lost_since(old, new), ["2\tbird\tCommand\tx"])
        self.assertEqual(contract_ids.lost_since(old, old), [])


class FieldTests(unittest.TestCase):
    def test_typed_fields_and_their_defaults(self) -> None:
        folder = Folder(second=SECOND)
        self.addCleanup(folder.temporary.cleanup)
        contract = ui_contract.read_whole_contract(folder.index)
        speed, row, action, where, perch = contract.entries
        self.assertEqual((speed.fields.number, speed.fields.unit, speed.fields.maximum), ("q16", "world", "4"))
        self.assertEqual(row.fields.index, ("8", "field"))
        self.assertEqual((action.fields.text, action.fields.maximum, action.fields.rate), ("literal", "16", "change"))
        self.assertEqual((where.fields.tiers, where.fields.rate), (("T1", "T2", "T3"), "demand"))
        self.assertEqual(perch.fields.tiers, ("T2",))
        self.assertEqual(contract.sets["commands"].values, ("bird_action",))

    def test_fields_that_do_not_fit_the_entry_fail(self) -> None:
        for wrong in ('    index: [8]\n', '    index: [field, field]\n', '    number: int\n', '    rate: often\n',
                      '    tiers: [T4]\n', '    set: nowhere\n', '    unit: miles\n'):
            folder = Folder(SCREEN.replace('    summary: "A row."\n', wrong + '    summary: "A row."\n'))
            self.addCleanup(folder.temporary.cleanup)
            with self.subTest(wrong=wrong), self.assertRaises(contract_yaml.ContractYamlError):
                ui_contract.read_whole_contract(folder.index)


class OutputTests(unittest.TestCase):
    def setUp(self) -> None:
        self.folder = Folder(second=SECOND)
        self.addCleanup(self.folder.temporary.cleanup)
        self.folder.run("ids")

    def generate(self, name: str) -> dict[str, str]:
        out = self.folder.root / name
        self.assertEqual(self.folder.run("cpp", "--out", str(out))[0], 0)
        return {path.name: path.read_text(encoding="utf-8") for path in sorted(out.iterdir())}

    def test_the_outputs_are_the_same_on_every_run(self) -> None:
        self.assertEqual(self.generate("first"), self.generate("second"))

    def test_the_c_data_holds_ids_kinds_bounds_and_the_t0_subset(self) -> None:
        files = self.generate("out")
        header = files["dwe_ui_contract.h"]
        self.assertIn("  DWE_UI_ENTRY_SETTING_BIRD_SPEED = 1,\n", header)
        self.assertIn("  DWE_UI_ENTRY_SETTING_BIRD_SPEED_AT_PERCH = 5,\n", header)
        self.assertIn("#define DWE_UI_CONTRACT_T0_ENTRY_COUNT 3u\n", header)
        self.assertIn("  SettingBirdRowNId = 2,\n", files["EntryId.hpp"])
        self.assertIn('{2, DWE_UI_K_SETTING, DWE_UI_V_ENUM, 2, DWE_UI_RATE_CHANGE, {8, 2, 0}, 0, 15, '
                      '"bird.row.<n>.<id>"}', files["UiContractDescriptors.cpp"])
        self.assertIn("{3, 9, DWE_UI_V_TEXTKEY, {0, 0, 0}, 0},", files["dwe_ui_contract_t0.c"])
        self.assertNotIn("bird.where", files["dwe_ui_contract_t0.c"])

    def test_the_hash_follows_what_a_backend_relies_on_and_not_the_summaries(self) -> None:
        first = self.generate("first")["dwe_ui_contract.h"]
        self.folder.write_screen(SCREEN.replace("How fast.", "How fast it flies."))
        self.assertEqual(self.generate("second")["dwe_ui_contract.h"], first)
        self.folder.write_screen(SCREEN.replace("max: 4", "max: 4\n    rate: frame"))
        self.assertNotEqual(self.generate("third")["dwe_ui_contract.h"], first)

    def test_typescript_declares_values_ids_and_the_hash(self) -> None:
        out = self.folder.root / "ui_api.d.ts"
        self.assertEqual(self.folder.run("ts", "--out", str(out))[0], 0)
        text = out.read_text(encoding="utf-8")
        self.assertIn('  "bird.row.<n>.<id>": "label" | "value";\n', text)
        self.assertIn('  "bird/Setting/bird.speed": 1;\n', text)
        self.assertEqual(text.count('"bird.speed": '), 1)
        self.assertEqual(self.folder.run("ts", "--out", str(out), "--check")[0], 0)

    def test_the_size_report_counts_both_profiles(self) -> None:
        status, output = self.folder.run("size")
        self.assertEqual(status, 0)
        self.assertIn(f"5 x {contract_c.DESKTOP_DESC_BYTES} B = 80 B unpacked, T0 profile 3 x 8 B = 24 B", output)


class GameContractTests(unittest.TestCase):
    def test_the_game_contract_fits_the_t0_budget(self) -> None:
        contract = ui_contract.read_whole_contract(REPOSITORY / "packages/content/packs/ui/contract.yaml")
        described, _ = ui_contract.described_contract(contract, REPOSITORY / "packages/content/packs/ui/contract.ids")
        report = contract_c.size_report(described)
        print(report)
        self.assertLessEqual(len(contract_c.t0_entries(described)) * contract_c.T0_DESC_BYTES,
                             contract_c.T0_BUDGET_BYTES, report)


if __name__ == "__main__":
    unittest.main()
