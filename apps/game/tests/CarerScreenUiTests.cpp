#include <PlatformEvents.hpp>
#include <Ui.hpp>

#include <doctest/doctest.h>

#include <string>
#include <string_view>

#include "GamePackUi.hpp"
#include "core/skins/SkinTestContent.hpp"

namespace dwe::app {
namespace {

constexpr std::string_view CarerMenu = "pause_menu";
constexpr std::string_view CarerScreen = "care_achievements";
constexpr std::string_view CalendarScreen = "calendar";

void click(ui::Ui& ui, std::string_view document, std::string_view element) {
  const auto point = ui.elementCenter(document, element);
  REQUIRE(point.has_value());
  static_cast<void>(ui.handleEvent(platform::MouseMoved{.x = point->x, .y = point->y}));
  static_cast<void>(ui.handleEvent(
      platform::MouseButtonChanged{.button = platform::MouseButton::Left, .down = true}));
  static_cast<void>(ui.handleEvent(
      platform::MouseButtonChanged{.button = platform::MouseButton::Left, .down = false}));
  ui.update();
}

void offerCarer(ui::Ui& ui, bool kit) {
  ui.setSetting("poop_care.on", true);
  ui.setSetting("poop_care.kit", kit);
  ui.setSetting("poop_care.score", 40.0);
  ui.setSetting("poop_care.level", std::string{"poop_care.level.novice"});
  ui.setSetting("poop_care.level_from", 0.0);
  ui.setSetting("poop_care.level_next", 100.0);
  ui.setSetting("poop_care.streak", 2.0);
  ui.setSetting("poop_care.streak_next", 3.0);
  ui.setSetting("poop_care.next_reward.level", std::string{"poop_care.level.apprentice"});
  ui.setSetting("poop_care.next_reward.count", 1.0);
  ui.setSetting("poop_care.next_reward.0.name", std::string{"poop_care.level.master"});
  ui.setSetting("poop_care.next_reward.0.count", 2.0);
  ui.setSetting("poop_care.next_reward.gifts", 1.0);
  ui.setSetting("poop_care.next_reward.happiness", 5.0);
  ui.setSetting("poop_care.next_reward.bag_size", 0.0);
  ui.setSetting("poop_care.next_reward.title", false);
}

struct CarerUi : test::GamePackUi {
  CarerUi() : GamePackUi{"en"} {
    load(CarerMenu, "ui/pause_menu/document");
    load(CarerScreen, "ui/care_achievements/document");
  }

  void carer(bool kit) const { offerCarer(*ui, kit); }
};

} // namespace

TEST_CASE("the pause menu's Carer entry shows only with the poop kit") {
  CarerUi menu;
  menu.carer(false);
  menu.ui->show(CarerMenu, true);
  menu.ui->update();
  CHECK(menu.ui->elementHasClass(CarerMenu, "open-carer", "hidden"));

  menu.ui->show(CarerMenu, false);
  menu.carer(true);
  menu.ui->show(CarerMenu, true);
  menu.ui->update();
  CHECK_FALSE(menu.ui->elementHasClass(CarerMenu, "open-carer", "hidden"));
  click(*menu.ui, CarerMenu, "open-carer");
  CHECK(menu.ui->isVisible(CarerScreen));
}

TEST_CASE("the field menu's third row is Carer and Calendar, and Calendar first without the kit") {
  // The skins lay the rows out, and they need the images of the disc.
  const testing::Content menu{testing::DiscArt::Extracted};
  menu.load(CarerMenu);
  REQUIRE(menu.ui->setSkin("original").has_value());
  const auto place = [&menu](std::string_view entry) {
    const auto rect = menu.ui->elementRect(CarerMenu, entry);
    REQUIRE(rect.has_value());
    return *rect;
  };
  offerCarer(*menu.ui, true);
  menu.ui->show(CarerMenu, true);
  menu.ui->update();
  CHECK(place("open-carer").left == place("praise").left);
  CHECK(place("open-calendar").left == place("scold").left);
  CHECK(place("open-calendar").top == place("open-carer").top);
  CHECK(place("open-calendar").top > place("sleep").bottom);

  menu.ui->hide(CarerMenu);
  offerCarer(*menu.ui, false);
  menu.ui->show(CarerMenu, true);
  menu.ui->update();
  CHECK(place("open-calendar").left == place("praise").left);
}

TEST_CASE("the field menu's Calendar entry opens the calendar without the poop kit") {
  CarerUi menu;
  menu.load(CalendarScreen, "ui/calendar/document");
  menu.carer(false);
  menu.ui->show(CarerMenu, true);
  menu.ui->update();
  click(*menu.ui, CarerMenu, "open-calendar");
  CHECK(menu.ui->isVisible(CalendarScreen));
}

TEST_CASE("the carer screen opens on the level, the next reward and the clean streak") {
  CarerUi screen;
  screen.carer(true);
  screen.ui->show(CarerScreen, true);
  screen.ui->update();
  CHECK(screen.ui->elementHasClass(CarerScreen, "tab-carer", "selected"));
  CHECK(screen.ui->elementText(CarerScreen, "ach-name-0") == "Novice");
  CHECK(screen.ui->elementText(CarerScreen, "ach-count-0") == "40/100");
  CHECK_FALSE(screen.ui->elementHasClass(CarerScreen, "ach-row-0", "locked"));
  CHECK(screen.ui->elementText(CarerScreen, "ach-name-1") == "Next reward");
  CHECK(screen.ui->elementText(CarerScreen, "ach-count-1") == "Apprentice");
  CHECK(screen.ui->elementText(CarerScreen, "ach-name-2") == "Clean streak");
  CHECK(screen.ui->elementText(CarerScreen, "ach-count-2") == "2/3");
  CHECK(screen.ui->elementText(CarerScreen, "ach-name-3") == "Master Carer");
  CHECK(screen.ui->elementHasClass(CarerScreen, "ach-row-3", "locked"));
  CHECK_FALSE(screen.ui->elementShown(CarerScreen, "ach-row-4"));
}

TEST_CASE("an achievement's card names its reward") {
  CarerUi screen;
  screen.carer(true);
  screen.ui->setSetting("poop_care.achievement.count", 1.0);
  screen.ui->setSetting("poop_care.achievement.0.id", std::string{"first_scoop"});
  screen.ui->setSetting("poop_care.achievement.0.held", false);
  screen.ui->setSetting("poop_care.achievement.0.partner", false);
  screen.ui->setSetting("poop_care.achievement.0.reward.count", 0.0);
  screen.ui->setSetting("poop_care.achievement.0.reward.gifts", 0.0);
  screen.ui->setSetting("poop_care.achievement.0.reward.bits", 50.0);
  screen.ui->setSetting("poop_care.achievement.0.reward.happiness", 2.0);
  screen.ui->show(CarerScreen, true);
  screen.ui->update();
  click(*screen.ui, CarerScreen, "tab-player");
  CHECK(screen.ui->elementText(CarerScreen, "detail-origin") ==
        "Reward: 50 bits, +2 happiness for your partner");
}

} // namespace dwe::app
