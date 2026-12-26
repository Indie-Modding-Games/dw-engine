"""Tests of the module lint (packages/tooling/ci/module_lint.py): each rule fails a made-up include with its advice."""

from __future__ import annotations

import contextlib
import io
import sys
import tempfile
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))

import module_lint  # noqa: E402
import yaml  # noqa: E402

REPOSITORY = Path(__file__).resolve().parents[4]

MODULE_CMAKE = """set(DWE_LAYERS core base systems services game session presentation features apps)
set(DWE_LAYER_FORBIDS_game rhi platform modules)
set(DWE_LAYER_INSTEAD_game "declare a port in the game module")
set(DWE_SDL_OWNER platform)
"""
TREE = {
    "packages/tooling/cmake/DweModule.cmake": MODULE_CMAKE,
    "packages/engine/core/CMakeLists.txt": "dwe_add_module(core LAYER core SOURCES src/a.cpp)\n",
    "packages/engine/core/include/dwe/core/log.hpp": "#pragma once\n",
    "packages/engine/platform/CMakeLists.txt": "dwe_add_module(platform LAYER base DEPS core)\n",
    "packages/engine/platform/include/dwe/platform/window.hpp": "#pragma once\n",
    "packages/engine/platform/src/window.cpp": "#include <SDL3/SDL.h>\n",
    "packages/game/field/CMakeLists.txt": "dwe_add_module(field LAYER game DEPS core)\n",
    "packages/game/field/include/dwe/game/field/field.hpp": "#pragma once\n",
    "packages/game/field/src/field_scene.hpp": "#pragma once\n",
    "packages/game/field/tests/fixture.hpp": "#pragma once\n",
    "packages/game/battle/CMakeLists.txt": "dwe_add_module(battle LAYER game DEPS core)\n",
    "packages/session/CMakeLists.txt": "dwe_add_module(session LAYER session DEPS field battle)\n",
    "packages/session/include/dwe/session/session.hpp": "#pragma once\n",
    "packages/features/battle/CMakeLists.txt": "dwe_add_module(battle_feature LAYER features DEPS session)\n",
    "packages/features/battle/include/dwe/features/battle/BattlePorts.hpp": "#pragma once\n",
    "packages/features/battle/src/BattleService.hpp": "#pragma once\n",
    "packages/features/field/CMakeLists.txt": "dwe_add_module(field_feature LAYER features DEPS session)\n",
    "packages/features/fishing/CMakeLists.txt": "dwe_add_module(fishing_feature LAYER features DEPS session)\n",
    "packages/features/fishing/src/FishingFeature.hpp": "#pragma once\n",
    "packages/features/fishing/src/casting/CastLine.hpp": "#pragma once\n",
    "packages/features/fishing/src/testing/FakeRod.hpp": "#pragma once\n",
    "packages/engine/script/CMakeLists.txt": "dwe_add_module(script LAYER services DEPS core)\n",
    "packages/engine/script/src/ScriptVm.hpp": "#pragma once\n",
    "packages/engine/ui/CMakeLists.txt": "dwe_add_module(ui LAYER services DEPS core script)\n",
    "packages/engine/ui/src/Ui.hpp": "#pragma once\n",
    "packages/engine/ui/src/UiHostFiles.hpp": "#pragma once\n#include <AssetId.hpp>\n",
    "packages/engine/ui/src/UiPrompts.hpp": "#pragma once\n",
    "packages/engine/ui_rmlui/CMakeLists.txt": "dwe_add_module(ui_rmlui LAYER services DEPS core ui script)\n",
    "packages/engine/assets/CMakeLists.txt": "dwe_add_module(assets LAYER systems DEPS core)\n",
    "packages/engine/assets/src/AssetId.hpp": "#pragma once\n",
    "packages/engine/assets/src/VirtualFileSystem.hpp": "#pragma once\n",
    "packages/ui_backend/CMakeLists.txt": "dwe_add_module(ui_backend LAYER services)\n",
    "packages/ui_backend/include/dwe_ui_backend.h": "#pragma once\n",
    "packages/tooling/ci/ui_classify.yaml": """host_values: [packages/engine/assets/src/AssetId.hpp]
abi: [packages/ui_backend/include/dwe_ui_backend.h]
files:
  - {path: ui/src/Ui.hpp, class: A, backend_facing: true}
  - {path: ui/src/UiHostFiles.hpp, class: A, backend_facing: true}
  - {path: ui/src/UiPrompts.hpp, class: A}
""",
    "apps/game/CMakeLists.txt": "dwe_add_app(game LAYER apps SOURCES src/main.cpp DEPS session)\n",
    "apps/game/src/main.cpp": "#include <dwe/session/session.hpp>\n",
}
DOC = "https://docs.project-folder.com/architecture/modules"


class TreeTestCase(unittest.TestCase):
    """A made-up repository in a temporary folder, and the lint of one file in it."""

    def setUp(self):
        self.folder = tempfile.TemporaryDirectory()
        self.root = Path(self.folder.name)
        for path, text in TREE.items():
            self.write(path, text)

    def tearDown(self):
        self.folder.cleanup()

    def write(self, path: str, text: str) -> None:
        (self.root / path).parent.mkdir(parents=True, exist_ok=True)
        (self.root / path).write_text(text, encoding="utf-8")

    def lint(self, file: str, text: str, baseline: set[str] | None = None) -> tuple[int, str]:
        self.write(file, text)
        output = io.StringIO()
        with contextlib.redirect_stdout(output):
            status = module_lint.lint(self.root, [file], baseline or set())
        return status, output.getvalue()


class ModuleLintTests(TreeTestCase):
    def test_a_cross_include_of_a_private_header_fails_with_what_to_do_and_the_doc(self):
        status, output = self.lint("packages/game/battle/src/battle_controller.cpp",
                                   '#include "packages/game/field/src/field_scene.hpp"\n')
        self.assertEqual(status, 1)
        self.assertIn("error: packages/game/battle/src/battle_controller.cpp:1 includes "
                      "packages/game/field/src/field_scene.hpp", output)
        self.assertIn("A module only uses what another exports", output)
        self.assertIn(f"See {DOC}#exports", output)

    def test_a_flat_package_exports_the_headers_at_the_root_of_its_src(self):
        status, output = self.lint("apps/game/src/Composition.cpp", "#include <FishingFeature.hpp>\n")
        self.assertEqual((status, output), (0, ""))

    def test_a_subsystem_folder_of_a_flat_package_is_its_own(self):
        status, output = self.lint("apps/game/src/Composition.cpp",
                                   '#include "packages/features/fishing/src/casting/CastLine.hpp"\n')
        self.assertEqual(status, 1)
        self.assertIn("its subsystem folders are its own", output)

    def test_the_test_doubles_of_src_testing_are_only_for_tests(self):
        status, output = self.lint("packages/features/fishing/src/FishingFeature.cpp", '#include "testing/FakeRod.hpp"\n')
        self.assertEqual(status, 1)
        self.assertIn("only for tests", output)
        status, _ = self.lint("packages/features/fishing/tests/FishingFeatureTests.cpp",
                              '#include "packages/features/fishing/src/testing/FakeRod.hpp"\n')
        self.assertEqual(status, 0)

    def test_game_modules_do_not_use_each_other_even_through_their_exports(self):
        status, output = self.lint("packages/game/battle/src/rules.cpp", "#include <dwe/game/field/field.hpp>\n")
        self.assertEqual(status, 1)
        self.assertIn("Game modules do not use each other", output)

    def test_a_lower_layer_may_not_include_a_higher_one(self):
        status, output = self.lint("packages/game/field/src/field.cpp", "#include <dwe/session/session.hpp>\n")
        self.assertEqual(status, 1)
        self.assertIn("Dependencies only go down: field (game) may not use session (session)", output)
        self.assertIn(f"See {DOC}#layers", output)

    def test_a_forbidden_module_names_what_to_do_instead(self):
        status, output = self.lint("packages/game/field/src/view.cpp", "#include <dwe/platform/window.hpp>\n")
        self.assertEqual(status, 1)
        self.assertIn("The game layer may not use platform: declare a port in the game module.", output)

    def test_only_platform_includes_sdl(self):
        status, output = self.lint("packages/game/field/src/input.cpp", "#include <SDL3/SDL_events.h>\n")
        self.assertEqual(status, 1)
        self.assertIn("Only platform includes SDL", output)
        status, _ = self.lint("packages/engine/platform/src/window.cpp", "#include <SDL3/SDL.h>\n")
        self.assertEqual(status, 0)

    def test_features_use_each_other_only_through_their_exported_ports(self):
        status, output = self.lint("packages/features/field/src/FieldService.cpp",
                                   '#include "packages/features/battle/src/BattleService.hpp"\n')
        self.assertEqual(status, 1)
        self.assertIn("A module only uses what another exports", output)
        status, _ = self.lint("packages/features/field/src/FieldController.cpp",
                              "#include <dwe/features/battle/BattlePorts.hpp>\n")
        self.assertEqual(status, 0)

    def test_tests_may_share_fixtures_but_not_private_headers(self):
        status, _ = self.lint("packages/session/tests/field_tests.cpp",
                              '#include "packages/game/field/tests/fixture.hpp"\n')
        self.assertEqual(status, 0)
        status, _ = self.lint("packages/session/tests/scene_tests.cpp",
                              '#include "packages/game/field/src/field_scene.hpp"\n')
        self.assertEqual(status, 1)

    def test_a_framework_or_feature_file_not_in_pascal_case_fails_and_others_only_count(self):
        status, output = self.lint("packages/features/battle/src/battle_service.cpp", "")
        self.assertEqual(status, 1)
        self.assertIn("rename it to BattleService.cpp", output)
        status, output = self.lint("packages/game/field/src/old_name.cpp", "")
        self.assertEqual(status, 0)
        self.assertIn("warning: 1 of 1 C++ files are not named in PascalCase", output)

    def test_files_outside_the_linted_folders_lint_nothing(self):
        self.write("packages/testing/support/src/Helper.cpp", "#include <SDL3/SDL.h>\n")
        output = io.StringIO()
        with contextlib.redirect_stdout(output):
            status = module_lint.main(["--root", str(self.root), "packages/testing/support/src/Helper.cpp"])
        self.assertEqual(status, 0)
        self.assertEqual(output.getvalue(), "")

    def test_the_baseline_allows_old_violations_and_only_shrinks(self):
        file = "packages/game/field/src/old.cpp"
        key = f"sdl\t{file}\tSDL3/SDL.h"
        status, _ = self.lint(file, "#include <SDL3/SDL.h>\n", {key})
        self.assertEqual(status, 0)
        status, output = self.lint(file, "", {key})
        self.assertEqual(status, 1)
        self.assertIn("allows a violation that is gone", output)


    def test_a_ui_file_that_uses_the_backend_libraries_fails_once_per_library(self):
        status, output = self.lint("packages/engine/ui/src/UiPanel.cpp",
                                   "#include <RmlUi/Core/Element.h>\n#include <RmlUi/Core/Core.h>\n"
                                   "#include <sol/sol.hpp>\n#include <ScriptVm.hpp>\n")
        self.assertEqual(status, 1)
        self.assertEqual(output.count("error: "), 3)
        self.assertIn("UiPanel.cpp:1 includes RmlUi", output)
        self.assertIn("UiPanel.cpp:4 includes script", output)
        self.assertIn("does not use sol2", output)
        self.assertIn(f"See {DOC}#ui-backend", output)
        file = "packages/engine/ui/src/UiPanel.cpp"
        status, _ = self.lint(file, "#include <RmlUi/Core/Core.h>\n", {f"ui-backend\t{file}\tRmlUi"})
        self.assertEqual(status, 0)

    def test_the_ui_tests_and_other_modules_may_use_the_backend_libraries(self):
        status, _ = self.lint("packages/engine/ui/tests/UiPanelTests.cpp", "#include <RmlUi/Core/Core.h>\n")
        self.assertEqual(status, 0)
        status, _ = self.lint("packages/game/field/src/Lua.cpp", "#include <sol/sol.hpp>\n")
        self.assertEqual(status, 0)


class BackendIsolationTests(TreeTestCase):
    def test_the_backend_reaches_dwe_only_through_the_backend_facing_headers_of_ui(self):
        file = "packages/engine/ui_rmlui/src/RmlUiPanel.cpp"
        status, output = self.lint(file, "#include <UiPrompts.hpp>\n#include <VirtualFileSystem.hpp>\n")
        self.assertEqual(status, 1)
        self.assertEqual(output.count("error: "), 2)
        self.assertIn("RmlUiPanel.cpp:1 includes packages/engine/ui/src/UiPrompts.hpp", output)
        self.assertIn("ask ui for it through a host interface", output)
        self.assertIn(f"See {DOC}#backend-isolation", output)
        status, output = self.lint(file, "#include <Ui.hpp>\n#include <UiHostFiles.hpp>\n#include <ScriptVm.hpp>\n"
                                         "#include <RmlUi/Core/Core.h>\n#include <vector>\n")
        self.assertEqual((status, output), (0, ""))

    def test_the_backend_names_the_host_values_only_through_ui(self):
        status, output = self.lint("packages/engine/ui_rmlui/src/RmlUiPanel.cpp", "#include <AssetId.hpp>\n")
        self.assertEqual(status, 1)
        self.assertIn("includes packages/engine/assets/src/AssetId.hpp", output)

    def test_a_backend_facing_header_includes_only_backend_facing_headers_and_host_values(self):
        file = "packages/engine/ui/src/UiHostFiles.hpp"
        status, output = self.lint(file, "#include <AssetId.hpp>\n#include <Ui.hpp>\n#include <VirtualFileSystem.hpp>\n")
        self.assertEqual(status, 1)
        self.assertIn("UiHostFiles.hpp:3 includes packages/engine/assets/src/VirtualFileSystem.hpp", output)
        status, _ = self.lint("packages/engine/ui/src/UiPrompts.hpp", "#include <VirtualFileSystem.hpp>\n")
        self.assertEqual(status, 0)

    def test_the_backend_and_its_facing_headers_may_include_the_c_interface(self):
        status, output = self.lint("packages/engine/ui_rmlui/src/RmlUiPanel.cpp", "#include <dwe_ui_backend.h>\n")
        self.assertEqual((status, output), (0, ""))
        status, output = self.lint("packages/engine/ui/src/UiHostFiles.hpp", "#include <dwe_ui_backend.h>\n")
        self.assertEqual((status, output), (0, ""))

    def test_the_backend_tests_may_use_dwe(self):
        status, _ = self.lint("packages/engine/ui_rmlui/tests/RmlUiPanelTests.cpp", "#include <VirtualFileSystem.hpp>\n")
        self.assertEqual(status, 0)


class UiClassifyTests(unittest.TestCase):
    """ui_classify.yaml against the tree: every file of the ui module and its backend has a class, ui holds no
    backend file, the backend no neutral one, and neither the ui-backend nor the backend-isolation rule has a
    baseline left."""

    def setUp(self):
        data = yaml.safe_load((REPOSITORY / module_lint.UI_CLASSIFY).read_text(encoding="utf-8"))
        self.classes = {entry["path"]: entry["class"] for entry in data["files"]}

    def test_every_source_of_the_ui_modules_has_one_class(self):
        engine = REPOSITORY / "packages/engine"
        files = {path.relative_to(engine).as_posix() for module in ("ui", "ui_rmlui")
                 for path in (engine / module / "src").rglob("*") if path.suffix in module_lint.CPP_SUFFIXES}
        self.assertEqual(set(self.classes), files)
        self.assertLessEqual(set(self.classes.values()), {"A", "B", "C"})

    def test_each_module_holds_only_its_classes(self):
        misplaced = {path: kind for path, kind in self.classes.items()
                     if (path.startswith("ui/") and kind == "B") or (path.startswith("ui_rmlui/") and kind == "A")}
        self.assertEqual(misplaced, {})

    def test_the_backend_facing_headers_are_headers_of_ui(self):
        layout = module_lint.load_layout(REPOSITORY)
        self.assertTrue(layout.backend_facing)
        for header in layout.backend_facing:
            self.assertTrue(header.startswith("packages/engine/ui/src/") and header.endswith(".hpp"), header)
            self.assertIn(header, layout.exported.values(), header)
        for value in layout.host_values | layout.abi:
            self.assertTrue((REPOSITORY / value).is_file(), value)

    def test_the_ui_backend_rules_have_no_baseline(self):
        baseline = module_lint.read_baseline(module_lint.BASELINE)
        rules = ("ui-backend\t", "backend-isolation\t")
        self.assertEqual({entry for entry in baseline if entry.startswith(rules)}, set())


if __name__ == "__main__":
    unittest.main()
