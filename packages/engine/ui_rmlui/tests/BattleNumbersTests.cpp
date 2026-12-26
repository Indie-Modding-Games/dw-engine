// The battle's floating numbers in every skin: a number is read next to its fighter, so it steps
// aside for the HUD only a little (ui/battle/effects/damage.lua).

#include <Ui.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <format>
#include <string>
#include <string_view>

#include "BattleOrders.hpp"
#include "game_pack_fixture.hpp"

namespace dwe::ui {
namespace {

constexpr std::string_view Battle = "battle";
constexpr std::array<std::string_view, 4> NumberSkins{"original", "modern", "pixel", "devvago"};
// Two digits' width, and what the layout rounds.
constexpr double Reach = 48.0;
constexpr double Rounding = 2.0;

struct Spot {
  double x = 0.0;
  double y = 0.0;
};

void showFighters(Ui& ui) {
  ui.setSetting("battle.fighter.count", 2.0);
  for (int index = 0; index < 2; ++index) {
    const std::string prefix = std::format("battle.fighter.{}.", index);
    ui.setSetting(prefix + "hp", 700.0);
    ui.setSetting(prefix + "max_hp", 800.0);
  }
}

// `count` poison numbers of one fighter whose feet show at `feet`, in percent of the window, each
// one 4 pixels of the original further right and down.
void showNumbers(Ui& ui, Spot feet, int count, int revision) {
  std::string numbers;
  for (int index = 0; index < count; ++index) {
    numbers +=
        std::format("{:.1f} {:.1f} {} {} 24 12 0 ", feet.x, feet.y, index * 4, (index * 4) - 8);
  }
  ui.setSetting("battle.damage.numbers", numbers);
  ui.setSetting("battle.damage.revision", static_cast<double>(revision));
}

// How far, across plus down, the farthest number is drawn from its place over the feet. The box
// leaves out the number's own offset, which is a transform.
double farthest(Ui& ui, Spot feet, int count, Spot window) {
  double most = 0.0;
  for (int index = 0; index < count; ++index) {
    const auto digit = ui.elementRect(Battle, std::format("dd-{}-0", index));
    REQUIRE(digit.has_value());
    const double x = feet.x * window.x / 100.0;
    const double y = feet.y * window.y / 100.0;
    most = std::max(most, std::abs(digit->left - x) + std::abs(digit->top - y));
  }
  return most;
}

} // namespace

TEST_CASE("a battle's number stays by its fighter wherever the HUD is, in every skin") {
  for (const std::string_view skin : NumberSkins) {
    for (const Spot window : {Spot{.x = 1280, .y = 720}, Spot{.x = 960, .y = 720}}) {
      fixture::Screen screen{Battle, "es"};
      screen.skin(skin);
      Ui& ui = *screen.ui;
      ui.resize(static_cast<int>(window.x), static_cast<int>(window.y));
      showFighters(ui);
      fixture::showBattle(ui, 4);
      screen.frames();
      int revision = 0;
      for (const int count : {1, 4}) {
        for (double x = 5.0; x <= 90.0; x += 5.0) {
          for (double y = 10.0; y <= 95.0; y += 5.0) {
            const Spot feet{.x = x, .y = y};
            showNumbers(ui, feet, count, ++revision);
            screen.frames(2);
            const double away = farthest(ui, feet, count, window);
            CAPTURE(skin);
            CAPTURE(window.x);
            CAPTURE(count);
            CAPTURE(x);
            CAPTURE(y);
            CHECK(away <= Reach + Rounding);
          }
        }
      }
    }
  }
}

} // namespace dwe::ui
