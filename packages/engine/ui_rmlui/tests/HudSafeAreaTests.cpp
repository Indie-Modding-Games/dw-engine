// The HUD on a phone with a cut-out: its corners stay clear of it, in every skin and on every side
// (docs/architecture/ui.md, «The safe area»).

#include <Ui.hpp>
#include <UiMinimap.hpp>

#include <doctest/doctest.h>

#include <array>
#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

#include "BattleOrders.hpp"
#include "ScreenChecks.hpp"
#include "game_pack_fixture.hpp"

namespace dwe::ui {
namespace {

using fixture::checkInside;
using fixture::Screen;
using fixture::walkableGrid;

constexpr float Width = 1280.0F;
constexpr float Height = 720.0F;
constexpr std::array Skins{std::string_view{"original"}, std::string_view{"ribbon"},
                           std::string_view{"modern"}, std::string_view{"pixel"},
                           std::string_view{"devvago"}};
constexpr std::array Settings{std::string_view{"safe_area.left"}, std::string_view{"safe_area.top"},
                              std::string_view{"safe_area.right"},
                              std::string_view{"safe_area.bottom"}};
constexpr std::array Corners{std::string_view{"minimap"}, std::string_view{"menu-button"},
                             std::string_view{"field-clock"}, std::string_view{"field-meter-0"},
                             std::string_view{"field-pool-0-bar"}};
constexpr double CutOut = 90.0;
// As many as the battle's row holds.
constexpr int Orders = 13;

using Insets = std::array<double, 4>;
constexpr std::array CutOuts{Insets{CutOut, 0.0, 0.0, 0.0}, Insets{0.0, CutOut, 0.0, 0.0},
                             Insets{0.0, 0.0, CutOut, 0.0}, Insets{0.0, 0.0, 0.0, CutOut},
                             Insets{CutOut, CutOut, CutOut, CutOut}};

void cut(Screen& screen, const Insets& insets) {
  for (std::size_t side = 0; side < insets.size(); ++side) {
    screen.ui->setSetting(Settings.at(side), insets.at(side));
  }
  screen.frames(2);
}

void showHud(Screen& screen, std::string_view skin) {
  screen.skin(skin);
  screen.ui->setSetting("minimap", std::string{"on"});
  screen.ui->setSetting("hud.minimap_allowed", true);
  screen.ui->setSetting("hud.shown", true);
  screen.ui->setMinimap(walkableGrid(4, 2), "File City");
  screen.ui->show("hud");
  screen.ui->setSetting("hud.danger.3.visible", true);
  screen.ui->setSetting("hud.danger.3.x", 40.0);
  screen.ui->setSetting("hud.danger.3.y", 30.0);
  screen.ui->setSetting("hud.danger.revision", 1.0);
  screen.ui->setSetting("hud.revision", 1.0);
  screen.frames(30);
}

UiInspection::Rect clearOf(const Insets& insets) {
  return {.left = static_cast<float>(insets[0]),
          .top = static_cast<float>(insets[1]),
          .right = Width - static_cast<float>(insets[2]),
          .bottom = Height - static_cast<float>(insets[3])};
}

std::string orderId(int order) {
  return "command-" + std::to_string(order);
}

// Every order's icon moves as the first one does, though a skin gives the icons a margin.
void checkOrdersTogether(const Ui& ui, const std::vector<UiInspection::Rect>& whole) {
  const float first = ui.elementRect("battle", orderId(0)).value().left - whole.front().left;
  for (int order = 0; order < Orders; ++order) {
    CAPTURE(order);
    const float moved = ui.elementRect("battle", orderId(order)).value().left -
                        whole.at(static_cast<std::size_t>(order)).left;
    CHECK(moved == doctest::Approx(first).epsilon(0.01));
  }
}

std::vector<UiInspection::Rect> ordersOf(const Ui& ui) {
  std::vector<UiInspection::Rect> rects;
  for (int order = 0; order < Orders; ++order) {
    REQUIRE(ui.elementShown("battle", orderId(order)));
    rects.push_back(ui.elementRect("battle", orderId(order)).value());
  }
  return rects;
}

void checkBattleClear(const Ui& ui, const Insets& insets) {
  CAPTURE(insets);
  std::vector<std::string> pieces{"command-name", "partner-panel", "prompts"};
  for (int order = 0; order < Orders; ++order) {
    pieces.push_back(orderId(order));
  }
  for (const std::string& piece : pieces) {
    CAPTURE(piece);
    for (const UiInspection::Rect& part : ui.drawnRectsOf("battle", piece)) {
      checkInside(part, clearOf(insets));
    }
  }
}

// The corners the skin shows: a hidden one keeps the box it had.
std::vector<UiInspection::Rect> cornersOf(const Ui& ui) {
  std::vector<UiInspection::Rect> rects;
  for (const std::string_view corner : Corners) {
    if (ui.elementShown("hud", corner)) {
      rects.push_back(ui.elementRect("hud", corner).value());
    }
  }
  return rects;
}

} // namespace

TEST_CASE("the HUD's corners stay clear of a cut-out on any side, in every skin") {
  for (const std::string_view skin : Skins) {
    CAPTURE(skin);
    Screen screen{"hud", "en"};
    showHud(screen, skin);
    const auto whole = cornersOf(*screen.ui);
    REQUIRE(whole.size() >= 3);
    const auto mark = screen.ui->elementRect("hud", "field-danger-3");
    REQUIRE(mark.has_value());
    for (const Insets& insets : CutOuts) {
      CAPTURE(insets);
      cut(screen, insets);
      CHECK(cornersOf(*screen.ui) != whole);
      const auto drawn = screen.ui->drawnRectsIn("hud");
      REQUIRE(drawn.size() >= whole.size());
      for (const UiInspection::Rect& piece : drawn) {
        CAPTURE(piece.left);
        CAPTURE(piece.top);
        checkInside(piece, clearOf(insets));
      }
      // A mark over an actor follows the picture, which fills the window.
      CHECK(screen.ui->elementRect("hud", "field-danger-3") == mark);
    }
    cut(screen, {});
    CHECK(cornersOf(*screen.ui) == whole);
  }
}

TEST_CASE("the original's clock and bars slide right out past a cut-out") {
  Screen screen{"hud", "en"};
  showHud(screen, "original");
  cut(screen, {CutOut, 0.0, CutOut, 0.0});
  screen.ui->setSetting("hud.shown", false);
  screen.ui->setSetting("hud.revision", 2.0);
  screen.frames(30);
  CHECK(screen.ui->elementRect("hud", "field-clock").value().right <= 0.0F);
  CHECK(screen.ui->elementRect("hud", "field-meter-0").value().left >= Width);
  screen.ui->setSetting("hud.shown", true);
  screen.ui->setSetting("hud.revision", 3.0);
  screen.frames(30);
  CHECK(screen.ui->elementRect("hud", "field-clock").value().left >= static_cast<float>(CutOut));
}

TEST_CASE("the battle's orders, bars and hints stay clear of a cut-out in every skin") {
  for (const std::string_view skin : Skins) {
    CAPTURE(skin);
    Screen screen{"battle", "en"};
    screen.skin(skin);
    fixture::showBattle(*screen.ui, Orders);
    screen.frames(30);
    const auto whole = ordersOf(*screen.ui);
    for (const Insets& insets : CutOuts) {
      cut(screen, insets);
      checkBattleClear(*screen.ui, insets);
      checkOrdersTogether(*screen.ui, whole);
    }
  }
}

TEST_CASE("a skin changed with a cut-out keeps its own corners clear of it") {
  const auto changed = [] {
    Screen screen{"hud", "en"};
    showHud(screen, "pixel");
    cut(screen, {CutOut, 0.0, CutOut, 0.0});
    screen.skin("modern");
    screen.frames(3);
    return cornersOf(*screen.ui);
  }();
  Screen fresh{"hud", "en"};
  showHud(fresh, "modern");
  cut(fresh, {CutOut, 0.0, CutOut, 0.0});
  CHECK(changed == cornersOf(*fresh.ui));
}

} // namespace dwe::ui
