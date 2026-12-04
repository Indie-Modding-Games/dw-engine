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

namespace {

// Lets the original boxes that follow each other (the bag, then its description; the options, then
// the description and the bag) finish growing or shrinking: up to three of 15 ticks.
void settleBoxes(Ui& ui, input::InputState& input) {
  for (int tick = 0; tick < 60; ++tick) {
    frame(ui, input);
  }
}

// The partner menu's items page with two items: the first one usable where the bag is open, the
// second one not.
void openBag(Ui& ui, input::InputState& input, std::string_view context) {
  useSkin(ui, "original");
  ui.setSetting("bag.slot.count", 2.0);
  for (const int slot : {0, 1}) {
    const std::string prefix = std::format("bag.slot.{}.", slot);
    ui.setSetting(prefix + "empty", false);
    ui.setSetting(prefix + "name", std::string{slot == 0 ? "items.sm_recovery" : "items.meat"});
    ui.setSetting(prefix + "count", 1.0);
    ui.setSetting(prefix + "usable", slot == 0);
  }
  ui.setSetting("partner_menu.start_page", std::string{"items"});
  ui.setSetting("partner_menu.context", std::string{context});
  ui.show("partner_menu", true);
  settleBoxes(ui, input);
}

} // namespace

TEST_CASE("the battle opens the field's bag: its Use throws once the bag has closed") {
  Content content;
  content.addOriginalArt();
  auto ui = createUi(content.mount());
  REQUIRE(ui->loadDocument("partner_menu", idOf("ui/partner_menu/document")));
  REQUIRE(ui->loadDocument("pause_menu", idOf("ui/pause_menu/document")));
  input::InputState input{input::defaultActionMap()};
  openBag(*ui, input, "battle");
  REQUIRE(ui->isVisible("partner_menu"));
  CHECK(ui->elementHasClass("partner_menu", "scrim", "item-screen"));
  CHECK(ui->elementHasClass("partner_menu", "scrim", "battle-bag"));
  CHECK(ui->focusedElementId("partner_menu") == "slot-0");

  // inventory.c: selectOptionMenu: an item the battle cannot use opens the options, and Use does
  // nothing.
  press(*ui, input, input::keys::Right);
  press(*ui, input, input::keys::Return);
  settleBoxes(*ui, input);
  CHECK(ui->focusedElementId("partner_menu") == "opt-use");
  CHECK(ui->elementHasClass("partner_menu", "opt-use", "unavailable"));
  press(*ui, input, input::keys::Return);
  CHECK(ui->takeCommands().empty());
  press(*ui, input, input::keys::LeftCtrl);
  CHECK(ui->focusedElementId("partner_menu") == "slot-1");

  // A usable one: Use closes the boxes and only then asks for the throw (tickInventoryUI's case 5:
  // startThrowingItem once UI_BOX_DATA[0] is closed).
  press(*ui, input, input::keys::Left);
  press(*ui, input, input::keys::Return);
  settleBoxes(*ui, input);
  press(*ui, input, input::keys::Return);
  std::vector<UiCommand> commands = ui->takeCommands();
  CHECK(commands.empty());
  CHECK(ui->isVisible("partner_menu"));
  // The press's own two frames, then one a tick until the throw is asked for. Measured in the
  // original (11_battle_agumon): Use taken between vblanks 28400 and 28404, startThrowingItem at
  // 28445; three boxes of five frames at 20 a second.
  int ticks = 2;
  while (commands.empty() && ticks < 120) {
    frame(*ui, input);
    ++ticks;
    commands = ui->takeCommands();
  }
  MESSAGE("ticks from Use to the throw: ", ticks);
  CHECK(ticks >= 41);
  CHECK(ticks <= 46);
  REQUIRE(commands.size() == 1);
  CHECK(commands[0].name == "bag_use");
  CHECK(commands[0].value == UiValue{0.0});
  CHECK_FALSE(ui->isVisible("partner_menu"));
  // Back to the fight, not to the field's pause menu.
  CHECK_FALSE(ui->isVisible("pause_menu"));

  // Cancel closes it into the fight too.
  openBag(*ui, input, "battle");
  press(*ui, input, input::keys::LeftCtrl);
  settleBoxes(*ui, input);
  CHECK_FALSE(ui->isVisible("partner_menu"));
  CHECK_FALSE(ui->isVisible("pause_menu"));
  CHECK(ui->takeCommands().empty());
}

TEST_CASE("the field's bag uses an item at once and goes back to the pause menu") {
  Content content;
  content.addOriginalArt();
  auto ui = createUi(content.mount());
  REQUIRE(ui->loadDocument("partner_menu", idOf("ui/partner_menu/document")));
  REQUIRE(ui->loadDocument("pause_menu", idOf("ui/pause_menu/document")));
  input::InputState input{input::defaultActionMap()};
  openBag(*ui, input, "");
  CHECK_FALSE(ui->elementHasClass("partner_menu", "scrim", "battle-bag"));
  press(*ui, input, input::keys::Return);
  settleBoxes(*ui, input);
  press(*ui, input, input::keys::Return);
  CHECK(commandNames(*ui) == std::vector<std::string>{"bag_use"});
  CHECK(ui->isVisible("partner_menu"));
  press(*ui, input, input::keys::LeftCtrl);
  settleBoxes(*ui, input);
  CHECK_FALSE(ui->isVisible("partner_menu"));
  CHECK(ui->isVisible("pause_menu"));
}

TEST_CASE("the partner menu's pages stay shown however often the tabs switch and it reopens") {
  // The menu closed from the Tech page used to leave that page shrunk (box-closed) for good: the
  // next menu opened on Status, and the Tech page came up empty under its tabs. Original skin
  // first, so the modern one starts from a page the original look closed.
  Content content;
  content.addOriginalArt();
  auto ui = createUi(content.mount());
  REQUIRE(ui->loadDocument("partner_menu", idOf("ui/partner_menu/document")));
  REQUIRE(ui->loadDocument("pause_menu", idOf("ui/pause_menu/document")));
  input::InputState input{input::defaultActionMap()};
  const auto pageShown = [&](std::string_view page) {
    const std::string id = std::format("page-{}", page);
    return ui->elementShown("partner_menu", id) &&
           !ui->elementHasClass("partner_menu", id, "box-closed") &&
           !ui->elementHasClass("partner_menu", id, "box-animating");
  };
  for (const std::string_view skin : {"original", "modern"}) {
    CAPTURE(skin);
    useSkin(*ui, skin);
    ui->setSetting("partner_menu.start_page", std::string{"status"});
    for (int round = 0; round < 3; ++round) {
      CAPTURE(round);
      ui->show("partner_menu", true);
      settleBoxes(*ui, input);
      REQUIRE(pageShown("status"));
      for (int step = 0; step < 6; ++step) {
        press(*ui, input, input::keys::Right);
        CHECK(pageShown("tech"));
        CHECK_FALSE(pageShown("status"));
        press(*ui, input, input::keys::Left);
        CHECK(pageShown("status"));
      }
      // The mouse on the tabs too: the Status page's portrait reaches up over them and must not
      // take the click.
      CHECK(click(*ui, input, "partner_menu", "tab-tech"));
      frame(*ui, input);
      CHECK(pageShown("tech"));
      CHECK(click(*ui, input, "partner_menu", "tab-status"));
      frame(*ui, input);
      CHECK(pageShown("status"));
      // Leave from the Tech page.
      press(*ui, input, input::keys::Right);
      REQUIRE(pageShown("tech"));
      press(*ui, input, input::keys::LeftCtrl);
      settleBoxes(*ui, input);
      REQUIRE_FALSE(ui->isVisible("partner_menu"));
      ui->hide("pause_menu");
    }
  }
}

} // namespace dwe::ui::uitest
