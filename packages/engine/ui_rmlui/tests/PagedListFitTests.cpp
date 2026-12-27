// The lists with page buttons stay whole inside the window with several pages of the longest texts:
// the shop's ran past the bottom edge, its prompts cut (#578).

#include <Ui.hpp>

#include <doctest/doctest.h>

#include <array>
#include <cstddef>
#include <format>
#include <ostream>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

#include "LabelFitFixture.hpp"
#include "ScreenChecks.hpp"

namespace dwe::ui::labelfit {

namespace {

constexpr int Entries = 20;

struct WindowSize {
  int width = 0;
  int height = 0;

  friend std::ostream& operator<<(std::ostream& stream, const WindowSize& size) {
    return stream << size.width << "x" << size.height;
  }
};

// 16:9, 4:3, 16:10, a phone lying down, and the reported window.
constexpr std::array Windows{
    WindowSize{.width = 1280, .height = 720}, WindowSize{.width = 1024, .height = 768},
    WindowSize{.width = 1280, .height = 800}, WindowSize{.width = 2400, .height = 1080},
    WindowSize{.width = 1272, .height = 720},
};

struct ShopView {
  std::string_view mode;
  std::string_view phase;
  bool extras = false;

  friend std::ostream& operator<<(std::ostream& stream, const ShopView& view) {
    return stream << view.mode << ", " << view.phase << (view.extras ? ", with extras" : "");
  }
};

constexpr std::array ShopViews{
    ShopView{.mode = "buy", .phase = "list"},
    ShopView{.mode = "sell", .phase = "list"},
    ShopView{.mode = "sell", .phase = "description"},
    ShopView{.mode = "buy", .phase = "list", .extras = true},
    ShopView{.mode = "sell", .phase = "list", .extras = true},
};

std::string keyAt(const std::vector<Text>& texts, int index, std::string_view fallback) {
  return texts.empty() ? std::string{fallback}
                       : texts[static_cast<std::size_t>(index) % texts.size()].key;
}

void bump(Ui& ui, std::string_view name) {
  const UiValue last = ui.setting(name);
  const double* number = std::get_if<double>(&last);
  ui.setSetting(name, number != nullptr ? *number + 1.0 : 1.0);
}

void publishShop(Ui& ui, std::string_view language, const ShopView& view) {
  const std::vector<Text> names = longestTexts(language, "item_names.", 8);
  ui.setSetting("shop_extras", view.extras);
  ui.setSetting("shop.money", 99999.0);
  ui.setSetting("shop.bits_shown", true);
  ui.setSetting("shop.mode", std::string{view.mode});
  ui.setSetting("shop.line_key", std::string{"shop.sell"});
  ui.setSetting("shop.rows", static_cast<double>(Entries));
  for (int row = 0; row < Entries; ++row) {
    const std::string prefix = std::format("shop.row.{}.", row);
    ui.setSetting(prefix + "name", keyAt(names, row, "shop.buy"));
    ui.setSetting(prefix + "price", 99999.0);
    ui.setSetting(prefix + "count", 99.0);
    ui.setSetting(prefix + "owned", 99.0);
    ui.setSetting(prefix + "enabled", true);
    ui.setSetting(prefix + "description", std::string{"shop.buy"});
  }
  ui.setSetting("shop.described", view.phase == "description" ? 0.0 : -1.0);
  ui.setSetting("shop.phase", std::string{view.phase});
  bump(ui, "shop.revision");
}

void checkShown(const UiInspection& ui, std::string_view document, std::string_view id,
                const Ui::Rect& window) {
  if (!ui.elementShown(document, id)) {
    return;
  }
  CAPTURE(id);
  const auto drawn = ui.elementDrawnRect(document, id);
  REQUIRE(drawn.has_value());
  fixture::checkInside(*drawn, window);
}

void checkApart(const UiInspection& ui, std::string_view one, std::string_view other) {
  if (!ui.elementShown("shop_menu", one) || !ui.elementShown("shop_menu", other)) {
    return;
  }
  CAPTURE(one);
  CAPTURE(other);
  // A quarter of a pixel in on each side: two boxes that share an edge do not overlap.
  constexpr float Rounding = 0.25F;
  Ui::Rect first = *ui.elementDrawnRect("shop_menu", one);
  first.left += Rounding;
  first.right -= Rounding;
  first.top += Rounding;
  first.bottom -= Rounding;
  const Ui::Rect second = *ui.elementDrawnRect("shop_menu", other);
  INFO(one, " x ", first.left, "-", first.right, " y ", first.top, "-", first.bottom);
  INFO(other, " x ", second.left, "-", second.right, " y ", second.top, "-", second.bottom);
  CHECK(apart(first, second));
}

void checkShop(const UiInspection& ui, const WindowSize& size) {
  const Ui::Rect window = fixture::windowOf(size.width, size.height);
  for (const std::string_view id :
       {"panel", "bits-box", "row-1", "row-8", "page", "previous", "next-page", "list-back",
        "prompts", "description", "list-description"}) {
    checkShown(ui, "shop_menu", id, window);
  }
  for (const std::string_view row : {"row-8", "page", "previous", "next-page"}) {
    checkApart(ui, row, "list-back");
    checkApart(ui, row, "list-description");
  }
  checkApart(ui, "row-8", "previous");
  checkApart(ui, "previous", "page");
  checkApart(ui, "page", "next-page");
  checkApart(ui, "list-back", "prompts");
  checkApart(ui, "list-description", "list-back");
  checkApart(ui, "list-description", "prompts");
  checkApart(ui, "bits-box", "panel");
  for (const std::string_view part : {"row-8", "previous", "next-page", "list-back", "prompts"}) {
    checkApart(ui, "description", part);
  }
  CHECK(overflowsOf(ui, "shop_menu").empty());
}

void checkShopIn(std::string_view language, const WindowSize& size) {
  const auto screen = screenIn("shop_menu", language, true);
  screen->ui->resize(size.width, size.height);
  for (const std::string_view skin : Skins) {
    screen->skin(skin);
    for (const ShopView& view : ShopViews) {
      CAPTURE(language);
      CAPTURE(size);
      CAPTURE(skin);
      CAPTURE(view);
      publishShop(*screen->ui, language,
                  {.mode = view.mode, .phase = "list", .extras = view.extras});
      screen->ui->show("shop_menu");
      screen->frames(10);
      publishShop(*screen->ui, language, view);
      screen->frames(30);
      checkShop(*screen->ui, size);
      screen->ui->hide("shop_menu");
      screen->frames(1);
    }
  }
}

void publishPlaces(Ui& ui, std::string_view language) {
  const std::vector<Text> names = longestTexts(language, "item_names.", 8);
  ui.setSetting("fishing_baits", static_cast<double>(Entries));
  ui.setSetting("exploration_places", static_cast<double>(Entries));
  ui.setSetting("exploration_story", -1.0);
  for (int entry = 0; entry < Entries; ++entry) {
    const std::string name = keyAt(names, entry, "fishing.bait.title");
    ui.setSetting(std::format("fishing_bait_name.{}", entry), name);
    ui.setSetting(std::format("fishing_bait_count.{}", entry), 99.0);
    ui.setSetting(std::format("exploration_place_name.{}", entry), name);
    ui.setSetting(std::format("exploration_place_map.{}", entry), std::string{"MAP00"});
  }
}

void publishSaves(Ui& ui) {
  ui.setSetting("save.slots.mode", std::string{"continue"});
  ui.setSetting("save.slots", static_cast<double>(Entries));
  for (int entry = 0; entry < Entries; ++entry) {
    ui.setSetting(std::format("save.slot.{}.kind", entry), std::string{"slot"});
    ui.setSetting(std::format("save.slot.{}.number", entry), static_cast<double>(entry + 1));
  }
}

void checkPagedList(std::string_view document, std::string_view language) {
  const auto screen = screenIn(document, language, true);
  publishPlaces(*screen->ui, language);
  publishSaves(*screen->ui);
  for (const WindowSize& size : Windows) {
    screen->ui->resize(size.width, size.height);
    for (const std::string_view skin : Skins) {
      CAPTURE(document);
      CAPTURE(language);
      CAPTURE(size);
      CAPTURE(skin);
      screen->skin(skin);
      screen->ui->show(document, true);
      screen->frames(20);
      for (const std::string_view id : {"panel", "title", "page", "previous", "next", "next-page",
                                        "none", "stay", "back", "prompts"}) {
        checkShown(*screen->ui, document, id, fixture::windowOf(size.width, size.height));
      }
      screen->ui->hide(document);
      screen->frames(1);
    }
  }
}

} // namespace

TEST_CASE("the shop with several pages stays inside the window in every skin and window (#578)") {
  for (const std::string_view language : {"es", "vi", "ja"}) {
    for (const WindowSize& size : Windows) {
      checkShopIn(language, size);
    }
  }
}

TEST_CASE("the shop with several pages stays inside the window in every language (#578)") {
  for (const std::string_view language : Languages) {
    checkShopIn(language, Windows.front());
  }
}

TEST_CASE("the shop's help box at the window's foot shows only with a text") {
  const auto screen = screenIn("shop_menu", "es");
  screen->ui->resize(1832, 997);
  for (const std::string_view skin : Skins) {
    screen->skin(skin);
    for (const std::string_view phase : {"talk", "choice", "list", "description", "amount"}) {
      CAPTURE(skin);
      CAPTURE(phase);
      publishShop(*screen->ui, "es", {.mode = "buy", .phase = phase});
      screen->ui->show("shop_menu");
      screen->frames(20);
      CHECK(screen->ui->elementShown("shop_menu", "description") == (phase == "description"));
      screen->ui->hide("shop_menu");
      screen->frames(1);
    }
  }
}

TEST_CASE("the other lists with page buttons stay inside the window in every skin and window") {
  for (const std::string_view document : {"fishing_bait", "destination_choice", "save_slots"}) {
    for (const std::string_view language : {"es", "vi", "ja"}) {
      checkPagedList(document, language);
    }
  }
}

} // namespace dwe::ui::labelfit
