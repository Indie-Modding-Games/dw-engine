#include <GameSession.hpp>
#include <InventoryAdapter.hpp>
#include <InventoryUse.hpp>
#include <PartnerSpecies.hpp>
#include <PartnerState.hpp>

#include <doctest/doctest.h>

#include <memory>
#include <ostream>
#include <string>
#include <utility>

#include "AdapterRig.hpp"
#include "InventoryAdapterRig.hpp"
#include "adapter_fixture.hpp"

namespace items = dwe::game::inventory::testing;
using dwe::game::inventory::UseOutcome;
using dwe::game::partner::MoodState;
using dwe::game::partner::SpeciesTable;
using dwe::session::GameSession;
using dwe::session::testing::errorOf;
using dwe::session::testing::evolutionAdapter;
using dwe::session::testing::fixtureInventory;
using dwe::session::testing::madeUpSpecies;
using dwe::session::testing::startedSession;
using dwe::session::testing::systemsOf;
using dwe::session::testing::TestPacks;
using dwe::session::testing::testSessionDesc;
using dwe::session::testing::inventory_rig::adapterSystems;
using dwe::session::testing::inventory_rig::InventoryRigAdapters;

namespace {

// The fixture forms, each one care-free (care: { free: true }).
std::shared_ptr<const SpeciesTable> careFreeForms() {
  SpeciesTable table;
  for (const dwe::game::evolution::testing::FixtureForm& form :
       dwe::game::evolution::testing::FixtureForms) {
    auto species =
        madeUpSpecies(std::string{form.id}, static_cast<dwe::game::partner::Level>(form.level));
    species.careFree = true;
    table.add(std::move(species));
  }
  return std::make_shared<const SpeciesTable>(std::move(table));
}

// A new game whose partner is care-free, with the evolution and inventory adapters.
std::unique_ptr<GameSession> careFreeSession(const TestPacks& packs,
                                             InventoryRigAdapters& adapters) {
  dwe::session::SessionDesc desc = testSessionDesc(packs.files());
  desc.species = careFreeForms();
  desc.systems = adapterSystems(packs, adapters);
  return startedSession(std::move(desc));
}

} // namespace

TEST_CASE("care-free: food from the bag is refused and stays in the bag; a healing item works") {
  const TestPacks packs;
  InventoryRigAdapters adapters;
  auto session = careFreeSession(packs, adapters);
  REQUIRE(session->partner().species().careFree);
  adapters.inventory->inventory().add(items::handleOf(items::Steak), 1);
  const auto fed =
      adapters.inventory->parts().partnerUse.use(*session, items::handleOf(items::Steak));
  REQUIRE_MESSAGE(fed.has_value(), errorOf(fed));
  CHECK(fed->outcome == UseOutcome::Refused);
  CHECK(adapters.inventory->inventory().countOf(items::handleOf(items::Steak)) == 1);

  dwe::game::partner::PartnerState wounded = session->partner().state();
  wounded.stats.currentHp = 1;
  REQUIRE(session->partner().lineage().restore(wounded).has_value());
  adapters.inventory->inventory().add(items::handleOf(items::Tonic), 1);
  const auto healed =
      adapters.inventory->parts().partnerUse.use(*session, items::handleOf(items::Tonic));
  REQUIRE_MESSAGE(healed.has_value(), errorOf(healed));
  CHECK(healed->outcome == UseOutcome::Used);
  CHECK(session->partner().state().stats.currentHp > 1);
}

TEST_CASE("care-free: the session's praise and scold leave the partner as it was") {
  const TestPacks packs;
  InventoryRigAdapters adapters;
  auto session = careFreeSession(packs, adapters);
  const MoodState before = session->partner().state().mood;
  session->care().praise();
  session->care().scold();
  CHECK(session->partner().state().mood == before);
}
