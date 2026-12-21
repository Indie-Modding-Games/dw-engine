"""Tests of the limits the CI watches (packages/tooling/ci/arch_limits.py and the shapes it reads)."""

from __future__ import annotations

import contextlib
import io
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))

import arch_limits  # noqa: E402
import cpp_shape  # noqa: E402
import empty_tests  # noqa: E402
import lua_shape  # noqa: E402
import python_shape  # noqa: E402

SOURCE = """#include <vector>
namespace dwe {
int counter = 0;
const int fixed = 1;
class Box {
public:
  int width() const { return width_; }
  void grow(int by);

private:
  int width_ = 0;
};

void Box::grow(int by) {
  static int calls = 0;
  static constexpr int step = 2;
  if (by > 0) {
    for (int i = 0; i < by; ++i) {
      if (i % 2 == 0 && i > 1 || i == 3) {
        while (true) {
          break;
        }
      } else if (i == 1) {
        width_ += step;
      } else {
        width_ = by > 3 ? 1 : 2;
      }
    }
  }
  auto add = [&](int s) { if (s) { width_ += s; } };
  add(by);
}
} // namespace dwe
"""
TESTS = """TEST_CASE("needs the disc") {
  const auto disc = userDisc();
  if (!disc) {
    return;
  }
  CHECK(disc->empty());
}

TEST_CASE("says it skips") {
  if (!ready()) {
    dwe::test_support::skipCase("not ready");
    return;
  }
  CHECK(true);
}

TEST_CASE("returns in a lambda only") {
  const auto run = [] { return; };
  run();
  CHECK(true);
}
"""
PYTHON = """def choose(a, b):
    if a and b or a:
        for x in b:
            if x:
                pass
            elif a:
                with open(x) as h:
                    pass
            else:
                pass
    return 1 if a else 2


class Holder:
    size = 1

    def grow(self):
        return self.size + 1
"""
LUA = """-- function in a comment does not count
local function pick(rows)
  local text = "if for while do end"
  for _, row in ipairs(rows) do
    if row then
      while row.next do
        row = row.next
      end
    end
  end
  return function()
    return text
  end
end
screen.draw = function(document)
  repeat
    document = nil
  until document == nil
end
"""

MODULE_CMAKE = "set(DWE_LAYERS core)\nset(DWE_SDL_OWNER platform)\n"


class ShapeTests(unittest.TestCase):
    def test_a_cpp_function_is_measured_whole_with_its_nesting_and_complexity(self):
        shape = cpp_shape.shape_of(SOURCE)
        grow = next(function for function in shape.functions if function.name == "grow")
        self.assertEqual((grow.line, grow.length, grow.nesting), (14, 19, 4))
        self.assertEqual(grow.cognitive, 20)

    def test_a_class_counts_its_members(self):
        self.assertEqual(cpp_shape.shape_of(SOURCE).classes, [("Box", 5, 3)])

    def test_mutable_globals_and_function_statics_are_found_and_constants_are_not(self):
        self.assertEqual(cpp_shape.shape_of(SOURCE).statics, [3, 15])

    def test_a_literal_table_of_more_than_twenty_rows_is_found(self):
        rows = "".join(f"    {row},\n" for row in range(21))
        shape = cpp_shape.shape_of(f"constexpr int Table[] = {{\n{rows}}};\nconstexpr int Small[] = {{\n  1,\n}};\n")
        self.assertEqual(shape.tables, [(1, 21)])

    def test_python_functions_have_the_same_measures(self):
        shape = python_shape.shape_of(PYTHON)
        choose = shape.functions[0]
        self.assertEqual((choose.name, choose.length, choose.nesting, choose.cognitive), ("choose", 11, 4, 11))
        self.assertEqual(shape.classes, [("Holder", 14, 2)])

    def test_lua_functions_are_measured_by_their_blocks_without_comments_strings_or_inner_functions(self):
        shape = lua_shape.shape_of(LUA)
        found = [(function.name, function.line, function.length, function.nesting) for function in shape.functions]
        self.assertEqual(found, [("pick", 2, 13, 3), ("(anonymous)", 11, 3, 0), ("screen.draw", 15, 5, 1)])

    def test_a_test_that_returns_before_checking_without_skipping_is_empty(self):
        found = empty_tests.empty_tests({"box_tests.cpp": cpp_shape.code_of(TESTS)})
        self.assertEqual(found, ["box_tests.cpp:1"])


class LevelTests(unittest.TestCase):
    def level(self, check: str, value: int, file: str, fresh: set[str]) -> str | None:
        place = arch_limits.Place(check, value, file, file)
        return arch_limits.level_of(place, lambda path: path in fresh or arch_limits.is_strict(path))

    def test_over_the_error_limit_is_an_error_in_new_code_and_a_warning_in_old_code(self):
        self.assertEqual(self.level("function", 81, "packages/game/a.cpp", {"packages/game/a.cpp"}), "error")
        self.assertEqual(self.level("function", 81, "packages/game/a.cpp", set()), "warning")
        self.assertEqual(self.level("function", 41, "packages/game/a.cpp", {"packages/game/a.cpp"}), "warning")
        self.assertIsNone(self.level("function", 40, "packages/game/a.cpp", {"packages/game/a.cpp"}))

    def test_the_strict_folders_are_errors_even_when_old(self):
        self.assertEqual(self.level("file", 501, "packages/features/battle/src/A.cpp", set()), "error")
        self.assertEqual(self.level("nesting", 4, "packages/engine/routing/src/A.cpp", set()), "error")

    def test_the_packs_lua_lengths_are_errors_even_when_old_but_its_nesting_only_warns(self):
        script = "packages/content/packs/game/ui/hud/view.lua"
        self.assertEqual(self.level("file", 501, script, set()), "error")
        self.assertEqual(self.level("function", 81, script, set()), "error")
        self.assertEqual(self.level("nesting", 4, script, set()), "warning")
        self.assertEqual(self.level("nesting", 4, script, {script}), "error")

    def test_some_rules_are_errors_everywhere_and_cognitive_complexity_only_warns(self):
        self.assertEqual(self.level("root", 1, "tools", set()), "error")
        self.assertEqual(self.level("cognitive", 99, "packages/features/a/src/A.cpp", set()), "warning")


class ChangedTests(unittest.TestCase):
    def setUp(self):
        self.folder = tempfile.TemporaryDirectory()
        self.root = Path(self.folder.name)
        self.write("packages/tooling/cmake/DweModule.cmake", MODULE_CMAKE)
        self.write("packages/game/box/src/box.cpp", SOURCE)
        (self.root / "apps").mkdir()
        self.git("init", "-q")
        self.git("add", "-A")
        self.git("-c", "user.name=t", "-c", "user.email=t@t", "commit", "-q", "-m", "base")

    def tearDown(self):
        self.folder.cleanup()

    def write(self, path: str, text: str) -> None:
        (self.root / path).parent.mkdir(parents=True, exist_ok=True)
        (self.root / path).write_text(text, encoding="utf-8")

    def git(self, *args: str) -> None:
        subprocess.run(["git", "-C", str(self.root), *args], check=True)

    def run_changed(self, since: str | None) -> tuple[int, str]:
        output = io.StringIO()
        with contextlib.redirect_stdout(output):
            status = arch_limits.changed(self.root, since)
        return status, output.getvalue()

    def test_old_code_passes_and_the_same_code_in_a_new_file_fails(self):
        self.assertEqual(self.run_changed("HEAD")[0], 0)
        self.write("packages/game/box/src/Crate.cpp", SOURCE)
        status, output = self.run_changed("HEAD")
        self.assertEqual(status, 1)
        self.assertIn("error: packages/game/box/src/Crate.cpp:3: mutable globals and statics outside platform", output)
        self.assertIn("error: packages/game/box/src/Crate.cpp:14 grow: deepest nesting in a function 4", output)
        self.assertIn("warning: packages/game/box/src/Crate.cpp:14 grow: cognitive complexity of a function 20", output)

    def test_an_old_file_that_the_change_edits_is_held_to_the_limits(self):
        self.write("packages/game/box/src/box.cpp", SOURCE + "\nint added() { return 2; }\n")
        status, output = self.run_changed("HEAD")
        self.assertEqual(status, 1)
        self.assertIn("error: packages/game/box/src/box.cpp:3: mutable globals and statics outside platform", output)
        self.assertNotIn("PascalCase", output)

    def test_a_folder_that_only_moves_keeps_its_old_code(self):
        self.git("mv", "packages/game/box", "packages/game/crate")
        self.assertEqual(self.run_changed("HEAD")[0], 0)

    def test_a_staged_new_file_not_in_pascal_case_fails(self):
        self.write("packages/game/box/src/loose_name.cpp", "int loose() { return 1; }\n")
        self.git("add", "-A")
        status, output = self.run_changed(None)
        self.assertEqual(status, 1)
        self.assertIn("error: packages/game/box/src/loose_name.cpp: new or moved C++ files not in PascalCase", output)

    def test_a_new_c_header_keeps_its_c_name_and_a_cpp_one_does_not(self):
        c_header = '#ifdef __cplusplus\nextern "C" {\n#endif\nint dwe_box(void);\n#ifdef __cplusplus\n}\n#endif\n'
        self.write("packages/game/box/src/dwe_box.h", c_header)
        self.write("packages/game/box/src/loose_box.h", "int looseBox();\n")
        self.git("add", "-A")
        status, output = self.run_changed(None)
        self.assertEqual(status, 1)
        self.assertNotIn("dwe_box.h", output)
        self.assertIn("error: packages/game/box/src/loose_box.h: new or moved C++ files not in PascalCase", output)

    def test_generated_files_are_left_out(self):
        self.write("packages/game/box/src/Generated.cpp", "// Generated by dwx; do not edit.\n" + SOURCE)
        self.assertEqual(self.run_changed("HEAD")[0], 0)


if __name__ == "__main__":
    unittest.main()
