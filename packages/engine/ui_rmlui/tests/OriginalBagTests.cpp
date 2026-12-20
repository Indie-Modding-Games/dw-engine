#include <ActionMap.hpp>
#include <AssetsImage.hpp>
#include <CoreLog.hpp>
#include <FileSystem.hpp>
#include <InputKeys.hpp>
#include <InputState.hpp>
#include <LocalizationCatalog.hpp>
#include <Ui.hpp>
#include <UiAddon.hpp>
#include <UiContractEntry.hpp>
#include <VirtualFileSystem.hpp>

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

// The original skin's bag, two items in a bag of 10 slots, after its boxes have grown in.
void openOriginalBag(Ui& ui, input::InputState& input) {
  REQUIRE(ui.loadDocument("partner_menu", idOf("ui/partner_menu/document")));
  useSkin(ui, "original");
  ui.setSetting("partner_menu.start_page", std::string{"items"});
  ui.setSetting("bag.slot.count", 10.0);
  for (int slot = 0; slot < 10; ++slot) {
    ui.setSetting(std::format("bag.slot.{}.empty", slot), slot >= 2);
  }
  for (const std::string_view item : {"0", "1"}) {
    ui.setSetting(std::format("bag.slot.{}.name", item), std::format("item.{}", item));
    ui.setSetting(std::format("bag.slot.{}.description", item), std::format("about.{}", item));
    ui.setSetting(std::format("bag.slot.{}.count", item), 1.0);
  }
  ui.show("partner_menu", true);
  for (int tick = 0; tick < 60; ++tick) {
    frame(ui, input);
  }
}

// Lets an original box finish growing or shrinking (ui/common/original_box.lua: 5 frames at 20 a
// second).
void settle(Ui& ui, input::InputState& input) {
  for (int tick = 0; tick < 30; ++tick) {
    frame(ui, input);
  }
}

// The original skin's egg box with this many eggs, on its first frame.
void showOriginalEggBox(Ui& ui, input::InputState& input, double eggs) {
  REQUIRE(ui.loadDocument("egg_box", idOf("ui/egg_box/document")));
  useSkin(ui, "original");
  ui.setSetting("egg_box_eggs", eggs);
  ui.show("egg_box", true);
  frame(ui, input);
}

} // namespace

TEST_CASE("the original bag describes the slot under the cursor, also while an item moves") {
  Content content;
  content.addOriginalArt();
  auto ui = createUi(content.mount());
  input::InputState input{input::defaultActionMap()};
  openOriginalBag(*ui, input);
  REQUIRE(ui->focusedElementId("partner_menu") == "slot-0");
  CHECK(ui->elementText("partner_menu", "bag-description") == "about.0");

  // The options keep the item's description and its slot keeps the cursor (inventory.c:
  // renderInventoryTop draws it in every state).
  press(*ui, input, input::keys::Return);
  settle(*ui, input);
  REQUIRE(ui->focusedElementId("partner_menu") == "opt-use");
  CHECK(ui->elementHasClass("partner_menu", "slot-0", "picked"));
  CHECK(ui->elementText("partner_menu", "bag-description") == "about.0");

  // Move (inventory.c: renderInventoryBottom in state 4): the slot under the cursor's description,
  // none for an empty slot, never a question.
  press(*ui, input, input::keys::Down);
  press(*ui, input, input::keys::Return);
  settle(*ui, input);
  REQUIRE(ui->focusedElementId("partner_menu") == "slot-0");
  CHECK(ui->elementHasClass("partner_menu", "slot-0", "moving"));
  CHECK_FALSE(ui->elementHasClass("partner_menu", "slot-0", "picked"));
  CHECK(ui->elementText("partner_menu", "bag-description") == "about.0");
  press(*ui, input, input::keys::Right);
  frame(*ui, input);
  CHECK(ui->elementText("partner_menu", "bag-description") == "about.1");
  press(*ui, input, input::keys::Down);
  frame(*ui, input);
  REQUIRE(ui->focusedElementId("partner_menu") == "slot-3");
  CHECK(ui->elementText("partner_menu", "bag-description").empty());
}

TEST_CASE("the original bag's boxes stop at their ends, ask No first and sort under the cursor") {
  // Measured in the original (2026-11-04, 15_item_option_box): the options start on Use and stop at
  // Use and Drop (tickInventoryOptionSelector); the question starts on No and stops at Yes
  // (createDropItemConfirmBox, tickDropItemConfirmBox); after a sort the cursor stayed on slot 3
  // (selectSorting leaves INVENTORY_POINTER alone).
  Content content;
  content.addOriginalArt();
  auto ui = createUi(content.mount());
  input::InputState input{input::defaultActionMap()};
  openOriginalBag(*ui, input);
  ui->setSetting("bag.slot.1.discardable", true);
  press(*ui, input, input::keys::Right);
  REQUIRE(ui->focusedElementId("partner_menu") == "slot-1");
  press(*ui, input, input::keys::Return);
  settle(*ui, input);
  REQUIRE(ui->focusedElementId("partner_menu") == "opt-use");
  press(*ui, input, input::keys::Up);
  CHECK(ui->focusedElementId("partner_menu") == "opt-use");
  for (int step = 0; step < 5; ++step) {
    press(*ui, input, input::keys::Down);
  }
  CHECK(ui->focusedElementId("partner_menu") == "opt-drop");

  press(*ui, input, input::keys::Return);
  settle(*ui, input);
  CHECK(ui->focusedElementId("partner_menu") == "confirm-no");
  press(*ui, input, input::keys::Left);
  press(*ui, input, input::keys::Left);
  CHECK(ui->focusedElementId("partner_menu") == "confirm-yes");
  press(*ui, input, input::keys::Right);
  press(*ui, input, input::keys::Right);
  CHECK(ui->focusedElementId("partner_menu") == "confirm-no");
  // No: back to the options, on Drop.
  press(*ui, input, input::keys::Return);
  settle(*ui, input);
  CHECK(ui->focusedElementId("partner_menu") == "opt-drop");
  CHECK(ui->takeCommands().empty());

  press(*ui, input, input::keys::Up);
  press(*ui, input, input::keys::Return);
  settle(*ui, input);
  REQUIRE(ui->focusedElementId("partner_menu") == "sort-0");
  press(*ui, input, input::keys::Down);
  press(*ui, input, input::keys::Down);
  press(*ui, input, input::keys::Down);
  CHECK(ui->focusedElementId("partner_menu") == "sort-2");
  press(*ui, input, input::keys::Return);
  settle(*ui, input);
  CHECK(ui->focusedElementId("partner_menu") == "slot-1");
  const std::vector<UiCommand> commands = ui->takeCommands();
  REQUIRE(commands.size() == 1);
  CHECK(commands[0].name == "bag_sort");
  CHECK(commands[0].value == UiValue{2.0});
}

TEST_CASE("the bag marks the partner's favourite food while the favorite_food option is on") {
  Content content;
  content.addOriginalArt();
  auto ui = createUi(content.mount());
  input::InputState input{input::defaultActionMap()};
  ui->setSetting("bag.slot.1.favorite", true);
  openOriginalBag(*ui, input);
  // On by default: the game has not published the option yet.
  CHECK_FALSE(ui->elementHasClass("partner_menu", "slot-0", "favorite"));
  CHECK(ui->elementHasClass("partner_menu", "slot-1", "favorite"));

  // The partner evolves into a species that likes the other item: the game publishes the bag again.
  ui->setSetting("bag.slot.0.favorite", true);
  ui->setSetting("bag.slot.1.favorite", false);
  ui->setSetting("bag.revision", 1.0);
  frame(*ui, input);
  CHECK(ui->elementHasClass("partner_menu", "slot-0", "favorite"));
  CHECK_FALSE(ui->elementHasClass("partner_menu", "slot-1", "favorite"));

  // Off, the original's look: no mark.
  ui->setSetting("favorite_food", false);
  frame(*ui, input);
  CHECK_FALSE(ui->elementHasClass("partner_menu", "slot-0", "favorite"));
  ui->setSetting("favorite_food", true);
  frame(*ui, input);
  CHECK(ui->elementHasClass("partner_menu", "slot-0", "favorite"));
}

TEST_CASE("the status page names the partner's favourite food, in both skins, unless the option is "
          "off") {
  Content content;
  content.addOriginalArt();
  auto ui = createUi(content.mount());
  input::InputState input{input::defaultActionMap()};
  REQUIRE(ui->loadDocument("partner_menu", idOf("ui/partner_menu/document")));
  for (const std::string_view skin : {"original", "modern"}) {
    CAPTURE(skin);
    useSkin(*ui, skin);
    ui->setSetting("favorite_food", true);
    ui->setSetting("partner.favorite_food", std::string{"main.item_names.0038"});
    ui->setSetting("partner_menu.start_page", std::string{"status"});
    ui->show("partner_menu", true);
    settle(*ui, input);
    CHECK_FALSE(ui->elementHasClass("partner_menu", "status-food-line", "hidden"));
    CHECK(ui->elementText("partner_menu", "status-food") == "main.item_names.0038");

    // An evolution into a species that likes another food.
    ui->setSetting("partner.favorite_food", std::string{"main.item_names.0041"});
    ui->setSetting("partner.revision", 1.0);
    frame(*ui, input);
    CHECK(ui->elementText("partner_menu", "status-food") == "main.item_names.0041");

    // A species without one.
    ui->setSetting("partner.favorite_food", std::string{});
    ui->setSetting("partner.revision", 2.0);
    frame(*ui, input);
    CHECK(ui->elementText("partner_menu", "status-food") == "None");

    ui->setSetting("favorite_food", false);
    frame(*ui, input);
    CHECK(ui->elementHasClass("partner_menu", "status-food-line", "hidden"));
    ui->hide("partner_menu");
    settle(*ui, input);
  }
}

TEST_CASE("the original egg box grows before its eggs move and shrinks before it closes") {
  // doo2.c: DOO2_openEggBox grows the box out of the screen's middle; DOO2_tickEggInput ignores the
  // eggs until it stands and ends once it has shrunk away (ui.c: 5 frames each way at 20 a second).
  Content content;
  content.addOriginalArt();
  auto ui = createUi(content.mount());
  input::InputState input{input::defaultActionMap()};
  showOriginalEggBox(*ui, input, 4.0);
  CHECK(ui->takeCues().empty());
  CHECK_FALSE(ui->elementHasClass("egg_box", "box-outline", "hidden"));
  CHECK(ui->elementHasClass("egg_box", "panel", "box-animating"));

  // Growing: right and confirm do nothing, and sound nothing (the box's sounds are the game's).
  press(*ui, input, input::keys::Right);
  press(*ui, input, input::keys::Return);
  CHECK(ui->takeCommands().empty());
  CHECK(ui->takeCues().empty());
  settle(*ui, input);
  CHECK(ui->elementHasClass("egg_box", "box-outline", "hidden"));
  CHECK_FALSE(ui->elementHasClass("egg_box", "panel", "box-animating"));

  // Standing: the egg moves and is taken; the box shrinks and only then says it is gone.
  // Up and down move nothing (DOO2_tickEggInput reads left and right only).
  press(*ui, input, input::keys::Down);
  CHECK(ui->takeCommands().empty());
  press(*ui, input, input::keys::Right);
  CHECK(commandNames(*ui) == std::vector<std::string>{"egg_box_move"});
  CHECK(ui->takeCues().empty());
  press(*ui, input, input::keys::Return);
  auto commands = ui->takeCommands();
  REQUIRE(commands.size() == 1);
  CHECK(commands[0].name == "egg_box_choose");
  CHECK(commands[0].value == UiValue{1.0});
  // The game sounds the egg taken; the box sounds its closing (renderUIBoxAnim).
  CHECK(ui->takeCues() == std::vector<UiCue>{UiCue::BoxClose});
  press(*ui, input, input::keys::Return);
  CHECK(ui->takeCommands().empty());
  settle(*ui, input);
  CHECK(commandNames(*ui) == std::vector<std::string>{"egg_box_closed"});
}

TEST_CASE("the original egg box puts the installed eggs past the fourth on a second row") {
  Content content;
  content.addOriginalArt();
  auto ui = createUi(content.mount());
  input::InputState input{input::defaultActionMap()};
  showOriginalEggBox(*ui, input, 4.0);
  settle(*ui, input);
  CHECK_FALSE(ui->elementHasClass("egg_box", "panel", "two-rows"));
  CHECK_FALSE(ui->elementShown("egg_box", "egg-5"));

  ui->setSetting("egg_box_eggs", 5.0);
  settle(*ui, input);
  CHECK(ui->elementHasClass("egg_box", "panel", "two-rows"));
  REQUIRE(ui->elementShown("egg_box", "egg-5"));
  const auto first = ui->elementCenter("egg_box", "egg-1");
  const auto fifth = ui->elementCenter("egg_box", "egg-5");
  REQUIRE(first.has_value());
  REQUIRE(fifth.has_value());
  CHECK(fifth->x == doctest::Approx(first->x));
  CHECK(fifth->y > first->y);
}

TEST_CASE("the modern egg box takes the egg and closes at once") {
  Content content;
  auto ui = createUi(content.mount());
  REQUIRE(ui->loadDocument("egg_box", idOf("ui/egg_box/document")));
  ui->setSetting("ui_skin", std::string{"modern"});
  ui->setSetting("egg_box_eggs", 4.0);
  input::InputState input{input::defaultActionMap()};
  ui->show("egg_box", true);
  frame(*ui, input);
  press(*ui, input, input::keys::Return);
  CHECK(commandNames(*ui) == std::vector<std::string>{"egg_box_choose", "egg_box_closed"});
}

} // namespace dwe::ui::uitest
