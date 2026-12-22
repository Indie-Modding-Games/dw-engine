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
import contract_results  # noqa: E402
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
    signature: "(): table?"
    fields: [x:real, y:real, resting:bool,
      perch?.name:key, perch?.kind:field, seeds*4.count:int, marks*0-3:any]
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
SHOWN = """screens:
  - name: nest
    summary: "Where it sleeps."
    uses: [bird]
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


class ScreenTests(unittest.TestCase):
    def setUp(self) -> None:
        self.folder = Folder()
        self.addCleanup(self.folder.temporary.cleanup)

    def show(self, text: str) -> None:
        self.folder.index.write_text(INDEX + text, encoding="utf-8")

    def test_a_shown_screen_goes_after_the_locked_ones_and_keeps_its_index(self) -> None:
        self.folder.run("ids")
        self.show(SHOWN)
        self.assertEqual(self.folder.run("ids", "--check")[0], 1)
        self.assertEqual(self.folder.run("ids")[0], 0)
        self.assertEqual(contract_ids.read_screens(self.folder.lock), ["bird", "nest"])
        (self.folder.root / "contract" / "perch.yaml").write_text(SECOND, encoding="utf-8")
        self.show("  - contract/perch.yaml\n" + SHOWN)
        self.assertEqual(self.folder.run("ids")[0], 0)
        self.assertEqual(contract_ids.read_screens(self.folder.lock), ["bird", "nest", "perch"])
        out = self.folder.root / "out"
        self.assertEqual(self.folder.run("cpp", "--out", str(out))[0], 0)
        self.assertIn("  DWE_UI_SCREEN_NEST = 1,\n", (out / "dwe_ui_contract.h").read_text(encoding="utf-8"))

    def test_a_lock_from_before_the_screens_had_lines_keeps_their_order(self) -> None:
        old = "1\tperch\tSetting\ta\n2\tbird\tSetting\ta\n3\tperch\tSetting\tb\n"
        self.assertEqual(contract_ids.parse_screens(old, "old"), ["perch", "bird"])
        self.assertEqual(contract_ids.moved_screens(["perch", "bird"], ["perch", "nest", "bird"]), ["screen\t1\tbird"])

    def test_a_shown_screen_that_does_not_read_fails(self) -> None:
        for wrong in (SHOWN.replace("nest", "bird"), SHOWN.replace("[bird]", "[fish]"),
                      SHOWN.replace("    uses: [bird]\n", "")):
            self.show(wrong)
            with self.subTest(wrong=wrong):
                self.assertEqual(self.folder.run("ids")[0], 1)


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


class ResultTests(unittest.TestCase):
    def setUp(self) -> None:
        self.folder = Folder()
        self.addCleanup(self.folder.temporary.cleanup)

    def refused(self, old: str, new: str) -> str:
        self.folder.write_screen(SCREEN.replace(old, new))
        code, errors = self.folder.run("ids")
        self.assertEqual(code, 1)
        return errors

    def test_a_query_that_gives_a_table_says_its_fields(self) -> None:
        self.assertIn("says its fields", self.refused("""    fields: [x:real, y:real, resting:bool,
      perch?.name:key, perch?.kind:field, seeds*4.count:int, marks*0-3:any]
""", ""))
        self.assertIn("fields are for", self.refused('    summary: "How fast."',
                                                     '    fields: [x:real]\n    summary: "How fast."'))

    def test_fields_that_do_not_read_fail(self) -> None:
        self.assertIn("lacks its type", self.refused("x:real", "x"))
        self.assertIn("types are", self.refused("x:real", "x:words"))
        self.assertIn("is a lowercase name", self.refused("x:real", "X:real"))
        self.assertIn("in two ways", self.refused("perch?.kind", "perch.kind"))
        self.assertIn("set twice", self.refused("y:real", "x:real"))
        self.assertIn("is a lowercase name", self.refused("seeds*4", "seeds*many"))
        self.assertIn("at most 3 lists", self.refused("seeds*4.count:int", "seeds*4.pods*2.rows*2.marks*2:int"))

    def test_the_events_share_one_set_of_fields(self) -> None:
        event = contract_results.EVENT
        row = contract_results.Result((contract_results.Field("x", "INT"),))
        heads, placed = contract_results.flattened([(3, event), (5, row), (9, event)])
        self.assertEqual([first for _, _, first in heads], [0, 3, 0])
        self.assertEqual([found.name for found, _ in placed], ["version", "name", "value", "x"])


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

    def test_the_results_are_tables_of_fields_next_to_each_other(self) -> None:
        descriptors = self.generate("results")["UiContractDescriptors.cpp"]
        self.assertIn("{4, 0, 0, 6, 1, {0, 0, 0}},", descriptors)
        self.assertIn('{"x", DWE_UI_V_F64, 0, 0, 0, 0, 0, 0, 0},', descriptors)
        self.assertIn('{"perch", DWE_UI_V_TABLE, 1, 0, 0, 0, 6, 2, 0},', descriptors)
        self.assertIn('{"kind", DWE_UI_V_ENUM, 0, 2, 0, 0, 0, 0, 0},', descriptors)
        self.assertIn('{"seeds", DWE_UI_V_TABLE, 2, 0, 0, 4, 8, 1, 0},', descriptors)
        self.assertIn('{"marks", DWE_UI_V_ANY, 6, 0, 0, 4, 0, 0, 0},', descriptors)

    def test_the_hash_follows_the_results(self) -> None:
        first = self.generate("first")["dwe_ui_contract.h"]
        self.folder.write_screen(SCREEN.replace("resting:bool", "resting:int"))
        self.assertNotEqual(self.generate("second")["dwe_ui_contract.h"], first)

    def test_typescript_declares_values_ids_and_the_hash(self) -> None:
        out = self.folder.root / "ui_api.d.ts"
        self.assertEqual(self.folder.run("ts", "--out", str(out))[0], 0)
        text = out.read_text(encoding="utf-8")
        self.assertIn('  "bird.row.<n>.<id>": "label" | "value";\n', text)
        self.assertIn('  "bird/Setting/bird.speed": 1;\n', text)
        self.assertIn('  "perch": 1;\n', text)
        self.assertEqual(text.count('"bird.speed": '), 1)
        self.assertEqual(self.folder.run("ts", "--out", str(out), "--check")[0], 0)

    def test_a_result_that_repeats_another_extends_it(self) -> None:
        shared = "a:int, b:int, c:int, d:int, e:int, f:int, g:int, h:text"
        flock = SCREEN[SCREEN.index("  - kind: Query"):].replace("bird.where", "bird.flock")
        start, end = flock.index("    fields:"), flock.index("    summary:")
        near = "".join(f"{flock[:start]}    fields: [{fields}]\n{flock[end:]}".replace("bird.flock", name)
                       for name, fields in (("bird.flock", shared), ("bird.leader", shared + ", rank:int")))
        self.folder.write_screen(SCREEN + near)
        self.assertEqual(self.folder.run("ids")[0], 0)
        out = self.folder.root / "ui_api.d.ts"
        self.assertEqual(self.folder.run("ts", "--out", str(out))[0], 0)
        self.assertIn("export interface BirdLeader extends BirdFlock {\n  rank: number;\n}\n",
                      out.read_text(encoding="utf-8"))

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
