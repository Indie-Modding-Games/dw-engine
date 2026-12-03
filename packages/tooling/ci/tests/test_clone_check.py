"""Tests of the duplicate code check (packages/tooling/ci/clone_check.py)."""

from __future__ import annotations

import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))

import clone_check  # noqa: E402

BODY = "\n".join(f"  total += values[{index}] * weights[{index}];" for index in range(8))
COPIED = f"int score(const int* values, const int* weights) {{\n  int total = 0;\n{BODY}\n  return total;\n}}\n"


class CloneCheckTests(unittest.TestCase):
    def setUp(self):
        self.folder = tempfile.TemporaryDirectory()
        self.root = Path(self.folder.name)
        self.git("init", "-q")
        self.write("packages/a/src/a.cpp", "// first\n" + COPIED)
        self.write("packages/b/src/b.cpp", "int other() { return 1; }\n")
        self.git("add", ".")
        self.git("-c", "user.name=t", "-c", "user.email=t@t", "commit", "-qm", "base")

    def tearDown(self):
        self.folder.cleanup()

    def git(self, *args: str) -> None:
        subprocess.run(["git", "-C", str(self.root), *args], check=True)

    def write(self, path: str, text: str) -> None:
        (self.root / path).parent.mkdir(parents=True, exist_ok=True)
        (self.root / path).write_text(text, encoding="utf-8")

    def clones(self) -> list[clone_check.Clone]:
        return clone_check.find_clones(self.root, clone_check.list_sources(self.root))

    def test_a_copied_function_is_one_clone_whatever_its_comments(self):
        self.write("packages/b/src/b.cpp", "/* copied */\n" + COPIED)
        (clone,) = self.clones()
        self.assertGreaterEqual(clone.tokens, clone_check.MIN_TOKENS)
        self.assertEqual({place.file for place in clone.places}, {"packages/a/src/a.cpp", "packages/b/src/b.cpp"})

    def test_short_repeats_are_not_clones(self):
        self.write("packages/b/src/b.cpp", "int score() { int total = 0; return total; }\n")
        self.assertEqual(self.clones(), [])

    def test_a_clone_on_lines_the_change_adds_is_new(self):
        self.write("packages/b/src/b.cpp", "int other() { return 1; }\n" + COPIED)
        (clone,) = self.clones()
        self.assertTrue(clone_check.is_new(clone, clone_check.added_lines(self.root, "HEAD")))
        self.git("add", ".")
        self.git("-c", "user.name=t", "-c", "user.email=t@t", "commit", "-qm", "copy")
        self.assertFalse(clone_check.is_new(clone, clone_check.added_lines(self.root, "HEAD")))

    def test_a_clone_after_blank_lines_and_includes_keeps_its_line_numbers(self):
        self.write("packages/b/src/b.cpp", "\n\n#include <vector>\n\n#include <string>\n" + COPIED)
        (clone,) = self.clones()
        place = next(place for place in clone.places if place.file == "packages/b/src/b.cpp")
        self.assertEqual(place.first_line, 6)

    def test_a_change_to_a_comment_alone_does_not_make_an_old_clone_new(self):
        self.write("packages/b/src/b.cpp", "int other() { return 1; }\n" + COPIED)
        self.git("add", ".")
        self.git("-c", "user.name=t", "-c", "user.email=t@t", "commit", "-qm", "copy")
        self.write("packages/a/src/a.cpp", "// first, renamed\n" + COPIED.replace("{\n", "{  // the sum\n", 1))
        (clone,) = self.clones()
        added = clone_check.added_lines(self.root, "HEAD")
        self.assertEqual(added["packages/a/src/a.cpp"], {2})
        self.assertTrue(clone_check.is_new(clone, added))
        self.write("packages/a/src/a.cpp", "// first, renamed\n" + COPIED)
        self.assertFalse(clone_check.is_new(clone, clone_check.added_lines(self.root, "HEAD")))


if __name__ == "__main__":
    unittest.main()
