#include <dwe/assets/item_effect_table.hpp>
#include <dwe/assets/item_table.hpp>
#include <dwe/game/inventory/item_effects.hpp>

#include <doctest/doctest.h>

#include <string>
#include <vector>

#include "fixture.hpp"

using namespace dwe::game::inventory;
using namespace dwe::game::inventory::testing;

TEST_CASE("every item the game pack adds has its own row in the game pack's item effects") {
  const GamePackOverStandInBase packs;
  const auto items = dwe::assets::loadItemTable(packs.files());
  REQUIRE_MESSAGE(items.has_value(), errorOf(items));
  const auto table = dwe::assets::loadItemEffectTable(packs.files());
  REQUIRE_MESSAGE(table.has_value(), errorOf(table));
  REQUIRE_FALSE(items->entries().empty());

  const ItemEffects effects{*table, originalRules().effects};
  std::vector<std::string> unmapped;
  for (const dwe::assets::ItemEntry& item : items->entries()) {
    auto effect = effects.resolve(item.id);
    if (!effect) {
      unmapped.push_back(effect.error().message);
    }
  }
  for (const std::string& problem : unmapped) {
    MESSAGE("unmapped: ", problem);
  }
  CHECK(unmapped.empty());
  CHECK(table->effects.size() == items->entries().size());
}
