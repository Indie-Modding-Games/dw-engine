#pragma once

#include <EvolutionAdapter.hpp>
#include <GameSession.hpp>
#include <InventoryAdapter.hpp>
#include <PartnerState.hpp>
#include <SaveAutosave.hpp>
#include <SessionSystem.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <memory>
#include <utility>
#include <vector>

#include "packages/game/inventory/tests/fixture.hpp"
#include "session_fixture.hpp"

// What the battle and inventory adapters' tests share.
namespace dwe::session::testing {

// The systems of a session, in the order given.
template <typename... System>
std::vector<std::unique_ptr<SessionSystem>> systemsOf(std::unique_ptr<System>... systems) {
  std::vector<std::unique_ptr<SessionSystem>> all;
  (all.push_back(std::move(systems)), ...);
  return all;
}

// The inventory adapter on the inventory tests' made-up items (or `items`), its evolution items
// going to `evolution` (nullptr: nowhere).
inline std::unique_ptr<InventoryAdapter>
fixtureInventory(const TestPacks& packs, EvolutionAdapter* evolution,
                 assets::ItemTable items = game::inventory::testing::fixtureItems()) {
  return std::make_unique<InventoryAdapter>(
      InventoryAdapterDesc{.files = &packs.files(),
                           .items = std::move(items),
                           .effects = game::inventory::testing::fixtureEffects(),
                           .evolution = evolution});
}

// Plays on past the save rules' coalescing seconds and says whether an autosave for `reason` was
// written.
inline bool autosavedFor(GameSession& session, game::save::AutosaveReason reason) {
  constexpr int CoalescingTicks = 3;
  session.clock().setSpeed(1.0);
  for (int tick = 0; tick < CoalescingTicks; ++tick) {
    session.tick(1.0);
    if (const auto autosave = session.autosave().takeAutosaved()) {
      return std::ranges::find(autosave->reasons, reason) != autosave->reasons.end();
    }
  }
  return false;
}

// The partner's state changed by `change`, restored into it.
template <typename Change>
void changePartner(GameSession& session, Change change) {
  game::partner::PartnerState state = session.partner().state();
  change(state);
  REQUIRE(session.partner().lineage().restore(state).has_value());
}

} // namespace dwe::session::testing
