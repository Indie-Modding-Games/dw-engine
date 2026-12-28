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
#include "ScreenChecks.hpp"

namespace dwe::ui::labelfit {

namespace {

// The HUD with the minimap on, at a size, under a skin.
void showMinimapHud(Screen& screen, std::string_view skin, std::string_view size) {
  screen.skin(skin);
  screen.ui->setSetting("minimap", std::string{"auto"});
  screen.ui->setSetting("minimap_size", std::string{size});
  screen.ui->show("hud");
}

} // namespace

TEST_CASE("the minimap's name and clock stay inside their boxes in every skin and language") {
  for (const std::string_view language : Languages) {
    const std::vector<Text> longest = longestTexts(language, "map_names.", 1);
    const std::optional<Text> wordy = textWithLongestWord(language, "map_names.");
    const std::array<std::string, 2> names{longest.empty() ? std::string{"Grey Lord's Mansion"}
                                                           : longest[0].key,
                                           wordy ? wordy->key : std::string{"Greylordsmansion"}};
    const auto screen = screenIn("hud", language);
    for (const std::string_view skin : Skins) {
      for (const auto& [name, size] :
           std::array<std::pair<std::string, std::string_view>, 4>{{{names[0], "medium"},
                                                                    {names[1], "small"},
                                                                    {names[1], "medium"},
                                                                    {names[0], "small"}}}) {
        CAPTURE(language);
        CAPTURE(skin);
        CAPTURE(name);
        CAPTURE(size);
        showMinimapHud(*screen, skin, size);
        screen->ui->setMinimap(fixture::walkableGrid(4, 2), name);
        screen->ui->setSetting("hud.minimap_exit", name);
        screen->frames(40);
        std::vector<Ui::TextOverflow> found = overflowsOf(*screen->ui, "hud");
        std::erase_if(found, [](const Ui::TextOverflow& overflow) {
          return !overflow.element.contains("minimap");
        });
        const std::string first = found.empty()
                                      ? std::string{}
                                      : found[0].element + " " + found[0].text + " " + found[0].box;
        CAPTURE(first);
        CHECK(found.empty());
        CHECK_FALSE(namesDiscText(screen->ui->elementText("hud", "minimap-name")));
        const auto drawn = screen->ui->elementDrawnRect("hud", "minimap-name");
        REQUIRE(drawn.has_value());
        CHECK(inside(*drawn, {.left = 0.0F, .top = 0.0F, .right = 1280.0F, .bottom = 720.0F}));
        const auto exit = screen->ui->elementDrawnRect("hud", "minimap-exit-name");
        const auto label = screen->ui->elementDrawnRect("hud", "minimap-exit");
        REQUIRE(exit.has_value());
        REQUIRE(label.has_value());
        CHECK(inside(*exit, *label));
        screen->ui->hide("hud");
        screen->frames(1);
      }
    }
  }
}

TEST_CASE("the minimap's name breaks only between words in every skin and language") {
  constexpr std::array<std::string_view, 2> AnyCharacterBreaks{"ja", "zh"};
  const auto words = [](std::string_view text) {
    return static_cast<float>(std::ranges::count_if(
        std::views::split(text, ' '), [](auto word) { return !std::ranges::empty(word); }));
  };
  for (const std::string_view language : Languages) {
    if (std::ranges::contains(AnyCharacterBreaks, language)) {
      continue;
    }
    std::vector<Text> names = textsOf(language, "map_names.");
    std::erase_if(names, [](const Text& name) { return name.value.empty(); });
    const auto oneWord = std::ranges::min_element(names, {}, [](const Text& name) {
      return name.value.find(' ') == std::string::npos ? name.value.size() : std::string::npos;
    });
    if (oneWord == names.end() || oneWord->value.find(' ') != std::string::npos) {
      continue;
    }
    std::ranges::sort(names, [](const Text& left, const Text& right) {
      return longestWord(left.value) > longestWord(right.value);
    });
    names.resize(std::min<std::size_t>(names.size(), 4));
    const auto screen = screenIn("hud", language);
    const auto height = [&screen](const std::string& key) {
      screen->ui->setMinimap(fixture::walkableGrid(4, 2), key);
      screen->frames(20);
      const auto rect = screen->ui->elementRect("hud", "minimap-name");
      REQUIRE(rect.has_value());
      return rect->bottom - rect->top;
    };
    for (const std::string_view skin : Skins) {
      for (const std::string_view size : {"small", "medium"}) {
        CAPTURE(language);
        CAPTURE(skin);
        CAPTURE(size);
        showMinimapHud(*screen, skin, size);
        const float line = height(oneWord->key);
        REQUIRE(line > 0.0F);
        for (const Text& name : names) {
          CAPTURE(name.value);
          CHECK(height(name.key) <= words(name.value) * line + 0.5F);
        }
        screen->ui->hide("hud");
        screen->frames(1);
      }
    }
  }
}

TEST_CASE("the co-op name tags of players standing together do not cover each other") {
  for (const std::string_view skin : Skins) {
    CAPTURE(skin);
    const auto screen = screenIn("coop_hud", "de");
    screen->skin(skin);
    const std::array<std::string_view, 3> prefixes{"coop_hud.tag.", "coop_hud.tag.2.",
                                                   "coop_hud.tag.3."};
    int number = 2;
    for (const std::string_view prefix : prefixes) {
      const std::string base{prefix};
      screen->ui->setSetting(base + "visible", true);
      screen->ui->setSetting(base + "x", 50.0 + number);
      screen->ui->setSetting(base + "y", 40.0);
      screen->ui->setSetting(base + "name", std::format("Spielerin {}", number));
      screen->ui->setSetting(base + "number", static_cast<double>(number));
      screen->ui->setSetting(base + "trade", number == 2);
      ++number;
    }
    screen->ui->setSetting("coop_hud.tag.revision", 1.0);
    screen->ui->show("coop_hud");
    screen->frames(10);
    const std::array<std::string_view, 3> tags{"tag", "tag-2", "tag-3"};
    for (std::size_t one = 0; one < tags.size(); ++one) {
      for (std::size_t other = one + 1; other < tags.size(); ++other) {
        CAPTURE(tags[one]);
        CAPTURE(tags[other]);
        const auto first = screen->ui->elementDrawnRect("coop_hud", tags[one]);
        const auto second = screen->ui->elementDrawnRect("coop_hud", tags[other]);
        REQUIRE(first.has_value());
        REQUIRE(second.has_value());
        CHECK(apart(*first, *second));
      }
    }
    CHECK(overflowsOf(*screen->ui, "coop_hud").empty());
  }
}

} // namespace dwe::ui::labelfit
