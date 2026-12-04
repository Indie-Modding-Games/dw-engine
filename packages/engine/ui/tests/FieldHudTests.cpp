#include <dwe/assets/file_system.hpp>
#include <dwe/assets/image.hpp>
#include <dwe/assets/virtual_file_system.hpp>
#include <dwe/core/log.hpp>
#include <dwe/input/action_map.hpp>
#include <dwe/input/input_state.hpp>
#include <dwe/input/keys.hpp>
#include <dwe/localization/catalog.hpp>
#include <dwe/ui/ui.hpp>
#include <dwe/ui/ui_addon.hpp>
#include <dwe/ui/ui_contract.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <filesystem>
#include <format>
#include <fstream>
#include <iterator>
#include <limits>
#include <memory>
#include <ranges>
#include <regex>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <variant>
#include <vector>

#include "UiTestFixture.hpp"

namespace dwe::ui::uitest {

TEST_CASE("the HUD's menu button asks the game to open the menu and names the key that does it") {
  Content content;
  auto ui = createUi(content.mount());
  input::InputState input{input::defaultActionMap()};
  REQUIRE(ui->loadDocument("hud", idOf("ui/hud/document")));
  // The button shows with the rest of the HUD (hud.shown).
  ui->setSetting("hud.shown", true);
  ui->show("hud");
  ui->update();
  CHECK(ui->elementText("hud", "prompt-menu").contains(">Tab<"));
  CHECK(click(*ui, input, "hud", "menu-button"));
  CHECK(commandNames(*ui) == std::vector<std::string>{"open_menu"});
  // A gamepad names its own button.
  input.handle(platform::GamepadConnected{
      .id = Pad, .family = platform::GamepadFamily::Xbox, .name = "pad"});
  press(*ui, input, GamepadButton::South);
  CHECK(ui->elementText("hud", "prompt-menu") != "Tab");
}

namespace {

// One field bar of the hud.* contract (apps/docs/architecture/ui.md#field-status), with its mood as
// the game publishes it (packages/screens: meterMoodOf): low below the middle of its range.
void setFieldMeter(Ui& ui, int index, double value, double minimum, double maximum) {
  const std::string base = "hud.meter." + std::to_string(index) + ".";
  ui.setSetting(base + "value", value);
  ui.setSetting(base + "min", minimum);
  ui.setSetting(base + "max", maximum);
  ui.setSetting(base + "two_tone", true);
  ui.setSetting(base + "mood", std::string{value < (minimum + maximum) / 2 ? "low" : "high"});
}

} // namespace

TEST_CASE(
    "the HUD draws the field status on each revision, with the bars' low half marked as the original's icons") {
  Content content;
  auto ui = createUi(content.mount());
  REQUIRE(ui->loadDocument("hud", idOf("ui/hud/document")));
  ui->show("hud");
  ui->update();
  CHECK_FALSE(ui->elementHasClass("hud", "field-status", "shown"));

  ui->setSetting("hud.shown", true);
  ui->setSetting("hud.clock.hour", 7.0);
  ui->setSetting("hud.clock.minute", 5.0);
  // Happiness from -100 to 100 and discipline from 0 to 100: the middle is 0 and 50
  // (partner_impl.c: renderStatusBars swaps the happiness face below 0 and the discipline icon
  // below 50).
  setFieldMeter(*ui, 0, -1.0, -100.0, 100.0);
  setFieldMeter(*ui, 1, 50.0, 0.0, 100.0);
  bumpFieldRevision(*ui);
  CHECK(ui->elementHasClass("hud", "field-status", "shown"));
  CHECK(ui->elementText("hud", "field-time") == "07:05");
  CHECK(ui->elementHasClass("hud", "field-meter-0", "low"));
  CHECK_FALSE(ui->elementHasClass("hud", "field-meter-1", "low"));
  // Two tones: discipline 50 fills the first colour and none of the second.
  CHECK(ui->styleProperty("hud", "field-meter-1-fill", "width") == "100%");
  CHECK(ui->styleProperty("hud", "field-meter-1-high", "width") == "0%");

  setFieldMeter(*ui, 0, 0.0, -100.0, 100.0);
  setFieldMeter(*ui, 1, 49.0, 0.0, 100.0);
  bumpFieldRevision(*ui);
  CHECK_FALSE(ui->elementHasClass("hud", "field-meter-0", "low"));
  CHECK(ui->elementHasClass("hud", "field-meter-1", "low"));

  // Only the revision redraws: a value alone changes nothing until the game bumps it.
  ui->setSetting("hud.shown", false);
  ui->update();
  CHECK(ui->elementHasClass("hud", "field-status", "shown"));
  bumpFieldRevision(*ui);
  CHECK_FALSE(ui->elementHasClass("hud", "field-status", "shown"));

  // A skin switch redraws too, without a new revision: the new skin may change how the bars fill
  // (pips).
  ui->setSetting("hud.shown", true);
  ui->setSetting("hud.clock.minute", 6.0);
  ui->setSetting("ui_skin", std::string{"another"});
  ui->update();
  CHECK(ui->elementHasClass("hud", "field-status", "shown"));
  CHECK(ui->elementText("hud", "field-time") == "07:06");
}

TEST_CASE(
    "the field bars fill both tones by the value's place in each half, and only whole pips with pips") {
  Content content;
  auto ui = createUi(content.mount());
  REQUIRE(ui->loadDocument("hud", idOf("ui/hud/document")));
  ui->show("hud");
  // Without pips the second tone fills its part of the upper half: happiness 30 of 0 to 100 is 30
  // %, discipline 70 of 50 to 100 is 40 %.
  setFieldMeter(*ui, 0, 30.0, -100.0, 100.0);
  setFieldMeter(*ui, 1, 70.0, 0.0, 100.0);
  bumpFieldRevision(*ui);
  CHECK(ui->styleProperty("hud", "field-meter-0-fill", "width") == "100%");
  CHECK(ui->styleProperty("hud", "field-meter-0-high", "width") == "30%");
  CHECK(ui->styleProperty("hud", "field-meter-1-fill", "width") == "100%");
  CHECK(ui->styleProperty("hud", "field-meter-1-high", "width") == "40%");
  // In the lower half the first tone fills part of its half and the second none.
  setFieldMeter(*ui, 1, 10.0, 0.0, 100.0);
  bumpFieldRevision(*ui);
  CHECK(ui->styleProperty("hud", "field-meter-1-fill", "width") == "20%");
  CHECK(ui->styleProperty("hud", "field-meter-1-high", "width") == "0%");
}

TEST_CASE("a field bar laid out in pips fills in whole pips of the original's 25, rounding down") {
  // A skin that lays the bars out as the original does (skin.yaml layout: hud: bars: pips;
  // apps/docs/architecture/ui.md#field-status).
  Content content;
  content.add("ui/skins/stepped/skin.yaml", "id: stepped\nname: ui_skin.stepped\nextends: modern\n"
                                            "layout:\n  hud: {bars: pips}\n");
  auto ui = createUi(content.mount());
  useSkin(*ui, "stepped");
  REQUIRE(ui->loadDocument("hud", idOf("ui/hud/document")));
  ui->show("hud");
  // Happiness 30: the upper half's 25 pips are 4 points each, so 7 of them (28 %); -97 is no pip of
  // the lower half (partner_impl.c: renderStatusBars).
  setFieldMeter(*ui, 0, 30.0, -100.0, 100.0);
  // Discipline 31: 2 points a pip, 15 pips of the lower half (60 %), none of the upper.
  setFieldMeter(*ui, 1, 31.0, 0.0, 100.0);
  bumpFieldRevision(*ui);
  CHECK(ui->styleProperty("hud", "field-meter-0-fill", "width") == "100%");
  CHECK(ui->styleProperty("hud", "field-meter-0-high", "width") == "28%");
  CHECK(ui->styleProperty("hud", "field-meter-1-fill", "width") == "60%");
  CHECK(ui->styleProperty("hud", "field-meter-1-high", "width") == "0%");
  setFieldMeter(*ui, 0, -97.0, -100.0, 100.0);
  bumpFieldRevision(*ui);
  CHECK(ui->styleProperty("hud", "field-meter-0-fill", "width") == "0%");
  CHECK(ui->styleProperty("hud", "field-meter-0-high", "width") == "0%");
}

TEST_CASE("the field clock shows the night and the part of the day the game publishes") {
  Content content;
  auto ui = createUi(content.mount());
  REQUIRE(ui->loadDocument("hud", idOf("ui/hud/document")));
  ui->show("hud");
  // The game decides them (packages/screens: isNightHour, dayPhaseOf); the HUD only draws them.
  for (const auto& [hour, phase] :
       {std::pair{0.0, "night"}, std::pair{6.0, "morning"}, std::pair{9.0, "day"},
        std::pair{15.0, "late"}, std::pair{17.0, "night"}}) {
    CAPTURE(hour);
    const bool night = std::string_view{phase} == "night";
    ui->setSetting("hud.clock.hour", hour);
    ui->setSetting("hud.clock.night", night);
    ui->setSetting("hud.clock.phase", std::string{phase});
    bumpFieldRevision(*ui);
    CHECK(ui->elementHasClass("hud", "field-clock", "night") == night);
    CHECK(ui->elementHasClass("hud", "minimap-phase", std::string{"phase-"} + phase));
  }
}

TEST_CASE("the field clock tells the game time in digits as HH:MM while the option is on") {
  Content content;
  auto ui = createUi(content.mount());
  REQUIRE(ui->loadDocument("hud", idOf("ui/hud/document")));
  ui->show("hud");
  ui->update();
  // On before the game says anything (digital_time, on by default).
  CHECK(ui->elementHasClass("hud", "field-clock", "digital"));
  for (const auto& [hour, minute, text] :
       {std::tuple{0.0, 0.0, "00:00"}, std::tuple{8.0, 54.0, "08:54"},
        std::tuple{13.0, 5.0, "13:05"}, std::tuple{23.0, 59.0, "23:59"}}) {
    CAPTURE(text);
    ui->setSetting("hud.clock.hour", hour);
    ui->setSetting("hud.clock.minute", minute);
    bumpFieldRevision(*ui);
    CHECK(ui->elementText("hud", "field-time") == text);
  }
  ui->setSetting("digital_time", false);
  ui->update();
  CHECK_FALSE(ui->elementHasClass("hud", "field-clock", "digital"));
  // The time still follows the clock, ready for the option to come back on.
  ui->setSetting("hud.clock.minute", 58.0);
  bumpFieldRevision(*ui);
  CHECK(ui->elementText("hud", "field-time") == "23:58");
  ui->setSetting("digital_time", true);
  ui->update();
  CHECK(ui->elementHasClass("hud", "field-clock", "digital"));
}

namespace {

// The original job's bar (no bonus), its tier as the game names it (apps/game: shop_job_bar.cpp).
void publishShopJob(Ui& ui, bool shown, double tally, double customer) {
  ui.setSetting("shop_job.tier", std::string{tally >= 3072.0   ? "joins"
                                             : tally >= 1792.0 ? "better"
                                                               : "lowest"});
  ui.setSetting("shop_job.top", 3072.0);
  ui.setSetting("shop_job.shown", shown);
  ui.setSetting("shop_job.tally", tally);
  ui.setSetting("shop_job.goal", 3072.0);
  ui.setSetting("shop_job.better_pay", 1792.0);
  ui.setSetting("shop_job.customer", customer);
  ui.setSetting("shop_job.customers", 20.0);
  const UiValue current = ui.setting("shop_job.revision");
  const double* count = std::get_if<double>(&current);
  ui.setSetting("shop_job.revision", (count == nullptr ? 0.0 : *count) + 1.0);
  ui.update();
}

} // namespace

TEST_CASE("the shop job's bar shows the tally against the join and the customers served") {
  for (const std::string_view skin : {"original", "modern"}) {
    CAPTURE(skin);
    Content content;
    auto ui = createUi(content.mount());
    REQUIRE(ui->loadDocument("hud", idOf("ui/hud/document")));
    ui->setSetting("ui_skin", std::string{skin});
    ui->show("hud");
    ui->update();
    // Hidden until the game says the job runs.
    CHECK_FALSE(ui->elementHasClass("hud", "shop-job", "shown"));
    publishShopJob(*ui, true, 960.0, 7.0);
    CHECK(ui->elementHasClass("hud", "shop-job", "shown"));
    CHECK(ui->elementText("hud", "shop-job-customers") == "Customers 7/20");
    CHECK(ui->elementText("hud", "shop-job-tally") == "960 / 3072 bits");
    CHECK(ui->styleProperty("hud", "shop-job-fill", "width") == "31.25%");
    CHECK(ui->styleProperty("hud", "shop-job-mark-pay", "left") == "58.33%");
    CHECK_FALSE(ui->elementHasClass("hud", "shop-job", "better"));
    // The next mark to reach, on the right.
    CHECK(ui->elementText("hud", "shop-job-next") == "Better pay from 1792");
    publishShopJob(*ui, true, 2000.0, 15.0);
    CHECK(ui->elementHasClass("hud", "shop-job", "better"));
    CHECK_FALSE(ui->elementHasClass("hud", "shop-job", "joins"));
    CHECK(ui->elementText("hud", "shop-job-next") == "Joins the city from 3072");
    // Past the goal the fill stops at the end.
    publishShopJob(*ui, true, 3200.0, 20.0);
    CHECK(ui->elementHasClass("hud", "shop-job", "joins"));
    CHECK(ui->styleProperty("hud", "shop-job-fill", "width") == "100%");
    CHECK(ui->elementText("hud", "shop-job-next") == "Joins the city!");
    CHECK(ui->elementHasClass("hud", "shop-job-fill", "tier-joins"));
    CHECK_FALSE(ui->elementHasClass("hud", "shop-job-mark-bonus", "shown"));
    publishShopJob(*ui, false, 3200.0, 20.0);
    CHECK_FALSE(ui->elementHasClass("hud", "shop-job", "shown"));
  }
}

TEST_CASE("the improved shop job's bar runs to the perfect score with the bonus mark") {
  Content content;
  auto ui = createUi(content.mount());
  REQUIRE(ui->loadDocument("hud", idOf("ui/hud/document")));
  ui->setSetting("ui_skin", std::string{"original"});
  ui->show("hud");
  ui->update();
  ui->setSetting("shop_job.improved", true);
  ui->setSetting("shop_job.bonus", 3584.0);
  ui->setSetting("shop_job.bonus_icon", std::string{});
  // publishShopJob's top is the goal: the improved job's is the line's perfect score.
  ui->setSetting("shop_job.top", 4096.0);
  publishShopJob(*ui, true, 3600.0, 18.0);
  ui->setSetting("shop_job.top", 4096.0);
  ui->setSetting("shop_job.tier", std::string{"bonus"});
  ui->setSetting("shop_job.revision", 1000.0);
  ui->update();
  CHECK(ui->elementHasClass("hud", "shop-job", "improved"));
  CHECK(ui->elementHasClass("hud", "shop-job", "bonus"));
  CHECK(ui->elementHasClass("hud", "shop-job-fill", "tier-bonus"));
  CHECK(ui->elementHasClass("hud", "shop-job-mark-bonus", "shown"));
  CHECK(ui->styleProperty("hud", "shop-job-mark-join", "left") == "75%");
  CHECK(ui->styleProperty("hud", "shop-job-mark-bonus", "left") == "87.5%");
  CHECK(ui->elementText("hud", "shop-job-tally") == "3600 / 4096 bits");
  CHECK(ui->elementText("hud", "shop-job-next") == "Bonus earned!");
}

} // namespace dwe::ui::uitest
