#include <ActionMap.hpp>
#include <AssetsImage.hpp>
#include <CoreLog.hpp>
#include <FileSystem.hpp>
#include <InputKeys.hpp>
#include <InputState.hpp>
#include <LocalizationCatalog.hpp>
#include <Ui.hpp>
#include <UiAddon.hpp>
#include <UiContractEntry.hpp>
#include <VirtualFileSystem.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <filesystem>
#include <format>
#include <fstream>
#include <iterator>
#include <limits>
#include <memory>
#include <ranges>
#include <regex>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <variant>
#include <vector>

#include "UiTestFixture.hpp"

namespace dwe::ui::uitest {

TEST_CASE("the pause menu works with the keyboard alone") {
  Content content;
  auto ui = createUi(content.mount());
  REQUIRE(ui->loadDocument("pause_menu", idOf("ui/pause_menu/document")));
  ui->setMenuDocument("pause_menu");
  ui->setSetting("minimap", std::string{"auto"});
  ui->setSetting("minimap_size", std::string{"medium"});
  ui->setSetting("ui_scale", 1.0);
  input::InputState input{input::defaultActionMap()};

  press(*ui, input, input::keys::Tab);
  REQUIRE(ui->isVisible("pause_menu"));
  CHECK(ui->focusedElementId("pause_menu") == "continue");
  CHECK(ui->elementText("pause_menu", "prompt-confirm").contains(">Space<"));
  CHECK(ui->elementHasClass("pause_menu", "prompt-confirm", "glyph-key"));
  CHECK(ui->elementText("pause_menu", "prompt-cancel").contains(">Ctrl<"));

  press(*ui, input, input::keys::Down);
  CHECK(ui->focusedElementId("pause_menu") == "open-minimap");
  press(*ui, input, input::keys::Return);
  CHECK(ui->elementText("pause_menu", "title") == "Minimap");
  CHECK(ui->focusedElementId("pause_menu") == "minimap-mode");
  // The old auto reads as on.
  CHECK(ui->elementText("pause_menu", "minimap-mode-value") == "Yes");

  press(*ui, input, input::keys::Return);
  auto commands = ui->takeCommands();
  REQUIRE(commands.size() == 1);
  CHECK(commands[0].name == "minimap");
  CHECK(commands[0].value == UiValue{std::string{"off"}});
  // The label follows what the game reports, not what was asked.
  ui->setSetting("minimap", std::string{"off"});
  CHECK(ui->elementText("pause_menu", "minimap-mode-value") == "No");

  // Right on an option changes it, as confirm does.
  press(*ui, input, input::keys::Down);
  CHECK(ui->focusedElementId("pause_menu") == "minimap-size");
  press(*ui, input, input::keys::Right);
  commands = ui->takeCommands();
  REQUIRE(commands.size() == 1);
  CHECK(commands[0].value == UiValue{std::string{"large"}});

  // Cancel goes back to the entry that opened the page, then closes the menu.
  press(*ui, input, input::keys::LeftCtrl);
  CHECK(ui->elementText("pause_menu", "title") == "Pause");
  CHECK(ui->focusedElementId("pause_menu") == "open-minimap");
  press(*ui, input, input::keys::LeftCtrl);
  CHECK_FALSE(ui->isVisible("pause_menu"));
  CHECK_FALSE(ui->capturesInput());

  // Tab opens and closes it; Quit sends quit.
  press(*ui, input, input::keys::Tab);
  press(*ui, input, input::keys::Up);
  CHECK(ui->focusedElementId("pause_menu") == "quit");
  press(*ui, input, input::keys::Space);
  CHECK(commandNames(*ui) == std::vector<std::string>{"quit"});
  press(*ui, input, input::keys::Tab);
  CHECK_FALSE(ui->isVisible("pause_menu"));
}

TEST_CASE("the pause menu works with a gamepad alone, and the prompts follow it") {
  Content content;
  auto ui = createUi(content.mount());
  REQUIRE(ui->loadDocument("pause_menu", idOf("ui/pause_menu/document")));
  ui->setMenuDocument("pause_menu");
  ui->setSetting("ui_scale", 1.0);
  input::InputState input{input::defaultActionMap()};
  input.handle(platform::GamepadConnected{
      .id = Pad, .family = platform::GamepadFamily::PlayStation, .name = "pad"});

  // Triangle opens the game menu, as on the original's pad.
  press(*ui, input, GamepadButton::North);
  REQUIRE(ui->isVisible("pause_menu"));
  // The original pad's family: its shapes, the cross and the circle.
  CHECK(ui->elementHasClass("pause_menu", "prompt-confirm", "shape-cross"));
  CHECK_FALSE(ui->elementHasClass("pause_menu", "prompt-confirm", "glyph-key"));
  CHECK(ui->elementText("pause_menu", "prompt-confirm").contains("glyph-art"));
  CHECK(ui->elementHasClass("pause_menu", "prompt-cancel", "shape-circle"));

  // The pad's D-pad picks the battle's stances, so the menus navigate with the stick
  // (docs/architecture/controls.md): two presses down go along the menu.
  const auto pressStick = [&](float x, float y) {
    input.handle(
        platform::GamepadAxisMoved{.id = Pad, .axis = platform::GamepadAxis::LeftX, .value = x});
    input.handle(
        platform::GamepadAxisMoved{.id = Pad, .axis = platform::GamepadAxis::LeftY, .value = y});
    frame(*ui, input);
    input.handle(
        platform::GamepadAxisMoved{.id = Pad, .axis = platform::GamepadAxis::LeftX, .value = 0.0F});
    input.handle(
        platform::GamepadAxisMoved{.id = Pad, .axis = platform::GamepadAxis::LeftY, .value = 0.0F});
    frame(*ui, input);
  };
  pressStick(0.0F, 1.0F);
  pressStick(0.0F, 1.0F);
  CHECK(ui->focusedElementId("pause_menu") == "open-options");
  press(*ui, input, GamepadButton::South);
  CHECK(ui->focusedElementId("pause_menu") == "style");
  // The shoulders switch the options' tabs: the Interface tab is the last, before the first.
  press(*ui, input, GamepadButton::LeftShoulder);
  CHECK(ui->elementHasClass("pause_menu", "tab-interface", "selected"));
  CHECK(ui->focusedElementId("pause_menu") == "ui-skin");

  // The stick navigates too.
  input.handle(
      platform::GamepadAxisMoved{.id = Pad, .axis = platform::GamepadAxis::LeftY, .value = 1.0F});
  frame(*ui, input);
  input.handle(
      platform::GamepadAxisMoved{.id = Pad, .axis = platform::GamepadAxis::LeftY, .value = 0.0F});
  frame(*ui, input);
  CHECK(ui->focusedElementId("pause_menu") == "controls");
  pressStick(0.0F, 1.0F);
  CHECK(ui->focusedElementId("pause_menu") == "ui-scale");
  // The options' keys name the pad's: the shoulders for the tabs.
  CHECK(ui->elementHasClass("pause_menu", "hint-tab-next", "glyph-button"));
  pressStick(1.0F, 0.0F);
  auto commands = ui->takeCommands();
  REQUIRE(commands.size() == 1);
  CHECK(commands[0].name == "ui_scale");
  CHECK(commands[0].value == UiValue{1.15});
  // Touching the keyboard switches the prompts back.
  input.handle(platform::KeyChanged{.key = input::keys::Q, .down = true, .repeat = false});
  frame(*ui, input);
  CHECK(ui->elementText("pause_menu", "prompt-confirm").contains(">Space<"));
  CHECK(ui->elementHasClass("pause_menu", "prompt-confirm", "glyph-key"));
  CHECK_FALSE(ui->elementHasClass("pause_menu", "prompt-confirm", "shape-cross"));

  press(*ui, input, GamepadButton::East);
  press(*ui, input, GamepadButton::East);
  CHECK_FALSE(ui->isVisible("pause_menu"));
}

TEST_CASE("the pause menu works with the mouse alone") {
  Content content;
  FakeClock clock;
  auto ui = createUi(content.mount(), &clock);
  REQUIRE(ui->loadDocument("pause_menu", idOf("ui/pause_menu/document")));
  ui->setSetting("fullscreen", false);
  input::InputState input{input::defaultActionMap()};

  // The mouse opens the menu from a button the game shows; here the app opens it.
  ui->show("pause_menu", true);
  ui->update();
  CHECK(click(*ui, input, "pause_menu", "open-options"));
  CHECK(ui->elementText("pause_menu", "title") == "Options");
  // A click on a tab shows it.
  CHECK(click(*ui, input, "pause_menu", "tab-graphics"));
  CHECK(ui->elementHasClass("pause_menu", "tab-graphics", "selected"));
  CHECK(click(*ui, input, "pause_menu", "display-mode"));
  auto commands = ui->takeCommands();
  REQUIRE(commands.size() == 1);
  CHECK(commands[0].name == "fullscreen");
  CHECK(commands[0].value == UiValue{true});
  // The clicks were the UI's: the game never saw a confirm.
  CHECK_FALSE(input.wasPressed("confirm"));

  // Hovering moves the focus, so there is only one highlighted entry.
  const auto vsync = ui->elementCenter("pause_menu", "vsync");
  REQUIRE(vsync.has_value());
  const Ui::Point vsyncAt = vsync.value_or(Ui::Point{});
  ui->handleEvent(platform::MouseMoved{.x = vsyncAt.x, .y = vsyncAt.y});
  CHECK(ui->focusedElementId("pause_menu") == "vsync");

  // The wheel scrolls a list longer than its box; Back stays under the list either way.
  CHECK(ui->handleEvent(platform::MouseWheelMoved{.x = 0.0F, .y = -20.0F}));
  for (int i = 0; i < 60; ++i) {
    clock.now += Tick;
    frame(*ui, input);
  }
  CHECK(click(*ui, input, "pause_menu", "options-back"));
  CHECK(ui->elementText("pause_menu", "title") == "Pause");
  // A click on the background keeps the focus on an entry, so the keyboard goes on from it.
  const std::string before = ui->focusedElementId("pause_menu");
  ui->handleEvent(platform::MouseMoved{.x = 4.0F, .y = 4.0F});
  CHECK(leftButton(*ui, true));
  CHECK(leftButton(*ui, false));
  frame(*ui, input);
  CHECK(ui->focusedElementId("pause_menu") == before);
  CHECK(ui->elementText("pause_menu", "title") == "Pause");
  // Nor does the pointer position the window reports after a resize, which the player did not move.
  const auto quit = ui->elementCenter("pause_menu", "quit");
  REQUIRE(quit.has_value());
  const Ui::Point quitAt = quit.value_or(Ui::Point{});
  ui->handleEvent(platform::WindowResized{.width = 1280, .height = 720});
  CHECK(ui->handleEvent(platform::MouseMoved{.x = quitAt.x, .y = quitAt.y}));
  frame(*ui, input);
  CHECK(ui->focusedElementId("pause_menu") == before);
  // A right click backs out, as cancel does.
  CHECK(ui->handleEvent(
      platform::MouseButtonChanged{.button = platform::MouseButton::Right, .down = true}));
  CHECK(ui->handleEvent(
      platform::MouseButtonChanged{.button = platform::MouseButton::Right, .down = false}));
  frame(*ui, input);
  CHECK_FALSE(ui->isVisible("pause_menu"));

  // With no menu open, clicks over the HUD go to the game.
  REQUIRE(ui->loadDocument("hud", idOf("ui/hud/document")));
  ui->show("hud");
  ui->update();
  const auto minimap = ui->elementCenter("hud", "minimap");
  REQUIRE(minimap.has_value());
  const Ui::Point minimapAt = minimap.value_or(Ui::Point{});
  ui->handleEvent(platform::MouseMoved{.x = minimapAt.x, .y = minimapAt.y});
  CHECK_FALSE(leftButton(*ui, true));
  CHECK_FALSE(leftButton(*ui, false));
}

TEST_CASE("the main menu opens the options over the title with the keyboard and starts the game") {
  Content content;
  VirtualFileSystem& files = content.mount();
  const localization::Catalog texts = catalogIn(files, "es");
  auto ui = createUi(files, texts);
  REQUIRE(ui->loadDocument("main_menu", idOf("ui/main_menu/document")));
  ui->setSetting("language", std::string{"es"});
  input::InputState input{input::defaultActionMap()};
  ui->show("main_menu", true);
  frame(*ui, input);
  CHECK(ui->focusedElementId("main_menu") == "play");
  CHECK(ui->elementText("main_menu", "play") == "Nueva partida");
  CHECK(ui->elementText("main_menu", "options") == "Opciones");
  CHECK(ui->elementText("main_menu", "quit") == "Salir del juego");

  // Continue is greyed without a save, so down goes to the online versus, the co-op room and then
  // to Options, which asks the title for the pause menu's options page (title_options.hpp) and
  // hides the menu's box meanwhile.
  press(*ui, input, input::keys::Down);
  CHECK(ui->focusedElementId("main_menu") == "versus");
  CHECK(ui->elementText("main_menu", "versus") == "Combates 1 contra 1");
  press(*ui, input, input::keys::Down);
  CHECK(ui->focusedElementId("main_menu") == "multiplayer");
  press(*ui, input, input::keys::Down);
  REQUIRE(ui->focusedElementId("main_menu") == "options");
  press(*ui, input, input::keys::Return);
  CHECK(commandNames(*ui) == std::vector<std::string>{"title_options"});
  CHECK(ui->elementHasClass("main_menu", "panel", "hidden"));
  // Back from the options the title shows the menu again, on Options.
  ui->hide("main_menu");
  ui->show("main_menu", true);
  frame(*ui, input);
  CHECK_FALSE(ui->elementHasClass("main_menu", "panel", "hidden"));
  CHECK(ui->focusedElementId("main_menu") == "options");
  // Cancel does not leave the main menu.
  press(*ui, input, input::keys::LeftCtrl);
  CHECK(ui->isVisible("main_menu"));

  press(*ui, input, input::keys::Up);
  press(*ui, input, input::keys::Up);
  press(*ui, input, input::keys::Up);
  REQUIRE(ui->focusedElementId("main_menu") == "play");
  press(*ui, input, input::keys::Return);
  CHECK_FALSE(ui->isVisible("main_menu"));
}

TEST_CASE("the main menu works with the mouse alone") {
  Content content;
  VirtualFileSystem& files = content.mount();
  const localization::Catalog texts = catalogIn(files, "en");
  auto ui = createUi(files, texts);
  REQUIRE(ui->loadDocument("main_menu", idOf("ui/main_menu/document")));
  ui->setSetting("language", std::string{"en"});
  input::InputState input{input::defaultActionMap()};
  ui->show("main_menu", true);
  frame(*ui, input);
  CHECK(ui->elementText("main_menu", "options") == "Options");
  CHECK(click(*ui, input, "main_menu", "options"));
  CHECK(commandNames(*ui) == std::vector<std::string>{"title_options"});
  ui->hide("main_menu");
  ui->show("main_menu", true);
  frame(*ui, input);
  CHECK(click(*ui, input, "main_menu", "play"));
  CHECK_FALSE(ui->isVisible("main_menu"));
}

} // namespace dwe::ui::uitest
