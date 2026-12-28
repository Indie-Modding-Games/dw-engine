#include <InputKeys.hpp>
#include <InputState.hpp>
#include <PlatformEvents.hpp>
#include <Ui.hpp>

#include <doctest/doctest.h>

#include <string>
#include <string_view>

#include "GamePackUi.hpp"
#include "partner/menu/PartnerMenu.hpp"

namespace dwe::app {
namespace {

constexpr std::string_view CareMenu = "care_menu";

struct CareUi : test::GamePackUi {
  CareUi() : GamePackUi{"en"} {
    load(CareMenu, "ui/care_menu/document");
    load(PartnerMenuDocument, "ui/partner_menu/document");
  }

  void row(int index, std::string_view need, std::string_view filter, bool urgent) const {
    const std::string base = "hud.care." + std::to_string(index) + ".";
    ui->setSetting(base + "need", std::string{need});
    ui->setSetting(base + "filter", std::string{filter});
    ui->setSetting(base + "urgent", urgent);
  }

  void slot(int index, std::string_view care, bool usable) const {
    const std::string base = "bag.slot." + std::to_string(index) + ".";
    ui->setSetting(base + "empty", false);
    ui->setSetting(base + "name", std::string{"Item"});
    ui->setSetting(base + "count", 1.0);
    ui->setSetting(base + "usable", usable);
    ui->setSetting(base + "care", std::string{care});
  }

  void bag() const {
    ui->setSetting("bag.slot.count", 6.0);
    slot(0, "", false);
    slot(1, "food hp", true);
    slot(2, "medicine", true);
    slot(3, "", true);
    ui->setSetting("bag.slot.4.empty", true);
    ui->setSetting("bag.slot.5.empty", true);
    ui->setSetting("partner_menu.start_page", std::string{"items"});
  }

  void confirm() const {
    input::InputState input{input::defaultActionMap()};
    input.handle(platform::GamepadConnected{
        .id = 1, .family = platform::GamepadFamily::Xbox, .name = "pad"});
    ui->tick(input, 1.0 / 60.0);
    input.endTick();
    for (const bool down : {true, false}) {
      input.handle(platform::GamepadButtonChanged{
          .id = 1, .button = platform::GamepadButton::South, .down = down});
      ui->tick(input, 1.0 / 60.0);
      input.endTick();
      ui->update();
    }
  }

  void click(std::string_view element) const {
    const auto point = ui->elementCenter(CareMenu, element);
    REQUIRE(point.has_value());
    static_cast<void>(ui->handleEvent(platform::MouseMoved{.x = point->x, .y = point->y}));
    for (const bool down : {true, false}) {
      static_cast<void>(ui->handleEvent(
          platform::MouseButtonChanged{.button = platform::MouseButton::Left, .down = down}));
    }
    ui->update();
  }

  [[nodiscard]] bool shown(std::string_view document, std::string_view element) const {
    return ui->elementShown(document, element);
  }
};

} // namespace

TEST_CASE("the care menu draws the game's rows, the most urgent first, or says none is due") {
  CareUi care;
  care.ui->setSetting("hud.care.count", 2.0);
  care.row(0, "low_hp", "hp", true);
  care.row(1, "toilet", "", false);
  care.ui->show(CareMenu, true);
  care.ui->update();
  CHECK(care.shown(CareMenu, "row-0"));
  CHECK(care.shown(CareMenu, "row-1"));
  CHECK_FALSE(care.shown(CareMenu, "row-2"));
  CHECK_FALSE(care.shown(CareMenu, "empty"));
  CHECK(care.ui->elementText(CareMenu, "row-0-need") == "Low HP");
  CHECK(care.ui->elementText(CareMenu, "row-0-mark") == "Urgent");
  CHECK(care.ui->elementHasClass(CareMenu, "row-1", "idle"));
  CHECK(care.ui->focusedElementId(CareMenu) == "row-0");

  care.ui->setSetting("hud.care.count", 0.0);
  care.ui->setSetting("hud.revision", 2.0);
  care.ui->update();
  CHECK_FALSE(care.shown(CareMenu, "row-0"));
  CHECK(care.shown(CareMenu, "empty"));
}

TEST_CASE("confirm on a scold closes the care menu and plays the field's scold") {
  CareUi care;
  care.ui->setSetting("hud.care.count", 1.0);
  care.row(0, "scold", "", false);
  care.ui->show(CareMenu, true);
  care.ui->update();
  (void)care.ui->takeCommands();
  care.confirm();
  CHECK_FALSE(care.ui->isVisible(CareMenu));
  const auto commands = care.ui->takeCommands();
  REQUIRE(commands.size() == 1);
  CHECK(commands.front().name == "scold");
}

TEST_CASE("the toilet's row spends the portable toilet the bag has, and shows the bag's answer") {
  CareUi care;
  care.ui->setSetting("hud.care.count", 1.0);
  care.row(0, "toilet", "", true);
  care.ui->setSetting("hud.care.0.slot", -1.0);
  care.ui->setSetting("bag.result", std::string{});
  care.ui->show(CareMenu, true);
  care.ui->update();
  CHECK(care.ui->elementHasClass(CareMenu, "row-0", "idle"));
  CHECK_FALSE(care.shown(CareMenu, "answer"));
  care.click("row-0");
  CHECK(care.ui->takeCommands().empty());

  care.ui->setSetting("hud.care.0.slot", 3.0);
  care.ui->setSetting("hud.care.0.item", std::string{"Potty"});
  care.ui->setSetting("hud.care.0.item_count", 2.0);
  care.ui->setSetting("hud.revision", 2.0);
  care.ui->update();
  CHECK_FALSE(care.ui->elementHasClass(CareMenu, "row-0", "idle"));
  CHECK(care.ui->elementText(CareMenu, "row-0-help") == "Uses one now: Potty (you carry 2).");
  care.click("row-0");
  const auto sent = care.ui->takeCommands();
  REQUIRE(sent.size() == 1);
  CHECK(sent.front().name == BagUseCommand);
  CHECK(sent.front().value == ui::UiValue{3.0});

  care.ui->setSetting("bag.result_item", std::string{"Potty"});
  care.ui->setSetting("bag.result", std::string{"partner_menu.bag_result.refused"});
  care.ui->update();
  CHECK(care.ui->elementText(CareMenu, "answer") == "Your partner won't take Potty.");
}

TEST_CASE("the battle's bag lists only what the battle can use, unless the option is off") {
  CareUi care;
  care.bag();
  care.ui->setSetting("partner_menu.context", std::string{"battle"});
  care.ui->show(PartnerMenuDocument, true);
  care.ui->update();
  CHECK_FALSE(care.shown(PartnerMenuDocument, "slot-0"));
  CHECK(care.shown(PartnerMenuDocument, "slot-1"));
  CHECK(care.shown(PartnerMenuDocument, "slot-2"));
  CHECK(care.shown(PartnerMenuDocument, "slot-3"));
  CHECK_FALSE(care.shown(PartnerMenuDocument, "slot-4"));
  CHECK(care.ui->focusedElementId(PartnerMenuDocument) == "slot-1");

  care.ui->setSetting("battle_bag_filter", false);
  care.ui->update();
  CHECK(care.shown(PartnerMenuDocument, "slot-0"));
}

TEST_CASE("the care menu's kind lists only the items that answer it in the field's bag") {
  CareUi care;
  care.bag();
  care.ui->show(PartnerMenuDocument, true);
  care.ui->setSetting("partner_menu.filter", std::string{"medicine"});
  care.ui->update();
  CHECK_FALSE(care.shown(PartnerMenuDocument, "slot-0"));
  CHECK_FALSE(care.shown(PartnerMenuDocument, "slot-1"));
  CHECK(care.shown(PartnerMenuDocument, "slot-2"));
  CHECK_FALSE(care.shown(PartnerMenuDocument, "slot-3"));
  CHECK(care.ui->focusedElementId(PartnerMenuDocument) == "slot-2");

  care.ui->setSetting("partner_menu.filter", std::string{"mp"});
  care.ui->update();
  CHECK_FALSE(care.shown(PartnerMenuDocument, "slot-2"));
  CHECK(care.ui->elementText(PartnerMenuDocument, "bag-description") ==
        "No items of this kind in the bag.");

  care.ui->setSetting("partner_menu.filter", std::string{});
  care.ui->update();
  CHECK(care.shown(PartnerMenuDocument, "slot-0"));
  CHECK(care.shown(PartnerMenuDocument, "slot-5"));
}

} // namespace dwe::app

namespace dwe::app {
namespace {

constexpr std::string_view PauseMenu = "pause_menu";

void pool(const test::GamePackUi& game, int index, std::string_view label, double value,
          double max) {
  const std::string base = "hud.pool." + std::to_string(index) + ".";
  game.ui->setSetting(base + "label", std::string{label});
  game.ui->setSetting(base + "value", value);
  game.ui->setSetting(base + "max", max);
}

} // namespace

TEST_CASE("the field menu shows the partner's HP and MP under its box, unless the option is off") {
  test::GamePackUi game{"en"};
  game.load(PauseMenu, "ui/pause_menu/document");
  pool(game, 0, "hud.pool.hp", 420.0, 1000.0);
  pool(game, 1, "hud.pool.mp", 80.0, 500.0);
  game.ui->show(PauseMenu, true);
  game.ui->update();
  CHECK(game.ui->elementShown(PauseMenu, "vitals-box"));
  CHECK(game.ui->elementText(PauseMenu, "menu-vital-0-value") == "420/1000");
  CHECK(game.ui->elementText(PauseMenu, "menu-vital-1-value") == "80/500");
  CHECK(game.ui->elementHasClass(PauseMenu, "menu-vital-1", "mp"));

  pool(game, 0, "hud.pool.hp", 300.0, 1000.0);
  game.ui->update();
  CHECK(game.ui->elementText(PauseMenu, "menu-vital-0-value") == "300/1000");

  game.ui->setSetting("menu_vitals", false);
  game.ui->update();
  CHECK_FALSE(game.ui->elementShown(PauseMenu, "vitals-box"));
}

} // namespace dwe::app

namespace dwe::app {

TEST_CASE("the HUD hangs the farm bubble with the Meat's icon where the game places it") {
  test::GamePackUi game{"en"};
  game.load("hud", "ui/hud/document");
  game.ui->show("hud");
  game.ui->update();
  CHECK_FALSE(game.ui->elementHasClass("hud", "field-farm-bubble", "shown"));

  game.ui->setSetting("hud.farm.visible", true);
  game.ui->setSetting("hud.farm.x", 40.0);
  game.ui->setSetting("hud.farm.y", 30.0);
  game.ui->setSetting("hud.farm.icon", std::string{"/texture/etcdat/item"});
  game.ui->setSetting("hud.farm.icon_rect", std::string{"0 0 16 16"});
  game.ui->setSetting("hud.farm.revision", 1.0);
  game.ui->update();
  CHECK(game.ui->elementHasClass("hud", "field-farm-bubble", "shown"));
  CHECK_FALSE(game.ui->elementHasClass("hud", "field-farm-bubble-icon", "hidden"));

  game.ui->setSetting("hud.farm.visible", false);
  game.ui->setSetting("hud.farm.revision", 2.0);
  game.ui->update();
  CHECK_FALSE(game.ui->elementHasClass("hud", "field-farm-bubble", "shown"));
}

} // namespace dwe::app
