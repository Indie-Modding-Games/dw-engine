"""Tests of the limits the CI watches (packages/tooling/ci/arch_limits.py)."""

from __future__ import annotations

import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))

import arch_limits  # noqa: E402

SOURCE = """namespace dwe {
class Box {
public:
  int width() const { return width_; }
  void grow(int by);

private:
  int width_ = 0;
};

void Box::grow(int by) {
  auto add = [&](int step) { width_ += step; };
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


class ArchLimitsTests(unittest.TestCase):
    def setUp(self):
        self.folder = tempfile.TemporaryDirectory()
        root = Path(self.folder.name)
        for path, text in {"packages/box/src/box.cpp": SOURCE, "packages/box/tests/box_tests.cpp": TESTS,
                           "packages/tooling/cmake/DweModule.cmake": "set(DWE_LAYERS core)\nset(DWE_SDL_OWNER platform)\n"
                           }.items():
            (root / path).parent.mkdir(parents=True, exist_ok=True)
            (root / path).write_text(text, encoding="utf-8")
        subprocess.run(["git", "-C", str(root), "init", "-q"], check=True)
        self.sources = arch_limits.Sources(root)

    def tearDown(self):
        self.folder.cleanup()

    def test_functions_are_measured_whole_and_lambdas_belong_to_them(self):
        lengths = {place.split(" ")[-1]: lines for lines, place in arch_limits.longest_functions(self.sources)
                   if place.startswith("packages/box/src")}
        self.assertEqual(lengths, {"width": 1, "grow": 4})

    def test_a_class_counts_its_members(self):
        (members,) = [count for count, place in arch_limits.class_members(self.sources) if place.endswith("Box")]
        self.assertEqual(members, 3)

    def test_a_test_that_returns_before_checking_without_skipping_is_empty(self):
        empty = arch_limits.empty_tests(self.sources)
        self.assertEqual(empty, [(1, "packages/box/tests/box_tests.cpp:1")])


if __name__ == "__main__":
    unittest.main()
