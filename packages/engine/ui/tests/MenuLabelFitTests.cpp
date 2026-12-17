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

void publishShop(UiFrame& ui, std::string_view language, std::string_view phase, int rows = 8) {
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

// Each of the shop's eight rows sets its price apart from its name, in one column inside the row.
void checkPriceColumn(const UiInspection& ui) {
  std::optional<float> priceRight;
  for (int slot = 1; slot <= 8; ++slot) {
    CAPTURE(slot);
    const auto name = ui.elementDrawnRect("shop_menu", std::format("row-{}-name", slot));
    const auto price = ui.elementDrawnRect("shop_menu", std::format("row-{}-price", slot));
    const auto row = ui.elementDrawnRect("shop_menu", std::format("row-{}", slot));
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
}

// The field menu's words of each row stay apart from their neighbours' on the same line.
void checkFieldMenuWordsApart(const UiInspection& ui) {
  constexpr float MinGap = 3.0F;
  constexpr std::array<std::array<std::string_view, 3>, 2> Rows{
      {{"open-items", "open-partner", "open-player"}, {"praise", "scold", "sleep"}}};
  for (const auto& row : Rows) {
    for (std::size_t index = 1; index < row.size(); ++index) {
      CAPTURE(row[index]);
      const auto left = ui.elementDrawnRect("pause_menu", std::format("{}-text", row[index - 1]));
      const auto right = ui.elementDrawnRect("pause_menu", std::format("{}-text", row[index]));
      REQUIRE(left.has_value());
      REQUIRE(right.has_value());
      if (left->top < right->bottom && right->top < left->bottom) {
        CHECK(left->right + MinGap <= right->left);
      }
    }
  }
}

// The field menu in a window of a size, in every skin and both fonts.
void checkFieldMenuAt(Screen& screen, int width, int height) {
  for (const std::string_view skin : Skins) {
    for (const std::string_view font : {"original", "modern"}) {
      CAPTURE(skin);
      CAPTURE(font);
      screen.ui->resize(width, height);
      screen.skin(skin);
      screen.ui->setTextFont(*dwe::ui::textFontNamed(font));
      screen.ui->setSetting("text_font", std::string{font});
      screen.ui->show("pause_menu", true);
      screen.frames(40);
      REQUIRE(screen.ui->elementHasClass("pause_menu", "panel", "on-main"));
      checkFieldMenuWordsApart(*screen.ui);
      screen.ui->hide("pause_menu");
      screen.frames(1);
    }
  }
}

} // namespace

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
      checkPriceColumn(*screen->ui);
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

namespace {

void checkFieldMenuWords(std::size_t part) {
  for (const std::string_view language : testlang::shippedLanguagesPart(part, 2)) {
    CAPTURE(language);
    const auto screen = screenIn("pause_menu", language, true);
    // The original's bitmap font keeps its size in a small window, a co-op guest's.
    for (const auto [width, height] : {std::pair{960, 540}, {1280, 720}, {1920, 1080}}) {
      CAPTURE(width);
      checkFieldMenuAt(*screen, width, height);
    }
  }
}

} // namespace

TEST_CASE(
    "the field menu's words stay apart from their neighbours' in every skin and language (part 1)") {
  checkFieldMenuWords(0);
}

TEST_CASE(
    "the field menu's words stay apart from their neighbours' in every skin and language (part 2)") {
  checkFieldMenuWords(1);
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

} // namespace dwe::ui::labelfit
