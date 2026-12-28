// The battle's opening hides the HUD only while the anger marks show
// (ui/battle/effects/anger.lua).

#include <Ui.hpp>

#include <doctest/doctest.h>

#include <string>
#include <string_view>

#include "BattleOrders.hpp"
#include "game_pack_fixture.hpp"

namespace dwe::ui {
namespace {

constexpr std::string_view BattleScreen = "battle";

bool hudVeiled(const Ui& ui) {
  const std::string opacity = ui.styleProperty(BattleScreen, "fight", "opacity");
  return ui.elementHasClass(BattleScreen, "fight", "veiled") && opacity == "0";
}

void openWithAnger(fixture::Screen& screen) {
  Ui& ui = *screen.ui;
  ui.setSetting("battle.phase", std::string{"intro"});
  ui.setSetting("battle.intro.step", std::string{"anger"});
  ui.setSetting("battle.intro.revision", 1.0);
  ui.show(BattleScreen, true);
  screen.frames();
}

void inEverySkin(void (*play)(fixture::Screen&)) {
  for (const std::string_view skin : {"original", "ribbon", "modern", "pixel", "devvago"}) {
    CAPTURE(skin);
    fixture::Screen screen{BattleScreen, "en"};
    screen.skin(skin);
    play(screen);
  }
}

} // namespace

TEST_CASE("a battle that skips its opening at the anger marks shows its HUD, in every skin") {
  inEverySkin([](fixture::Screen& screen) {
    Ui& ui = *screen.ui;
    fixture::showBattle(ui);
    ui.hide(BattleScreen);
    screen.frames();
    for (int battle = 0; battle < 2; ++battle) {
      CAPTURE(battle);
      openWithAnger(screen);
      CHECK(hudVeiled(ui));

      ui.setSetting("battle.phase", std::string{"fight"});
      ui.setSetting("battle.intro.step", std::string{"done"});
      ui.setSetting("battle.intro.revision", 2.0);
      screen.frames();
      CHECK_FALSE(ui.elementHasClass(BattleScreen, "fight", "veiled"));
      CHECK(ui.styleProperty(BattleScreen, "fight", "opacity") == "1");
      CHECK(ui.elementShown(BattleScreen, "command-1"));
      ui.hide(BattleScreen);
      screen.frames();
    }
  });
}

TEST_CASE("the HUD shows again under the banner after the anger marks, in every skin") {
  inEverySkin([](fixture::Screen& screen) {
    Ui& ui = *screen.ui;
    openWithAnger(screen);
    CHECK(hudVeiled(ui));
    ui.setSetting("battle.intro.step", std::string{"banner"});
    ui.setSetting("battle.intro.revision", 2.0);
    screen.frames();
    CHECK_FALSE(ui.elementHasClass(BattleScreen, "fight", "veiled"));
  });
}

} // namespace dwe::ui
