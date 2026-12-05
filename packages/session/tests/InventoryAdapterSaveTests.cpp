#include <CoreYaml.hpp>
#include <GameSession.hpp>
#include <Inventory.hpp>
#include <InventoryAdapter.hpp>
#include <SaveFile.hpp>

#include <doctest/doctest.h>

#include <filesystem>
#include <fstream>
#include <iterator>
#include <ostream>
#include <string>
#include <utility>
#include <vector>

#include "InventoryAdapterRig.hpp"

namespace items = dwe::game::inventory::testing;
using dwe::session::testing::errorOf;
using dwe::session::testing::TestPacks;
using dwe::session::testing::inventory_rig::Adapters;
using dwe::session::testing::inventory_rig::Bits;
using dwe::session::testing::inventory_rig::sessionWithItems;

TEST_CASE("the bag goes in the save and comes back") {
  const TestPacks packs;
  Adapters saving;
  auto saved = sessionWithItems(packs, saving);
  saving.inventory->inventory().add(items::handleOf(items::Bun), 7);
  saving.inventory->inventory().addMoney(Bits);
  auto file = saved->saves().saveFile();
  REQUIRE_MESSAGE(file.has_value(), errorOf(file));
  REQUIRE(file->sections.contains("inventory"));

  Adapters loading;
  auto loaded = sessionWithItems(packs, loading);
  const auto read = loaded->saves().loadFile(*file);
  REQUIRE_MESSAGE(read.has_value(), errorOf(read));
  CHECK(loading.inventory->inventory().state() == saving.inventory->inventory().state());
}

TEST_CASE("a save that names an item no pack mounted has, from a removed mod, loads without that "
          "stack, keeps it set aside in the save, and gives it back once the item is there") {
  const TestPacks packs;
  Adapters saving;
  auto saved = sessionWithItems(packs, saving);
  saving.inventory->inventory().add(items::handleOf(items::Bun), 7);
  saving.inventory->inventory().add(items::handleOf(items::Steak), 1);
  saving.inventory->inventory().addMoney(Bits);
  auto file = saved->saves().saveFile();
  REQUIRE_MESSAGE(file.has_value(), errorOf(file));
  auto text = dwe::core::emitYaml(file->sections.at("inventory").state);
  REQUIRE_MESSAGE(text.has_value(), errorOf(text));
  const std::string steak = "item: \"steak\"";
  REQUIRE(text->contains(steak));
  text->replace(text->find(steak), steak.size(), "item: \"my_mod:pie\"");
  auto state = dwe::core::parseYaml(*text);
  REQUIRE_MESSAGE(state.has_value(), errorOf(state));
  file->sections.at("inventory").state = std::move(*state);

  Adapters loading;
  auto loaded = sessionWithItems(packs, loading);
  const auto read = loaded->saves().loadFile(*file);
  REQUIRE_MESSAGE(read.has_value(), errorOf(read));
  const auto& bag = loading.inventory->inventory();
  CHECK(bag.countOf(items::handleOf(items::Bun)) == 7);
  CHECK(bag.countOf(items::handleOf(items::Steak)) == 0);
  CHECK(bag.money() == Bits);
  REQUIRE(loading.inventory->itemsSetAside().size() == 1);
  CHECK(loading.inventory->itemsSetAside().front().item == "my_mod:pie");

  auto resaved = loaded->saves().saveFile();
  REQUIRE_MESSAGE(resaved.has_value(), errorOf(resaved));
  REQUIRE(resaved->sections.contains("items_set_aside"));
  auto aside = dwe::core::emitYaml(resaved->sections.at("items_set_aside").state);
  REQUIRE_MESSAGE(aside.has_value(), errorOf(aside));
  CHECK(aside->contains("my_mod:pie"));

  // The mod is back: its item names a stack the packs have again.
  const std::string pie = "my_mod:pie";
  aside->replace(aside->find(pie), pie.size(), "steak");
  auto back = dwe::core::parseYaml(*aside);
  REQUIRE_MESSAGE(back.has_value(), errorOf(back));
  resaved->sections.at("items_set_aside").state = std::move(*back);
  Adapters reinstalled;
  auto again = sessionWithItems(packs, reinstalled);
  const auto reread = again->saves().loadFile(*resaved);
  REQUIRE_MESSAGE(reread.has_value(), errorOf(reread));
  CHECK(reinstalled.inventory->inventory().countOf(items::handleOf(items::Steak)) == 1);
  CHECK(reinstalled.inventory->itemsSetAside().empty());
}

TEST_CASE("a saved bag names its items by id: the section is at version 2, with no item number") {
  const TestPacks packs;
  Adapters adapters;
  auto session = sessionWithItems(packs, adapters);
  adapters.inventory->inventory().add(items::handleOf(items::Bun), 7);
  adapters.inventory->inventory().add(items::handleOf(items::GateKey), 1);
  const auto file = session->saves().saveFile();
  REQUIRE_MESSAGE(file.has_value(), errorOf(file));
  const dwe::game::save::SavedSection& section = file->sections.at("inventory");
  CHECK(section.version == 2);
  const dwe::core::YamlNode* slots = section.state.find("slots");
  REQUIRE(slots != nullptr);
  std::vector<std::string> named;
  for (const dwe::core::YamlNode& slot : slots->items()) {
    if (const dwe::core::YamlNode* item = slot.isMapping() ? slot.find("item") : nullptr) {
      named.push_back(item->text());
    }
  }
  CHECK(named == std::vector<std::string>{"bun", "gate_key"});
}

TEST_CASE("a save whose bag is at version 1, items by number, loads with the items' ids") {
  std::ifstream stream{std::filesystem::path{DWE_SESSION_FIXTURES} / "inventory_v1.yaml",
                       std::ios::binary};
  const std::string text{std::istreambuf_iterator<char>{stream}, std::istreambuf_iterator<char>{}};
  const auto old = dwe::core::parseYaml(text);
  REQUIRE_MESSAGE(old.has_value(), errorOf(old));
  const TestPacks packs;
  Adapters saving;
  auto saved = sessionWithItems(packs, saving);
  auto file = saved->saves().saveFile();
  REQUIRE_MESSAGE(file.has_value(), errorOf(file));
  file->sections.at("inventory") = {.version = 1, .state = *old};

  Adapters loading;
  auto loaded = sessionWithItems(packs, loading);
  const auto read = loaded->saves().loadFile(*file);
  REQUIRE_MESSAGE(read.has_value(), errorOf(read));
  const auto& bag = loading.inventory->inventory();
  CHECK(bag.slotCount() == 20);
  CHECK(bag.money() == 1234);
  CHECK(bag.countOf(items::handleOf(items::Tonic)) == 5);
  CHECK(bag.countOf(items::handleOf(items::Steak)) == 2);
  CHECK(bag.countOf(items::handleOf(items::GateKey)) == 1);
  const auto again = loaded->saves().saveFile();
  REQUIRE_MESSAGE(again.has_value(), errorOf(again));
  CHECK(again->sections.at("inventory").version == 2);
}
