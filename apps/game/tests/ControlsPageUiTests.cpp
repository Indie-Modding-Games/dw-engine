#include <CommandId.hpp>
#include <CommandRouter.hpp>
#include <InputActionIds.hpp>
#include <InputKeys.hpp>
#include <Ui.hpp>

#include <doctest/doctest.h>

#include <optional>
#include <string>
#include <string_view>

#include "GamePackUi.hpp"
#include "controls/ControlsController.hpp"
#include "core/settings/UserConfig.hpp"

namespace dwe::app {
namespace {

namespace actions = input::actions;
namespace keys = input::keys;
using platform::KeyCode;

constexpr KeyCode K = 14;

struct ControlsPage : test::GamePackUi {
  explicit ControlsPage(const AppSettings& app = {})
      : GamePackUi{"en"}, state{input::defaultActionMap()} {
    config.settings.app = app;
    controller.emplace(ControlsController::Deps{.ui = *ui, .input = state, .config = config});
    REQUIRE(router.add(*controller).has_value());
    load(ControlsDocument, "ui/controls/document");
  }

  void open() {
    controller->open();
    frame();
  }

  // One tick of the game with what the page asked for in it.
  void frame() {
    ui->tick(state, 1.0 / 60.0);
    for (const ui::UiCommand& command : ui->takeCommands()) {
      CHECK(router.route(command));
    }
    ui->update();
    state.endTick();
  }

  void press(KeyCode key) {
    for (const bool down : {true, false}) {
      const platform::KeyChanged change{.key = key, .down = down, .repeat = false};
      if (!controller->take(change)) {
        state.handle(change);
      }
      frame();
    }
  }

  [[nodiscard]] std::string text(std::string_view element) const {
    return ui->elementText(ControlsDocument, element);
  }
  [[nodiscard]] std::string focused() const { return ui->focusedElementId(ControlsDocument); }
  [[nodiscard]] bool down(std::string_view action, KeyCode key) {
    state.handle(platform::KeyChanged{.key = key, .down = true, .repeat = false});
    const bool held = state.isDown(action);
    state.handle(platform::KeyChanged{.key = key, .down = false, .repeat = false});
    state.endTick();
    return held;
  }
  void group(int steps) {
    for (int step = 0; step < steps; ++step) {
      press(keys::E);
    }
  }

  input::InputState state;
  UserConfig config;
  routing::CommandRouter router{contract::CommandNames};
  std::optional<ControlsController> controller;
};

} // namespace

TEST_CASE("the controls page changes a key and the game answers to it at once") {
  ControlsPage page;
  page.open();
  CHECK(page.text("name-1") == "Up");
  CHECK(page.focused() == "keyboard-1");
  page.group(2);
  CHECK(page.text("name-1") == "Care");
  CHECK_FALSE(page.config.settings.app.keyboardControls.has_value());

  page.press(keys::Space);
  CHECK(page.ui->elementHasClass(ControlsDocument, "keyboard-1", "waiting"));
  CHECK(page.text("message").contains("Care"));
  page.press(K);
  CHECK_FALSE(page.ui->elementHasClass(ControlsDocument, "keyboard-1", "waiting"));
  CHECK(page.config.settings.app.keyboardControls == "care=key:k");
  CHECK(page.down(actions::Care, K));
  CHECK_FALSE(page.down(actions::Care, keys::C));
  CHECK(page.ui->elementHasClass(ControlsDocument, "row-1", "changed"));

  // Its reset is two cells to the right.
  page.press(keys::Right);
  page.press(keys::Right);
  CHECK(page.focused() == "reset-1");
  page.press(keys::Space);
  CHECK_FALSE(page.config.settings.app.keyboardControls.has_value());
  CHECK(page.down(actions::Care, keys::C));
}

TEST_CASE("escape leaves the wait and then the page") {
  ControlsPage page;
  page.open();
  page.press(keys::Space);
  CHECK(page.ui->elementHasClass(ControlsDocument, "keyboard-1", "waiting"));
  page.press(keys::Escape);
  CHECK_FALSE(page.ui->elementHasClass(ControlsDocument, "keyboard-1", "waiting"));
  CHECK(page.controller->visible());
  CHECK_FALSE(page.config.settings.app.keyboardControls.has_value());
  page.controller->leave();
  CHECK_FALSE(page.controller->visible());
}

TEST_CASE("a key another action has is told and exchanged on a yes") {
  ControlsPage page;
  page.open();
  page.group(2);
  page.press(keys::Space);
  page.press(keys::M);
  CHECK(page.text("message").contains("Island map"));
  CHECK(page.focused() == "answer-yes");
  page.press(keys::Right);
  CHECK(page.focused() == "answer-no");
  page.press(keys::Space);
  CHECK_FALSE(page.config.settings.app.keyboardControls.has_value());
  CHECK(page.focused() == "keyboard-1");

  page.press(keys::Space);
  page.press(keys::M);
  page.press(keys::Space);
  CHECK(page.down(actions::Care, keys::M));
  CHECK(page.down(actions::WorldMap, keys::C));

  // Everything back, asked first.
  page.press(keys::Up);
  page.press(keys::Left);
  CHECK(page.focused() == "reset-all");
  page.press(keys::Space);
  CHECK(page.focused() == "answer-no");
  page.press(keys::Left);
  page.press(keys::Space);
  CHECK(page.down(actions::Care, keys::C));
  CHECK_FALSE(page.config.settings.app.keyboardControls.has_value());
}

TEST_CASE("the menus' own arrows are not given away") {
  ControlsPage page;
  page.open();
  page.group(1);
  page.press(keys::Space);
  page.press(keys::Up);
  CHECK_FALSE(page.ui->elementShown(ControlsDocument, "answer-yes"));
  CHECK_FALSE(page.config.settings.app.keyboardControls.has_value());
}

TEST_CASE("the settings file's controls are on from the start, and the prompts name them") {
  AppSettings app;
  app.keyboardControls = "confirm=key:k";
  ControlsPage page{app};
  CHECK(page.down(actions::Confirm, K));
  CHECK_FALSE(page.down(actions::Confirm, keys::Space));
  page.open();
  CHECK(page.text("prompt-confirm").contains(">K<"));
}

} // namespace dwe::app
