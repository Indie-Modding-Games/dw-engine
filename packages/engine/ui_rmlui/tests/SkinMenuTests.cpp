#include <ActionMap.hpp>
#include <InputKeys.hpp>
#include <InputState.hpp>
#include <LocalizationCatalog.hpp>
#include <Ui.hpp>
#include <VirtualFileSystem.hpp>

#include <doctest/doctest.h>

#include <format>
#include <optional>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

#include "SkinSwitchFixture.hpp"

namespace dwe::ui::skintest {

TEST_CASE("the options' skin entry sends the next skin the packs offer and shows the one the game "
          "reports") {
  Content content;
  const SkinnedUi skinned{content, "es"};
  const auto& ui = skinned.ui;
  loadScreens(*ui);
  ui->setSetting("language", std::string{"es"});
  ui->setSetting(std::string{UiSkinSetting}, std::string{"modern"});
  input::InputState input{input::defaultActionMap()};
  // The pause menu's options page, as the title's Options entry opens it (title_options.hpp): the
  // skin entry is on its Interface tab.
  ui->setSetting("pause_menu.at_title", true);
  ui->setSetting("pause_menu.start_page", std::string{"options"});
  ui->show("pause_menu", true);
  ui->setSetting("pause_menu.start_page", std::string{});
  ui->setSetting("pause_menu.at_title", false);
  REQUIRE(ui->callScript("pause_menu", "show_tab", std::vector<std::string>{"", "interface"}));
  frame(*ui, input);
  CHECK(ui->elementText("pause_menu", "ui-skin-value") == "Moderno");
  REQUIRE(ui->focusedElementId("pause_menu") == "ui-skin");
  press(*ui, input, input::keys::Right);
  auto commands = ui->takeCommands();
  REQUIRE(commands.size() == 1);
  CHECK(commands[0].name == UiSkinSetting);
  CHECK(commands[0].value == UiValue{std::string{"test_contrast"}});
  // With two skins, left wraps around to the other one too.
  press(*ui, input, input::keys::Left);
  commands = ui->takeCommands();
  REQUIRE(commands.size() == 1);
  CHECK(commands[0].value == UiValue{std::string{"test_contrast"}});

  // The page shows what the game reports back.
  ui->setSetting(std::string{UiSkinSetting}, std::string{"test_contrast"});
  frame(*ui, input);
  CHECK(ui->elementText("pause_menu", "ui-skin-value") == "Contraste de prueba");
  // The mod's texts add to the game pack's: the modern skin keeps its name.
  ui->setSetting(std::string{UiSkinSetting}, std::string{"modern"});
  frame(*ui, input);
  CHECK(ui->elementText("pause_menu", "ui-skin-value") == "Moderno");
}

// The randomizer's presets (ui/new_game_randomizer): the one in force keeps a rule under it in
// every look, wherever the focus is, so Chaos shows it is on after the cursor leaves it.
TEST_CASE("every skin marks the randomizer's preset in force, wherever the focus is") {
  Content content;
  addOriginalArt(content);
  const SkinnedUi skinned{content, "en"};
  const auto& ui = skinned.ui;
  REQUIRE(ui->loadDocument("new_game_randomizer", idOf("ui/new_game_randomizer/document")));
  for (const std::string_view option : {"evolutions", "starter", "enemies", "items", "drops"}) {
    ui->setSetting(std::format("new_game_randomizer.{}", option), true);
  }
  ui->setSetting("new_game_randomizer.learn", std::string{"100"});
  ui->setSetting("new_game_randomizer.active", true);
  input::InputState input{input::defaultActionMap()};
  ui->show("new_game_randomizer", true);
  frame(*ui, input);
  const auto rule = [&](std::string_view preset) {
    return ui->styleProperty("new_game_randomizer", preset, "border-bottom-width") + " " +
           ui->styleProperty("new_game_randomizer", preset, "border-bottom-color");
  };
  std::optional<std::string> gold;
  for (const std::string_view skin : {"original", "modern", "pixel"}) {
    CAPTURE(skin);
    REQUIRE(ui->setSkin(skin));
    frame(*ui, input);
    CHECK(ui->focusedElementId("new_game_randomizer") == "preset-off");
    CHECK(ui->elementHasClass("new_game_randomizer", "preset-chaos", "selected"));
    CHECK(rule("preset-chaos").starts_with("3dp "));
    CHECK(rule("preset-off") != rule("preset-chaos"));
    CHECK(rule("preset-chaos") == gold.value_or(rule("preset-chaos")));
    gold = rule("preset-chaos");
  }
}

TEST_CASE("the slot list starts over when the main menu opens it, and keeps its row behind a "
          "question") {
  Content content;
  const SkinnedUi skinned{content, "en"};
  const auto& ui = skinned.ui;
  REQUIRE(ui->loadDocument("save_slots", idOf("ui/save_slots/document")));
  ui->setSetting("ui_skin", std::string{"modern"});
  ui->setSetting("save.slots.mode", std::string{"continue"});
  constexpr int Saves = 10;
  ui->setSetting("save.slots", static_cast<double>(Saves));
  for (int entry = 0; entry < Saves; ++entry) {
    ui->setSetting(std::format("save.slot.{}.kind", entry), std::string{"slot"});
    ui->setSetting(std::format("save.slot.{}.number", entry), static_cast<double>(entry + 1));
  }
  input::InputState input{input::defaultActionMap()};
  // Confirms the focused row: the entry the list sends with choose_slot.
  const auto choose = [&] {
    press(*ui, input, input::keys::Return);
    double entry = -1.0;
    for (const UiCommand& command : ui->takeCommands()) {
      if (command.name == "choose_slot") {
        entry = std::get<double>(command.value);
      }
    }
    return entry;
  };
  const auto open = [&](bool fresh) {
    ui->show("save_slots", true, fresh ? UiArguments{{"fresh", true}} : UiArguments{});
    frame(*ui, input);
  };

  // The main menu opens it (TitleScreen::showList): the first row of the first page.
  open(true);
  REQUIRE(ui->focusedElementId("save_slots") == "slot-1");
  // The second page's second row: entry 7.
  press(*ui, input, input::keys::Right);
  press(*ui, input, input::keys::Down);
  CHECK(choose() == 7.0);
  // Its question answered no, the game shows the list again on the row it came from.
  ui->hide("save_slots");
  open(false);
  CHECK(ui->focusedElementId("save_slots") == "slot-2");
  CHECK(choose() == 7.0);
  // The game started; back at the title the main menu opens the list afresh.
  ui->hide("save_slots");
  open(true);
  CHECK(ui->focusedElementId("save_slots") == "slot-1");
  CHECK(choose() == 0.0);
}

} // namespace dwe::ui::skintest
