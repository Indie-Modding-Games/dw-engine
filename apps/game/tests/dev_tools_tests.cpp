#include <ActionMap.hpp>
#include <DigimonTable.hpp>
#include <InputKeys.hpp>
#include <InputState.hpp>
#include <PlatformEvents.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <cstddef>
#include <initializer_list>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <variant>
#include <vector>

#include "dev/tools/DevMenuFacts.hpp"
#include "dev/tools/DevMenuScreen.hpp"
#include "dev_tools.hpp"

namespace {

std::string devText(const dwe::screens::ScreenSettings& settings, std::string_view name) {
  for (const auto& setting : settings) {
    if (setting.name == name) {
      return std::get<std::string>(setting.value);
    }
  }
  return {};
}

double devNumber(const dwe::screens::ScreenSettings& settings, std::string_view name) {
  for (const auto& setting : settings) {
    if (setting.name == name) {
      return std::get<double>(setting.value);
    }
  }
  return -1.0;
}

} // namespace

TEST_CASE("developer tools: the menu runs only the console lines its pages write") {
  CHECK(dwe::app::devMenuLineAllowed(R"(give_item("item_a 10"))"));
  CHECK(dwe::app::devMenuLineAllowed(R"(story_set("money 1000"))"));
  CHECK(dwe::app::devMenuLineAllowed(R"(partner_set("happiness 100"))"));
  CHECK(dwe::app::devMenuLineAllowed(R"(warp("map_a 2"))"));
  CHECK(dwe::app::devMenuLineAllowed(R"(sleep(""))"));
  CHECK(dwe::app::devMenuLineAllowed(R"(learn_all(""))"));
  CHECK(dwe::app::devMenuLineAllowed(R"(date("to 2 16 ages"))"));
  CHECK(dwe::app::devMenuLineAllowed(R"(heal(""))"));
  // Commands the menu never writes.
  CHECK_FALSE(dwe::app::devMenuLineAllowed(R"(save("1"))"));
  CHECK_FALSE(dwe::app::devMenuLineAllowed(R"(os.exit(""))"));
  // An argument that would close the string and go on with more code.
  CHECK_FALSE(dwe::app::devMenuLineAllowed(R"(give_item("a") os.exit("x"))"));
  CHECK_FALSE(dwe::app::devMenuLineAllowed(R"(give_item("a\" .. x .. \""))"));
  CHECK_FALSE(dwe::app::devMenuLineAllowed("give_item(\"a\nb\")"));
  CHECK_FALSE(dwe::app::devMenuLineAllowed(R"(give_item("a]]"))"));
  CHECK_FALSE(dwe::app::devMenuLineAllowed("give_item"));
}

TEST_CASE("developer tools: the menu's lists are published with their ids and name keys") {
  const dwe::app::DevMenuLists lists{.items = {{.id = "item_a", .nameKey = "items.a"},
                                               {.id = "item_b",
                                                .nameKey = "items.b",
                                                .picture = "/ui/items/b.png",
                                                .pictureRect = "16 0 16 16",
                                                .group = 2}},
                                     .species = {{.id = "form_a",
                                                  .nameKey = "species.a",
                                                  .formKey = "dev_menu.map_copy_number",
                                                  .formNumber = 2}},
                                     .maps = {}};
  const dwe::screens::ScreenSettings settings = dwe::app::devMenuSettings(lists);
  CHECK(devNumber(settings, "dev_menu.items.count") == doctest::Approx(2.0));
  CHECK(devText(settings, "dev_menu.items.1.id") == "item_b");
  CHECK(devText(settings, "dev_menu.items.1.name") == "items.b");
  CHECK(devText(settings, "dev_menu.items.1.picture") == "/ui/items/b.png");
  CHECK(devText(settings, "dev_menu.items.1.picture_rect") == "16 0 16 16");
  CHECK(devNumber(settings, "dev_menu.items.1.group") == doctest::Approx(2.0));
  CHECK(devText(settings, "dev_menu.items.0.picture").empty());
  CHECK(devNumber(settings, "dev_menu.species.count") == doctest::Approx(1.0));
  CHECK(devText(settings, "dev_menu.species.0.id") == "form_a");
  CHECK(devText(settings, "dev_menu.species.0.form") == "dev_menu.map_copy_number");
  CHECK(devNumber(settings, "dev_menu.species.0.number") == doctest::Approx(2.0));
  CHECK(devText(settings, "dev_menu.items.0.form").empty());
  CHECK(devNumber(settings, "dev_menu.maps.count") == doctest::Approx(0.0));
}

TEST_CASE("developer tools: the menu's facts count days and years from one") {
  dwe::app::DevMenuFacts facts;
  facts.time = {.year = 1, .day = 28, .hour = 9, .minute = 5};
  facts.money = 1200;
  facts.days.assign(30, {.cup = "cups.d", .open = false});
  facts.days[28].open = true;
  facts.days[3] = {.cup = "cups.v1", .open = true};
  facts.partner.stats[dwe::game::partner::Stat::Hp] = 900;
  facts.partner.currentHp = 1;
  const dwe::screens::ScreenSettings settings = dwe::app::devMenuFactSettings(facts);
  CHECK(devNumber(settings, "dev_menu.day") == doctest::Approx(29.0));
  CHECK(devNumber(settings, "dev_menu.year") == doctest::Approx(2.0));
  CHECK(devNumber(settings, "dev_menu.hour") == doctest::Approx(9.0));
  CHECK(devNumber(settings, "dev_menu.money") == doctest::Approx(1200.0));
  CHECK(devNumber(settings, "dev_menu.partner.hp") == doctest::Approx(900.0));
  CHECK(devText(settings, "dev_menu.days.4.cup") == "cups.v1");
  // Today's cup is not the next one; the days go round to the next year's.
  CHECK(devNumber(settings, "dev_menu.next_cup") == doctest::Approx(4.0));
  facts.days[3].open = false;
  CHECK(dwe::app::nextOpenCup(facts) == 29);
  facts.days[28].open = false;
  CHECK(dwe::app::nextOpenCup(facts) == 0);
}

TEST_CASE("developer tools: the evolve list tells the copies of a species' name apart") {
  dwe::assets::DigimonTable table;
  for (const auto& [id, index, name] :
       {std::tuple{"evan", 177, "Myotismon"}, std::tuple{"vand", 66, "Myotismon"},
        std::tuple{"egre", 129, "Greymon"}, std::tuple{"grey", 5, "Greymon"},
        std::tuple{"agum", 3, "Agumon"}, std::tuple{"emtm", 149, "MetalGreymon"},
        std::tuple{"mtgr", 12, "MetalGreymon"}, std::tuple{"emtg", 136, "MetalGreymon"}}) {
    dwe::assets::DigimonRow row;
    row.id = id;
    row.index = index;
    row.name = name;
    table.digimon.push_back(std::move(row));
  }
  const std::vector<std::string> targets{"agum", "grey", "vand", "egre", "evan",
                                         "none", "emtm", "mtgr", "emtg"};
  const auto entries = dwe::app::devMenuSpecies(
      targets, table, [](std::string_view id) { return "species." + std::string{id}; },
      [](std::string_view id) { return id.starts_with("e") && id != "evan"; });
  REQUIRE(entries.size() == targets.size());
  for (std::size_t i = 0; i < targets.size(); ++i) {
    CAPTURE(targets[i]);
    CHECK(entries[i].id == targets[i]);
    CHECK(entries[i].nameKey == "species." + targets[i]);
  }
  CHECK(entries[0].formKey.empty());
  CHECK(entries[1].formKey.empty());
  CHECK(entries[2].formKey.empty());
  CHECK(entries[3].formKey == dwe::app::MapCopyKey);
  CHECK(entries[4].formKey == dwe::app::SceneCopyKey);
  CHECK(entries[5].formKey.empty());
  CHECK(entries[3].formNumber == 0);
  CHECK(entries[7].formKey.empty());
  CHECK(entries[8].formKey == dwe::app::MapCopyNumberKey);
  CHECK(entries[8].formNumber == 1);
  CHECK(entries[6].formKey == dwe::app::MapCopyNumberKey);
  CHECK(entries[6].formNumber == 2);
}

namespace {

// Presses `keys` in order and holds them, as one tick of the game reads them.
bool askedWith(std::initializer_list<dwe::platform::KeyCode> keys) {
  dwe::input::InputState input{dwe::input::defaultActionMap()};
  for (const dwe::platform::KeyCode key : keys) {
    input.handle(dwe::platform::KeyChanged{.key = key, .down = true, .repeat = false});
  }
  return dwe::app::developerMenuAsked(input);
}

} // namespace

TEST_CASE("developer tools: only Ctrl+Shift+F9 opens the hidden developer menu") {
  namespace keys = dwe::input::keys;
  CHECK(askedWith({keys::LeftCtrl, keys::LeftShift, keys::F9}));
  CHECK(askedWith({keys::RightShift, keys::RightCtrl, keys::F9}));
  CHECK_FALSE(askedWith({keys::F9}));
  CHECK_FALSE(askedWith({keys::LeftCtrl, keys::F9}));
  CHECK_FALSE(askedWith({keys::LeftShift, keys::F9}));
  CHECK_FALSE(askedWith({keys::LeftCtrl, keys::LeftShift}));
  CHECK_FALSE(askedWith({keys::LeftCtrl, keys::LeftShift, keys::F10}));
  CHECK_FALSE(askedWith({keys::F2}));
  CHECK_FALSE(askedWith({keys::Escape}));
  CHECK_FALSE(askedWith({keys::F10}));
}

TEST_CASE("developer tools: the chord over the open menu closes it on Ctrl and F9 leaves it shut") {
  namespace keys = dwe::input::keys;
  dwe::input::InputState input{dwe::input::defaultActionMap()};
  dwe::app::DeveloperMenuChord chord;
  const auto key = [&input](dwe::platform::KeyCode code, bool down) {
    input.handle(dwe::platform::KeyChanged{.key = code, .down = down, .repeat = false});
  };
  CHECK_FALSE(chord.asked(input, true));
  key(keys::LeftCtrl, true);
  // Ctrl is cancel: the menu closed this tick.
  CHECK_FALSE(chord.asked(input, false));
  input.endTick();
  key(keys::LeftShift, true);
  key(keys::F9, true);
  CHECK_FALSE(chord.asked(input, false));
  input.endTick();
  key(keys::F9, false);
  key(keys::LeftCtrl, false);
  key(keys::LeftShift, false);
  CHECK_FALSE(chord.asked(input, false));
  input.endTick();
  // A fresh chord over the shut menu opens it.
  key(keys::LeftCtrl, true);
  key(keys::LeftShift, true);
  key(keys::F9, true);
  CHECK(chord.asked(input, false));
}

TEST_CASE("developer tools: over the title the menu is told no game is played") {
  const dwe::screens::ScreenSettings settings = dwe::app::devMenuSettings(
      dwe::app::DevMenuLists{.items = {}, .species = {}, .maps = {}, .game = false});
  const auto game = std::ranges::find(settings, std::string_view{"dev_menu.game"},
                                      &dwe::screens::ScreenSetting::name);
  REQUIRE(game != settings.end());
  CHECK(std::get<bool>(game->value) == false);
}
