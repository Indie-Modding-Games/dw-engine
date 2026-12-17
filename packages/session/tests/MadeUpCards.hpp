#pragma once

#include <CardTable.hpp>
#include <CardsAdapter.hpp>
#include <InventoryAdapter.hpp>
#include <ItemTable.hpp>
#include <SessionSystem.hpp>
#include <StoryAdapter.hpp>

#include <doctest/doctest.h>

#include <cstdint>
#include <format>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "adapter_fixture.hpp"
#include "packages/game/inventory/tests/fixture.hpp"
#include "session_fixture.hpp"

namespace dwe::session::testing {

// Made-up cards in the shape dwx extracts: no card 0, then cards 1 and 2 of one species, card 1
// worth 100 merit; the prices and card 2's merit are the test's.
inline std::string madeUpCardTable(std::int32_t firstPrice, std::int32_t secondPrice,
                                   std::int32_t secondMerit) {
  return std::format("prices: [{}, {}]\ncards:\n"
                     "- {{index: 0, digimon: null, sprite_id: 5, merit_value: 0}}\n"
                     "- {{index: 1, digimon: \"kabu\", sprite_id: 0, merit_value: 100}}\n"
                     "- {{index: 2, digimon: \"kabu\", sprite_id: 1, merit_value: {}}}\n",
                     firstPrice, secondPrice, secondMerit);
}

// The game pack with a card table, the story the cards adapter keeps its counts in, and the
// evolution, the bag on `items` and the cards a shop test's new game plays with; the test adds its
// counter to `playing` and starts the game.
struct MadeUpCardPacks {
  MadeUpCardPacks(std::string_view cardTable, assets::ItemTable items)
      : packs{{"data/cards.yaml", cardTable}} {
    const game::evolution::testing::TableFixture forms;
    auto evolution = evolutionAdapter(packs, forms);
    auto bag = std::make_unique<InventoryAdapter>(
        InventoryAdapterDesc{.files = &packs.files(),
                             .items = std::move(items),
                             .effects = game::inventory::testing::fixtureEffects(),
                             .evolution = evolution.get()});
    auto table = assets::parseCardTable(cardTable);
    REQUIRE(table.has_value());
    auto held = std::make_unique<CardsAdapter>(story, std::move(*table), nullptr);
    inventory = bag.get();
    cards = held.get();
    playing.push_back(std::move(evolution));
    playing.push_back(std::move(bag));
    playing.push_back(std::move(held));
  }

  TestPacks packs;
  StoryAdapter story{StoryAdapterDesc{.files = &packs.files()}};
  InventoryAdapter* inventory = nullptr;
  CardsAdapter* cards = nullptr;
  std::vector<std::unique_ptr<SessionSystem>> playing;
};

} // namespace dwe::session::testing
