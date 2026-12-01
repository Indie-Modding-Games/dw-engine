#include <dwe/test_support/user_assets.hpp>
#include <dwe/ui/minimap.hpp>
#include <dwe/ui/text_font.hpp>
#include <dwe/ui/ui.hpp>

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

#include "game_pack_fixture.hpp"

namespace dwe::ui {
namespace {

using fixture::Screen;

constexpr std::array<std::string_view, 4> Skins{"original", "modern", "pixel", "devvago"};
constexpr std::array<std::string_view, 9> Languages{"en", "es", "pt", "fr", "de",
                                                    "ru", "zh", "ko", "ja"};

std::filesystem::path translationTexts(std::string_view language) {
  return std::filesystem::path{DWE_GAME_PACK}.parent_path() /
         std::format("{}-translation", language) / "text" / language;
}

std::string fileText(const std::filesystem::path& path) {
  std::ifstream stream{path, std::ios::binary};
  return {std::istreambuf_iterator<char>{stream}, std::istreambuf_iterator<char>{}};
}

// With `font`, the original's font from the user's extracted content (DWE_CONTENT), when there is
// one: its letters are wider than the fallback's.
std::unique_ptr<Screen> screenIn(std::string_view document, std::string_view language,
                                 bool font = false) {
  const std::filesystem::path texts = translationTexts(language);
  const std::optional<std::filesystem::path> content =
      font ? dwe::test_support::userContent() : std::nullopt;
  return std::make_unique<Screen>(
      document, language, [&texts, &content, language](assets::MemoryFileSystem& memory) {
        if (content) {
          for (const std::string_view file : {"main.png", "main_meta.yaml"}) {
            memory.addFile(std::filesystem::path{"packs/base/font"} / file,
                           fileText(*content / "base" / "font" / file));
          }
        }
        if (!std::filesystem::is_directory(texts)) {
          return;
        }
        for (const auto& entry : std::filesystem::directory_iterator{texts}) {
          memory.addFile(std::filesystem::path{"packs/base/text"} / language /
                             entry.path().filename(),
                         fileText(entry.path()));
        }
      });
}

struct Text {
  std::string key;
  std::string value;
};

std::vector<Text> textsOf(std::string_view language, std::string_view prefix) {
  std::vector<Text> found;
  const std::filesystem::path main = translationTexts(language) / "main.yaml";
  if (!std::filesystem::exists(main)) {
    return found;
  }
  const std::regex line{R"re(^"([^"]+)": "(.*)"\s*$)re"};
  std::ifstream stream{main};
  std::string text;
  while (std::getline(stream, text)) {
    std::smatch match;
    if (std::regex_match(text, match, line) && match[1].str().starts_with(prefix)) {
      found.push_back({.key = "main." + match[1].str(), .value = match[2].str()});
    }
  }
  return found;
}

std::vector<Text> longestTexts(std::string_view language, std::string_view prefix,
                               std::size_t count) {
  std::vector<Text> found = textsOf(language, prefix);
  std::ranges::sort(found, [](const Text& left, const Text& right) {
    return left.value.size() > right.value.size();
  });
  if (found.size() > count) {
    found.resize(count);
  }
  return found;
}

std::size_t longestWord(std::string_view text) {
  std::size_t longest = 0;
  for (const auto word : std::views::split(text, ' ')) {
    longest = std::max(longest, static_cast<std::size_t>(std::ranges::distance(word)));
  }
  return longest;
}

std::optional<Text> textWithLongestWord(std::string_view language, std::string_view prefix) {
  const std::vector<Text> found = textsOf(language, prefix);
  const auto most =
      std::ranges::max_element(found, {}, [](const Text& text) { return longestWord(text.value); });
  return most == found.end() ? std::nullopt : std::optional<Text>{*most};
}

bool namesDiscText(const std::string& text) {
  static const std::regex key{R"([a-z0-9_]+\.[a-z0-9_]+\.[0-9]{4})"};
  return std::regex_search(text, key);
}

std::vector<Ui::TextOverflow> overflowsOf(const Ui& ui, std::string_view document) {
  std::vector<Ui::TextOverflow> found = ui.overflowingTexts();
  std::erase_if(found, [document](const Ui::TextOverflow& overflow) {
    return overflow.document != document || namesDiscText(overflow.text);
  });
  for (const Ui::TextOverflow& overflow : found) {
    MESSAGE(overflow.document << ": " << overflow.element << " '" << overflow.text << "' "
                              << overflow.box << " by " << overflow.overflow << " dp");
  }
  return found;
}

std::vector<std::string> documents() {
  std::vector<std::string> found;
  const std::filesystem::path ui = std::filesystem::path{DWE_GAME_PACK} / "ui";
  for (const auto& entry : std::filesystem::directory_iterator{ui}) {
    if (entry.is_directory() && std::filesystem::exists(entry.path() / "document.rml")) {
      found.push_back(entry.path().filename().string());
    }
  }
  std::ranges::sort(found);
  return found;
}

bool apart(const Ui::Rect& one, const Ui::Rect& other) {
  return one.right <= other.left || other.right <= one.left || one.bottom <= other.top ||
         other.bottom <= one.top;
}

bool inside(const Ui::Rect& inner, const Ui::Rect& outer) {
  constexpr float Tolerance = 0.5F;
  return inner.left >= outer.left - Tolerance && inner.top >= outer.top - Tolerance &&
         inner.right <= outer.right + Tolerance && inner.bottom <= outer.bottom + Tolerance;
}

void publishShop(Ui& ui, std::string_view language, std::string_view phase, int rows = 8) {
  const std::vector<Text> names = longestTexts(language, "item_names.", 8);
  ui.setSetting("shop.money", 99999.0);
  ui.setSetting("shop.bits_shown", true);
  ui.setSetting("shop.mode", std::string{"buy"});
  ui.setSetting("shop.rows", static_cast<double>(rows));
  for (int row = 0; row < rows; ++row) {
    const std::string prefix = std::format("shop.row.{}.", row);
    const auto index = static_cast<std::size_t>(row % 8);
    const std::string name = index < names.size() ? names[index].key : std::string{"shop.buy"};
    ui.setSetting(prefix + "name", name);
    ui.setSetting(prefix + "price", row == 0 ? 99999.0 : 50.0 * (row + 1));
    ui.setSetting(prefix + "enabled", row != 7);
    ui.setSetting(prefix + "description", std::string{"shop.buy"});
  }
  ui.setSetting("shop.described", phase == "description" ? 0.0 : -1.0);
  ui.setSetting("shop.phase", std::string{phase});
  const UiValue revision = ui.setting("shop.revision");
  const double* count = std::get_if<double>(&revision);
  ui.setSetting("shop.revision", (count == nullptr ? 0.0 : *count) + 1.0);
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

TEST_CASE("every screen's labels stay inside their boxes in every skin and language") {
  const std::vector<std::string> names = documents();
  for (const std::string_view language : Languages) {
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

TEST_CASE("the shop's rows set the price in its own column, apart from the longest names") {
  for (const std::string_view language : Languages) {
    const auto screen = screenIn("shop_menu", language);
    publishShop(*screen->ui, language, "list", 12);
    for (const std::string_view skin : Skins) {
      CAPTURE(language);
      CAPTURE(skin);
      screen->skin(skin);
      screen->ui->show("shop_menu");
      screen->frames(40);
      CHECK(overflowsOf(*screen->ui, "shop_menu").empty());
      std::optional<float> priceRight;
      for (int slot = 1; slot <= 8; ++slot) {
        CAPTURE(slot);
        const auto name =
            screen->ui->elementDrawnRect("shop_menu", std::format("row-{}-name", slot));
        const auto price =
            screen->ui->elementDrawnRect("shop_menu", std::format("row-{}-price", slot));
        const auto row = screen->ui->elementDrawnRect("shop_menu", std::format("row-{}", slot));
        REQUIRE(name.has_value());
        REQUIRE(price.has_value());
        REQUIRE(row.has_value());
        CHECK(price->right - price->left > 0.0F);
        CHECK(name->right + 12.0F <= price->left + 0.5F);
        CHECK(inside(*price, *row));
        if (priceRight) {
          CHECK(price->right == doctest::Approx(*priceRight).epsilon(0.002));
        }
        priceRight = price->right;
      }
      screen->ui->hide("shop_menu");
      screen->frames(1);
    }
  }
}

TEST_CASE("the shop's description box opens clear of the list, its rows and its prompts") {
  for (const std::string_view language : {"en", "ru", "ja", "de"}) {
    const auto screen = screenIn("shop_menu", language);
    for (const std::string_view skin : Skins) {
      CAPTURE(skin);
      CAPTURE(language);
      screen->skin(skin);
      publishShop(*screen->ui, language, "list");
      screen->ui->show("shop_menu");
      screen->frames(10);
      publishShop(*screen->ui, language, "description");
      screen->frames(40);
      REQUIRE(screen->ui->elementShown("shop_menu", "description"));
      const auto box = screen->ui->elementDrawnRect("shop_menu", "description");
      REQUIRE(box.has_value());
      for (const std::string_view part : {"row-8", "list-back", "prompts"}) {
        CAPTURE(part);
        const auto drawn = screen->ui->elementDrawnRect("shop_menu", part);
        REQUIRE(drawn.has_value());
        CHECK(apart(*box, *drawn));
      }
      CHECK(overflowsOf(*screen->ui, "shop_menu").empty());
      screen->ui->hide("shop_menu");
      screen->frames(1);
    }
  }
}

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
        screen->skin(skin);
        screen->ui->setSetting("minimap", std::string{"auto"});
        screen->ui->setSetting("minimap_size", std::string{size});
        screen->ui->show("hud");
        MinimapGrid grid{.columns = 4,
                         .rows = 2,
                         .cells = {},
                         .cellSize = 100.0F,
                         .originX = 0.0F,
                         .originZ = 0.0F};
        grid.cells.assign(8, MinimapCell::Walkable);
        screen->ui->setMinimap(grid, name);
        screen->frames(40);
        std::vector<Ui::TextOverflow> found = overflowsOf(*screen->ui, "hud");
        std::erase_if(found, [](const Ui::TextOverflow& overflow) {
          return !overflow.element.contains("minimap");
        });
        CHECK(found.empty());
        CHECK_FALSE(namesDiscText(screen->ui->elementText("hud", "minimap-name")));
        const auto drawn = screen->ui->elementDrawnRect("hud", "minimap-name");
        REQUIRE(drawn.has_value());
        CHECK(inside(*drawn, {.left = 0.0F, .top = 0.0F, .right = 1280.0F, .bottom = 720.0F}));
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
      MinimapGrid grid{.columns = 4,
                       .rows = 2,
                       .cells = {},
                       .cellSize = 100.0F,
                       .originX = 0.0F,
                       .originZ = 0.0F};
      grid.cells.assign(8, MinimapCell::Walkable);
      screen->ui->setMinimap(grid, key);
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
        screen->skin(skin);
        screen->ui->setSetting("minimap", std::string{"auto"});
        screen->ui->setSetting("minimap_size", std::string{size});
        screen->ui->show("hud");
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

TEST_CASE("the field menu's words stay apart from their neighbours' in every skin and language") {
  constexpr float MinGap = 3.0F;
  constexpr std::array<std::array<std::string_view, 3>, 2> Rows{
      {{"open-items", "open-partner", "open-player"}, {"praise", "scold", "sleep"}}};
  for (const std::string_view language : Languages) {
    const auto screen = screenIn("pause_menu", language, true);
    // The original's bitmap font keeps its size in a small window, a co-op guest's.
    for (const auto [width, height] : {std::pair{960, 540}, {1280, 720}, {1920, 1080}}) {
      for (const std::string_view skin : Skins) {
        for (const std::string_view font : {"original", "modern"}) {
          CAPTURE(language);
          CAPTURE(width);
          CAPTURE(skin);
          CAPTURE(font);
          screen->ui->resize(width, height);
          screen->skin(skin);
          screen->ui->setTextFont(*dwe::ui::textFontNamed(font));
          screen->ui->setSetting("text_font", std::string{font});
          screen->ui->show("pause_menu", true);
          screen->frames(40);
          REQUIRE(screen->ui->elementHasClass("pause_menu", "panel", "on-main"));
          for (const auto& row : Rows) {
            for (std::size_t index = 1; index < row.size(); ++index) {
              CAPTURE(row[index]);
              const auto left = screen->ui->elementDrawnRect(
                  "pause_menu", std::format("{}-text", row[index - 1]));
              const auto right =
                  screen->ui->elementDrawnRect("pause_menu", std::format("{}-text", row[index]));
              REQUIRE(left.has_value());
              REQUIRE(right.has_value());
              if (left->top < right->bottom && right->top < left->bottom) {
                CHECK(left->right + MinGap <= right->left);
              }
            }
          }
          screen->ui->hide("pause_menu");
          screen->frames(1);
        }
      }
    }
  }
}

TEST_CASE("the original field menu centres each word under its icon, a clear gap apart (#444)") {
  constexpr std::array<std::array<std::string_view, 3>, 2> Rows{
      {{"open-items", "open-partner", "open-player"}, {"praise", "scold", "sleep"}}};
  for (const std::string_view language : {"es", "de", "fr", "pt"}) {
    CAPTURE(language);
    const auto screen = screenIn("pause_menu", language, true);
    screen->skin("original");
    screen->ui->setSetting("language", std::string{language});
    screen->ui->show("pause_menu", true);
    screen->frames(40);
    REQUIRE(screen->ui->elementHasClass("pause_menu", "panel", "on-main"));
    for (const auto& row : Rows) {
      std::optional<Ui::Rect> previous;
      for (const std::string_view entry : row) {
        CAPTURE(entry);
        const auto icon = screen->ui->elementRect("pause_menu", entry);
        const auto word = screen->ui->elementDrawnRect("pause_menu", std::format("{}-text", entry));
        REQUIRE(icon.has_value());
        REQUIRE(word.has_value());
        CHECK((word->left + word->right) / 2.0F ==
              doctest::Approx((icon->left + icon->right) / 2.0F).epsilon(0.02));
        if (previous) {
          CHECK(previous->right + 8.0F <= word->left);
        }
        previous = word;
      }
    }
  }
}

TEST_CASE("the naming box's prompts sit in its window or over the name's box, clear of both") {
  for (const std::string_view language : Languages) {
    const auto screen = screenIn("naming_box", language);
    for (const std::string_view skin : Skins) {
      CAPTURE(skin);
      CAPTURE(language);
      screen->skin(skin);
      screen->ui->show("naming_box", true);
      screen->frames(10);
      CHECK(overflowsOf(*screen->ui, "naming_box").empty());
      const auto prompts = screen->ui->elementDrawnRect("naming_box", "prompts");
      const auto panel = screen->ui->elementDrawnRect("naming_box", "panel");
      const auto name = screen->ui->elementDrawnRect("naming_box", "name-box");
      REQUIRE(prompts.has_value());
      REQUIRE(panel.has_value());
      REQUIRE(name.has_value());
      CAPTURE(prompts->top);
      CAPTURE(prompts->bottom);
      CAPTURE(prompts->right);
      const bool inPanel = inside(*prompts, *panel);
      const bool overName = apart(*prompts, *panel) && prompts->left >= name->left - 0.5F &&
                            prompts->right <= name->right + 0.5F;
      CHECK((inPanel || overName));
      CHECK(apart(*prompts, *name));
      screen->ui->hide("naming_box");
      screen->frames(1);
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

} // namespace dwe::ui
