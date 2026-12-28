"""Tests of the folder and name rules (packages/tooling/ci/layout_rules.py) and of which files are new or moved
(packages/tooling/ci/changed_files.py)."""

from __future__ import annotations

import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))

import changed_files  # noqa: E402
import layout_rules  # noqa: E402

README = """# fishing

Catches fish at the river: the rod, the line and the bite.

## Public files

- `FishingFeature.hpp`: builds the feature
- `FishingPorts.hpp`: what it needs from the field

## Diagram

```mermaid
graph LR
  FishingFeature --> casting
```
"""
TREE = {
    "packages/features/fishing/CMakeLists.txt": "dwe_add_module(fishing_feature LAYER features DEPS session)\n",
    "packages/features/fishing/README.md": README,
    "packages/features/fishing/src/FishingFeature.hpp": "#pragma once\n",
    "packages/features/fishing/src/FishingPorts.hpp": "#pragma once\n",
    "packages/features/fishing/src/casting/CastLine.hpp": "#pragma once\n",
    "packages/features/curling/CMakeLists.txt": "dwe_add_module(curling_feature LAYER features DEPS session)\n",
    "packages/features/curling/src/FishingPorts.hpp": "#pragma once\n",
    "packages/session/CMakeLists.txt": "dwe_add_module(session LAYER session DEPS core)\n",
    "packages/session/include/dwe/session/session.hpp": "#pragma once\n",
    "packages/engine/core/CMakeLists.txt": "dwe_add_module(core LAYER core DEPS session)\n",
}


class LayoutTests(unittest.TestCase):
    def setUp(self):
        self.folder = tempfile.TemporaryDirectory()
        self.root = Path(self.folder.name)
        for path, text in TREE.items():
            (self.root / path).parent.mkdir(parents=True, exist_ok=True)
            (self.root / path).write_text(text, encoding="utf-8")
        (self.root / "apps").mkdir()
        self.packages = layout_rules.package_map.find_packages(self.root)

    def tearDown(self):
        self.folder.cleanup()

    def test_only_three_folders_and_the_configuration_go_at_the_root(self):
        found = layout_rules.root_findings(["apps", "packages", "vendors", ".github", "CMakeLists.txt", "tools"])
        self.assertEqual([finding.path for finding in found], ["tools"])

    def test_include_dwe_and_a_src_inside_src_break_the_flat_layout(self):
        files = ["packages/session/include/dwe/session/session.hpp", "packages/features/fishing/src/a/src/B.cpp",
                 "packages/features/fishing/src/casting/CastLine.hpp"]
        found = layout_rules.nested_findings(files, self.packages)
        self.assertEqual([(finding.check, finding.path) for finding in found],
                         [("include-dwe", files[0]), ("nested-src", files[1])])

    def test_names_that_do_not_say_what_a_file_is_are_banned(self):
        found = layout_rules.banned_findings(["a/vulkan_util.cpp", "a/TextureManager.hpp", "a/Utilization.cpp"])
        self.assertEqual([finding.path for finding in found], ["a/vulkan_util.cpp", "a/TextureManager.hpp"])

    def test_a_flat_package_exports_the_pascal_case_headers_at_the_root_of_its_src(self):
        fishing = self.packages["fishing_feature"]
        self.assertEqual(layout_rules.public_headers(self.root, fishing), ["FishingFeature.hpp", "FishingPorts.hpp"])
        self.assertEqual(layout_rules.public_headers(self.root, self.packages["session"]), ["dwe/session/session.hpp"])

    def test_two_flat_packages_may_not_export_the_same_header_name(self):
        found = layout_rules.duplicate_findings(self.root, self.packages)
        self.assertEqual([(finding.check, finding.detail) for finding in found], [
            ("duplicate-flat-header",
             "FishingPorts.hpp is public in packages/features/curling, packages/features/fishing")])

    def test_a_readme_of_the_fixed_form_lists_exactly_the_public_headers(self):
        self.assertEqual(layout_rules.readme_problems(README, ["FishingFeature.hpp", "FishingPorts.hpp"]), [])
        self.assertEqual(layout_rules.readme_problems(README, ["FishingFeature.hpp"]),
                         ["its Public files are not the public headers"])
        self.assertEqual(layout_rules.readme_problems("# free\n\nSome text.\n", []),
                         ["no Public files section", "no Diagram section with a diagram"])

    def test_packages_that_depend_on_each_other_in_a_circle_are_found(self):
        found = layout_rules.cycle_findings(self.packages)
        self.assertEqual([finding.detail for finding in found], ["depend on each other: core, session"])

    def test_the_dwx_only_build_adds_each_module_after_its_dependencies(self):
        (self.root / "CMakeLists.txt").write_text(
            "if(DWE_DWX_ONLY)\n    add_subdirectory(vendors)\n    add_subdirectory(packages/session)\n"
            "    add_subdirectory(packages/engine/core)\nelse()\n    add_subdirectory(packages)\nendif()\n",
            encoding="utf-8")
        self.assertEqual([finding.detail for finding in layout_rules.dwx_only_findings(self.root)],
                         ["packages/session needs core added before it"])

    def test_the_dwx_only_build_adds_the_extractor_by_its_folder_variable(self):
        (self.root / "packages/extractor/dwx").mkdir(parents=True)
        (self.root / "packages/extractor/dwx/CMakeLists.txt").write_text(
            "dwe_add_app(dwx LAYER apps SOURCES a.cpp DEPS core)\n", encoding="utf-8")
        (self.root / "CMakeLists.txt").write_text(
            "if(DWE_DWX_ONLY)\n    add_subdirectory(${DWE_EXTRACTOR_DIR}/dwx ${PROJECT_BINARY_DIR}/apps/dwx)\n"
            "else()\nendif()\n", encoding="utf-8")
        self.assertEqual([finding.detail for finding in layout_rules.dwx_only_findings(self.root)],
                         ["packages/extractor/dwx needs core added before it"])

    def test_a_take_call_in_a_feature_that_includes_another_feature_crosses_features(self):
        owners = layout_rules.flat_header_owners(self.root, self.packages)
        texts = {"packages/features/curling/src/Ice.cpp": "#include <FishingFeature.hpp>\nvoid f(){ s.takeBites(); }\n",
                 "apps/game/src/game.cpp": "void g(){ s.takeBites(); s->takeFish(); }\n"}
        found = layout_rules.take_findings(texts, owners)
        self.assertEqual([(finding.check, finding.detail) for finding in found],
                         [("take-crossing", "1 take*() calls"), ("take", "2 take*() calls")])


class ChangedFilesTests(unittest.TestCase):
    def setUp(self):
        self.folder = tempfile.TemporaryDirectory()
        self.root = Path(self.folder.name)
        self.write("old/box.cpp")
        self.write("old/crate.cpp")
        self.git("init", "-q")
        self.git("add", "-A")
        self.git("-c", "user.name=t", "-c", "user.email=t@t", "commit", "-q", "-m", "base")

    def tearDown(self):
        self.folder.cleanup()

    def write(self, path: str) -> None:
        (self.root / path).parent.mkdir(parents=True, exist_ok=True)
        (self.root / path).write_text(path, encoding="utf-8")

    def git(self, *args: str) -> None:
        subprocess.run(["git", "-C", str(self.root), *args], check=True)

    def test_a_new_file_and_a_renamed_one_are_new_and_a_relocated_one_is_not(self):
        (self.root / "packages").mkdir()
        self.git("mv", "old/box.cpp", "packages/box.cpp")
        self.git("mv", "old/crate.cpp", "packages/Crate.cpp")
        self.write("packages/Lid.cpp")
        self.assertEqual(changed_files.new_or_moved(self.root, "HEAD"), {"packages/Crate.cpp", "packages/Lid.cpp"})

    def test_staged_only_sees_the_index(self):
        self.write("packages/Lid.cpp")
        self.assertEqual(changed_files.new_or_moved(self.root), set())
        self.git("add", "packages/Lid.cpp")
        self.assertEqual(changed_files.new_or_moved(self.root), {"packages/Lid.cpp"})


if __name__ == "__main__":
    unittest.main()
