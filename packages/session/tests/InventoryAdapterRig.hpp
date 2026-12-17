#pragma once

#include <EvolutionAdapter.hpp>
#include <GameSession.hpp>
#include <InventoryAdapter.hpp>
#include <PartnerState.hpp>
#include <SaveStorage.hpp>

#include <doctest/doctest.h>

#include <cstdint>
#include <memory>
#include <utility>
#include <vector>

#include "AdapterRig.hpp"
#include "adapter_fixture.hpp"

// A new game with the evolution and inventory adapters on the made-up tables.
namespace dwe::session::testing::inventory_rig {

inline constexpr std::int32_t FullDiscipline = 100;
inline constexpr std::int32_t InventoryRigBits = 10'000;

struct InventoryRigAdapters {
  EvolutionAdapter* evolution = nullptr;
  InventoryAdapter* inventory = nullptr;
};

// The evolution and inventory adapters on the made-up tables, as session systems.
inline std::vector<std::unique_ptr<SessionSystem>> adapterSystems(const TestPacks& packs,
                                                                  InventoryRigAdapters& adapters) {
  const game::evolution::testing::TableFixture forms;
  auto evolution = evolutionAdapter(packs, forms);
  auto inventory = fixtureInventory(packs, evolution.get());
  adapters = {.evolution = evolution.get(), .inventory = inventory.get()};
  return systemsOf(std::move(evolution), std::move(inventory));
}

// A session with the evolution and inventory adapters on the made-up tables, its partner
// disciplined enough to take every item the rules let it.
inline std::unique_ptr<GameSession>
sessionWithItems(const TestPacks& packs, InventoryRigAdapters& adapters,
                 game::save::MemorySaveStorage* storage = nullptr) {
  auto session = newGameWith(packs, adapterSystems(packs, adapters), storage);
  game::partner::PartnerState state = session->partner().state();
  state.mood.discipline = FullDiscipline;
  REQUIRE(session->partner().lineage().restore(state).has_value());
  return session;
}

} // namespace dwe::session::testing::inventory_rig
