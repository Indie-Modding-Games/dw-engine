"""Tests of the packages, their dependencies and what a change affects (packages/tooling/packages.py)."""

from __future__ import annotations

import sys
import tempfile
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))

import packages  # noqa: E402

REPOSITORY = Path(__file__).resolve().parents[3]
TREE = {
    "packages/engine/core/CMakeLists.txt": "dwe_add_module(core\n    LAYER core\n    SOURCES src/a.cpp)\n",
    "packages/engine/assets/CMakeLists.txt": "dwe_add_module(assets LAYER systems SOURCES src/a.cpp DEPS core)\n",
    "packages/game/field/CMakeLists.txt": "dwe_add_module(field\n    LAYER game\n    DEPS assets\n"
                                          "    PRIVATE_LIBS yaml-cpp::yaml-cpp)\n",
    "packages/session/CMakeLists.txt": "dwe_add_module(session LAYER apps DEPS field)\n"
                                       "target_include_directories(x PRIVATE\n"
                                       "    ${PROJECT_SOURCE_DIR}/packages/engine/core/tests)\n"
                                       "target_link_libraries(dwe_session_tests PRIVATE dwe_test_packs)\n",
    "packages/engine/ui/CMakeLists.txt": "dwe_add_module(ui LAYER engine DEPS assets)\n"
                                         "target_compile_definitions(dwe_ui_tests PRIVATE\n"
                                         "    DWE_GAME_PACK=\"${PROJECT_SOURCE_DIR}/packages/content/packs/game\")\n",
    "packages/engine/ui_rmlui/CMakeLists.txt": "dwe_add_module(ui_rmlui LAYER engine DEPS ui)\n"
                                               "target_compile_definitions(dwe_ui_rmlui_tests PRIVATE\n"
                                               "    DWE_GAME_PACK=\"${PROJECT_SOURCE_DIR}/packages/content/packs/game\")\n",
    "apps/game/CMakeLists.txt": "dwe_add_app_core(game_core LAYER apps SOURCES src/a.cpp DEPS session)\n"
                                "dwe_add_app(game LAYER apps SOURCES src/main.cpp CORE game_core)\n"
                                "target_link_libraries(dwe_game_tests PRIVATE dwe::game_core dwe::assets)\n",
    "packages/CMakeLists.txt": "add_subdirectory(engine)\n",
    "vendors/cgltf/CMakeLists.txt": "add_library(dwe_cgltf STATIC cgltf.cpp)\n",
    "apps/tool/package.json": "{}\n",
}


class PackageTests(unittest.TestCase):
    def setUp(self):
        self.folder = tempfile.TemporaryDirectory()
        root = Path(self.folder.name)
        for path, text in TREE.items():
            (root / path).parent.mkdir(parents=True, exist_ok=True)
            (root / path).write_text(text, encoding="utf-8")
        self.packages = packages.find_packages(root)

    def tearDown(self):
        self.folder.cleanup()

    def test_a_package_is_a_folder_that_declares_a_module_or_a_program(self):
        self.assertEqual(sorted(self.packages), ["assets", "core", "field", "game", "repo", "session", "tool",
                                                "ui", "ui_rmlui"])
        self.assertEqual(self.packages["field"].folder, "packages/game/field")
        self.assertFalse(self.packages["tool"].cmake)

    def test_a_feature_package_takes_a_suffix_to_differ_from_its_game_module(self):
        self.assertEqual(packages.package_name("packages/features/battle"), "battle_feature")
        self.assertEqual(packages.package_name("packages/game/battle"), "battle")

    def test_a_package_nested_in_another_owns_its_own_files(self):
        by_folder = {"packages/engine/platform": "platform", "packages/engine/platform/process_log": "process_log"}
        self.assertEqual(packages.owner_of("packages/engine/platform/process_log/src/a.cpp", by_folder), "process_log")
        self.assertEqual(packages.owner_of("packages/engine/platform/src/a.cpp", by_folder), "platform")
        self.assertIsNone(packages.owner_of("packages/engine/core/src/a.cpp", by_folder))

    def test_the_layer_is_the_one_its_first_declaration_names(self):
        self.assertEqual(self.packages["field"].layer, "game")
        self.assertEqual(self.packages["core"].layer, "core")
        self.assertEqual(self.packages["tool"].layer, "")

    def test_the_dependencies_are_the_modules_and_folders_its_build_file_names(self):
        self.assertEqual(self.packages["field"].deps, {"assets"})
        self.assertEqual(self.packages["session"].deps, {"field", "core"})
        self.assertEqual(self.packages["game"].deps, {"session", "assets"})

    def test_specs_name_a_package_its_dependencies_its_dependents_or_a_folder(self):
        self.assertEqual(packages.select(self.packages, ["field"]), {"field"})
        self.assertEqual(packages.select(self.packages, ["field..."]), {"field", "assets", "core"})
        self.assertEqual(packages.select(self.packages, ["...field"]), {"field", "session", "game"})
        self.assertEqual(packages.select(self.packages, ["packages/engine/*"]), {"core", "assets", "ui", "ui_rmlui"})
        with self.assertRaises(SystemExit):
            packages.select(self.packages, ["physics"])

    def test_the_inputs_are_the_folders_of_the_packages_and_the_global_inputs(self):
        inputs = packages.inputs_of(self.packages, packages.select(self.packages, ["field...", "tool"]))
        self.assertIn("packages/game/field", inputs)
        self.assertIn("packages/engine/core", inputs)
        self.assertIn("apps/tool", inputs)
        self.assertIn("packages/tooling/cmake", inputs)
        self.assertNotIn("packages/session", inputs)

    def test_a_change_affects_its_package_and_every_dependent(self):
        self.assertEqual(packages.affected_by(self.packages, ["packages/engine/assets/src/a.cpp"]),
                         {"assets", "field", "session", "game", "ui", "ui_rmlui"})
        self.assertEqual(packages.affected_by(self.packages, ["apps/tool/ui/app.js"]), {"tool"})
        self.assertEqual(packages.affected_by(self.packages, ["packages/tooling/dev.sh"]), {"repo"})

    def test_documentation_affects_nothing_and_the_build_affects_everything(self):
        self.assertEqual(packages.affected_by(self.packages, ["apps/docs/index.md", "packages/session/README.md"]), set())

    def test_a_change_only_to_tests_affects_no_code(self):
        test_change = ["packages/game/field/tests/a_tests.cpp"]
        self.assertEqual(packages.affected_by(self.packages, test_change), {"field", "session", "game"})
        self.assertEqual(packages.affected_by(self.packages, test_change, "code"), set())
        self.assertEqual(packages.affected_by(self.packages, ["packages/testing/main.cpp"]), set(self.packages))
        self.assertEqual(packages.affected_by(self.packages, ["packages/testing/main.cpp"], "code"), set())
        self.assertEqual(packages.affected_by(self.packages, ["packages/game/field/src/a.cpp"], "code"),
                         {"field", "session", "game"})
        self.assertEqual(packages.affected_by(self.packages, ["packages/tooling/cmake/DweModule.cmake"]), set(self.packages))
        self.assertEqual(packages.affected_by(self.packages, ["packages/CMakeLists.txt"]), set(self.packages))
        self.assertEqual(packages.affected_by(self.packages, ["vendors/cgltf/cgltf.cpp"]), set(self.packages))


    def test_the_packs_affect_the_packages_whose_tests_read_them_and_not_their_dependents(self):
        story = ["packages/content/packs/game/story/patches/a.lua"]
        self.assertEqual(packages.affected_by(self.packages, story), {"session", "ui", "ui_rmlui"})
        self.assertEqual(packages.affected_by(self.packages, story, "code"), set())
        self.assertEqual(packages.affected_by(self.packages, ["packages/content/ui_original/pack.yaml"]),
                         {"session", "ui", "ui_rmlui"})
        self.assertIn("packages/content/packs", packages.inputs_of(self.packages, {"ui"}))
        self.assertNotIn("packages/content/packs", packages.inputs_of(self.packages, {"field"}))

    def test_the_packs_compile_nothing(self):
        self.assertEqual(packages.affected_by(self.packages, ["packages/content/packs/game/a.yaml",
                                                              "packages/ui_classic"], "compiled"), set())
        self.assertIn("field", packages.affected_by(self.packages, ["packages/game/field/tests/a.cpp"], "compiled"))

    def test_the_ui_tests_run_whole_only_when_the_screens_can_change(self):
        for screens in (["packages/content/packs/game/ui/hud/view.lua"], ["packages/content/packs/game/text/a.yaml"],
                        ["packages/content/packs/ui/pack.yaml"], ["packages/content/packs/es-translation/text/a.yaml"],
                        ["packages/content/ui_original/texture/a.png"], ["packages/engine/core/src/a.cpp"],
                        ["packages/engine/ui/src/a.cpp"], ["packages/engine/ui_rmlui/src/a.cpp"], ["CMakeLists.txt"]):
            self.assertEqual(packages.ui_tests(self.packages, screens), "full", screens)
        for other in (["packages/content/packs/game/story/patches/a.lua"], ["packages/game/field/src/a.cpp"],
                      ["packages/session/src/a.cpp"], ["apps/docs/index.md"]):
            self.assertEqual(packages.ui_tests(self.packages, other), "smoke", other)


class RepositoryTests(unittest.TestCase):
    def test_the_engine_uses_only_the_engine_and_no_package_uses_an_app(self):
        found = packages.find_packages(REPOSITORY)
        for name, package in found.items():
            for dep in package.deps:
                folder = found[dep].folder
                if package.folder.startswith("packages/engine/"):
                    self.assertTrue(folder.startswith("packages/engine/"), f"{name} uses {dep}")
                if package.folder.startswith("packages/"):
                    self.assertFalse(folder.startswith("apps/"), f"{name} uses {dep}")


if __name__ == "__main__":
    unittest.main()
