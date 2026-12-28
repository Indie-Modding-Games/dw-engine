#include <TestSupportUiPacks.hpp>
#include <TestSupportUserAssets.hpp>
#include <Ui.hpp>
#include <UiMinimap.hpp>
#include <UiTextFont.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <filesystem>
#include <format>
#include <fstream>
#include <iterator>
#include <memory>
#include <optional>
#include <ranges>
#include <regex>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

#include "LabelFitFixture.hpp"

namespace dwe::ui::labelfit {

namespace {

std::vector<std::string> documents() {
  std::vector<std::string> found;
  const std::filesystem::path ui = test_support::classicUiPack() / "ui";
  for (const auto& entry : std::filesystem::directory_iterator{ui}) {
    if (entry.is_directory() && std::filesystem::exists(entry.path() / "document.rml")) {
      found.push_back(entry.path().filename().string());
    }
  }
  std::ranges::sort(found);
  return found;
}

struct RandomizerState {
  bool active = false;
  bool editing = false;
  bool invalid = false;
};

void publishRandomizer(Ui& ui, const RandomizerState& state) {
  for (const std::string_view option : {"evolutions", "starter", "enemies", "items", "drops"}) {
    ui.setSetting(std::format("new_game_randomizer.{}", option), state.active);
  }
  ui.setSetting("new_game_randomizer.learn", std::string{state.active ? "100" : "original"});
  ui.setSetting("new_game_randomizer.seed", std::string{"WWWWWWWW"});
  ui.setSetting("new_game_randomizer.code", std::string{"WWWWWWWW-WW"});
  ui.setSetting("new_game_randomizer.active", state.active);
  ui.setSetting("new_game_randomizer.editing", state.editing);
  ui.setSetting("new_game_randomizer.draft", std::string{"WWWWWWWW-WW"});
  ui.setSetting("new_game_randomizer.invalid", state.invalid);
  const UiValue revision = ui.setting("new_game_randomizer.revision");
  const double* count = std::get_if<double>(&revision);
  ui.setSetting("new_game_randomizer.revision", (count == nullptr ? 0.0 : *count) + 1.0);
}

// `check` on the screen of `document` in every language and skin.
template <typename Check>
void inEveryLook(std::string_view document, Check check) {
  for (const std::string_view language : Languages) {
    CAPTURE(language);
    const auto screen = screenIn(document, language);
    for (const std::string_view skin : Skins) {
      CAPTURE(skin);
      screen->skin(skin);
      check(*screen);
    }
  }
}

} // namespace

TEST_CASE(
    "the randomizer's setup stays inside its boxes on every row, in every skin and language") {
  constexpr std::string_view Document = "new_game_randomizer";
  constexpr int Rows = 16;
  for (const std::string_view language : Languages) {
    CAPTURE(language);
    const auto screen = screenIn(Document, language);
    Ui& ui = *screen->ui;
    for (const std::string_view skin : Skins) {
      CAPTURE(skin);
      screen->skin(skin);
      for (const bool active : {false, true}) {
        CAPTURE(active);
        publishRandomizer(ui, {.active = active});
        ui.show(Document, true);
        screen->frames(8);
        CHECK(overflowsOf(ui, Document).empty());
        for (int row = 0; row < Rows; ++row) {
          screen->press(input::keys::Down);
          screen->frames(2);
          CAPTURE(ui.focusedElementId(Document));
          CHECK(overflowsOf(ui, Document).empty());
        }
        ui.hide(Document);
        screen->frames(1);
      }
      publishRandomizer(ui, {});
      ui.show(Document, true);
      screen->frames(4);
      for (int row = 0; row < Rows && ui.focusedElementId(Document) != "seed"; ++row) {
        screen->press(input::keys::Down);
      }
      REQUIRE(ui.focusedElementId(Document) == "seed");
      publishRandomizer(ui, {.active = true, .editing = true});
      screen->frames(4);
      CHECK(overflowsOf(ui, Document).empty());
      publishRandomizer(ui, {.active = true, .invalid = true});
      screen->frames(4);
      CHECK(overflowsOf(ui, Document).empty());
      ui.hide(Document);
      screen->frames(1);
    }
  }
}

TEST_CASE("the randomizer's setup says what Chaos turns on, and when only some options are on "
          "(#431)") {
  constexpr std::string_view Document = "new_game_randomizer";
  const auto screen = screenIn(Document, "en");
  Ui& ui = *screen->ui;
  publishRandomizer(ui, {.active = true});
  ui.show(Document, true);
  screen->frames(4);
  REQUIRE(ui.focusedElementId(Document) == "preset-off");
  CHECK(ui.elementText(Document, "about").starts_with("Chaos is on:"));
  CHECK(ui.elementHasClass(Document, "preset-chaos", "selected"));
  ui.setSetting("new_game_randomizer.drops", false);
  ui.setSetting("new_game_randomizer.revision", 100.0);
  screen->frames(2);
  CHECK(ui.elementText(Document, "about") == "Custom: only the options set to Yes change.");
  publishRandomizer(ui, {});
  screen->frames(2);
  CHECK(ui.elementText(Document, "about") == "Every option off: the game as it is.");
}

namespace {

void checkEveryScreenFits(std::size_t part) {
  const std::vector<std::string> names = documents();
  for (const std::string_view language : testlang::shippedLanguagesPart(part, 4)) {
    CAPTURE(language);
    const auto screen = screenIn("hud", language);
    for (const std::string& name : names) {
      if (name == "hud") {
        continue;
      }
      auto id = assets::AssetId::parse("ui/" + name + "/document");
      REQUIRE(id.has_value());
      REQUIRE(screen->ui->loadDocument(name, *id));
    }
    for (const std::string_view skin : Skins) {
      CAPTURE(skin);
      screen->skin(skin);
      for (const std::string& name : names) {
        CAPTURE(name);
        screen->ui->show(name);
        screen->frames(8);
        CHECK(overflowsOf(*screen->ui, name).empty());
        screen->ui->hide(name);
        screen->frames(1);
      }
    }
  }
}

} // namespace

TEST_CASE("every screen's labels stay inside their boxes in every skin and language (part 1)") {
  checkEveryScreenFits(0);
}

TEST_CASE("every screen's labels stay inside their boxes in every skin and language (part 2)") {
  checkEveryScreenFits(1);
}

TEST_CASE("every screen's labels stay inside their boxes in every skin and language (part 3)") {
  checkEveryScreenFits(2);
}

TEST_CASE("every screen's labels stay inside their boxes in every skin and language (part 4)") {
  checkEveryScreenFits(3);
}

TEST_CASE("the partner menu's traits tab shows only with traits in the rules, its label inside, in "
          "every skin and language") {
  constexpr std::string_view Document = "partner_menu";
  inEveryLook(Document, [&](Screen& screen) {
    Ui& ui = *screen.ui;
    for (const bool traits : {false, true}) {
      CAPTURE(traits);
      ui.setSetting("partner.traits.on", traits);
      ui.show(Document, true);
      screen.frames(8);
      CHECK((ui.styleProperty(Document, "tab-traits", "display") != "none") == traits);
      CHECK(overflowsOf(ui, Document).empty());
      ui.hide(Document);
      screen.frames(1);
    }
  });
}

TEST_CASE("the player page's labels stay clear of their values in every skin and language") {
  constexpr std::string_view Document = "pause_menu";
  inEveryLook(Document, [&](Screen& screen) {
    Ui& ui = *screen.ui;
    ui.setSetting("pause_menu.preview_player", true);
    ui.show(Document, true);
    screen.frames(12);
    REQUIRE(ui.elementRect(Document, "player-raised-line").has_value());
    CHECK(overflowsOf(ui, Document).empty());
    ui.hide(Document);
    screen.frames(1);
  });
}

TEST_CASE("the weather the partner likes stays in its column in every skin and language") {
  constexpr std::string_view Document = "partner_menu";
  constexpr std::array<std::pair<std::string_view, std::string_view>, 5> Weathers{
      {{"clear", "cloudy"},
       {"light_rain", "heavy_rain"},
       {"light_snow", "heavy_snow"},
       {"fog", "storm"},
       {"wind", "storm"}}};
  inEveryLook(Document, [&](Screen& screen) {
    Ui& ui = *screen.ui;
    for (const auto& [likes, dislikes] : Weathers) {
      CAPTURE(likes);
      ui.setSetting("partner.weather.likes", std::string{likes});
      ui.setSetting("partner.weather.dislikes", std::string{dislikes});
      ui.show(Document, true);
      screen.frames(12);
      REQUIRE_FALSE(ui.elementHasClass(Document, "status-weather", "hidden"));
      CHECK(overflowsOf(ui, Document).empty());
      ui.hide(Document);
      screen.frames(1);
    }
  });
}

} // namespace dwe::ui::labelfit
