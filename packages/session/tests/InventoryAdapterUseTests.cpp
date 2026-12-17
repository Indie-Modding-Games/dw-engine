#include <EvolutionAdapter.hpp>
#include <GameSession.hpp>
#include <InventoryAdapter.hpp>
#include <InventoryUse.hpp>
#include <ItemTable.hpp>
#include <ItemUseRules.hpp>
#include <PartnerEffects.hpp>
#include <PartnerState.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cstdint>
#include <format>
#include <memory>
#include <ostream>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "InventoryAdapterRig.hpp"
#include "adapter_fixture.hpp"

namespace items = dwe::game::inventory::testing;
using dwe::game::evolution::testing::TableFixture;
using dwe::game::inventory::UseOutcome;
using dwe::game::partner::Condition;
using dwe::game::partner::PartnerState;
using dwe::game::partner::Stat;
using dwe::session::InventoryAdapter;
using dwe::session::InventoryAdapterDesc;
using dwe::session::SessionSystem;
using dwe::session::testing::errorOf;
using dwe::session::testing::evolutionAdapter;
using dwe::session::testing::newGameWith;
using dwe::session::testing::systemsOf;
using dwe::session::testing::TestPacks;
using dwe::session::testing::inventory_rig::FullDiscipline;
using dwe::session::testing::inventory_rig::InventoryRigAdapters;
using dwe::session::testing::inventory_rig::InventoryRigBits;
using dwe::session::testing::inventory_rig::sessionWithItems;

namespace {

// A new game whose partner is down to 1 HP, with a tonic in the bag.
std::unique_ptr<dwe::session::GameSession> woundedWithTonic(const TestPacks& packs,
                                                            InventoryRigAdapters& adapters) {
  auto session = sessionWithItems(packs, adapters);
  PartnerState state = session->partner().state();
  state.stats.currentHp = 1;
  REQUIRE(session->partner().lineage().restore(state).has_value());
  adapters.inventory->inventory().add(items::handleOf(items::Tonic), 1);
  return session;
}

} // namespace

TEST_CASE(
    "each made-up item is in the original ruleset's refusal class of the original's item it stands in for") {
  using dwe::game::partner::RefusalCheck;
  struct Expected {
    std::string_view id;
    RefusalCheck check;
  };
  // Always: never taken; Discipline: below discipline_checked_below; FavoriteOnly: the rest.
  constexpr std::array<Expected, 19> Classes{{
      {.id = items::Tonic, .check = RefusalCheck::Discipline},
      {.id = items::Ether, .check = RefusalCheck::Discipline},
      {.id = items::Floppy, .check = RefusalCheck::Discipline},
      {.id = items::Bandage, .check = RefusalCheck::Discipline},
      {.id = items::Revival, .check = RefusalCheck::Discipline},
      {.id = items::PowerDisk, .check = RefusalCheck::Discipline},
      {.id = items::OmniDisk, .check = RefusalCheck::Discipline},
      {.id = items::ScriptChip, .check = RefusalCheck::Discipline},
      {.id = items::BrainChip, .check = RefusalCheck::Discipline},
      {.id = items::DoubleChip, .check = RefusalCheck::Discipline},
      {.id = items::Toilet, .check = RefusalCheck::Discipline},
      {.id = items::Charm, .check = RefusalCheck::Always},
      {.id = items::Bun, .check = RefusalCheck::FavoriteOnly},
      {.id = items::Steak, .check = RefusalCheck::FavoriteOnly},
      {.id = items::Crest, .check = RefusalCheck::FavoriteOnly},
      {.id = items::BigCrest, .check = RefusalCheck::FavoriteOnly},
      {.id = items::Rod, .check = RefusalCheck::Always},
      {.id = items::GateKey, .check = RefusalCheck::Always},
      {.id = items::Hidden, .check = RefusalCheck::FavoriteOnly},
  }};
  static_assert(Classes.size() == items::FixtureItems.size());
  const TestPacks packs;
  InventoryRigAdapters adapters;
  auto session = sessionWithItems(packs, adapters);
  const dwe::session::ItemRefusalRules& rules =
      adapters.inventory->parts().catalog.useRules().refusal;
  for (const Expected& expected : Classes) {
    CAPTURE(expected.id);
    const dwe::assets::ItemEntry& item = items::fixtureItems().at(items::handleOf(expected.id));
    if (rules.neverTaken.contains(item)) {
      CHECK(expected.check == RefusalCheck::Always);
    } else if (rules.disciplineChecked.contains(item)) {
      CHECK(expected.check == RefusalCheck::Discipline);
    } else {
      CHECK(expected.check == RefusalCheck::FavoriteOnly);
    }
  }
}

TEST_CASE("a healing item heals the partner within its maximum and is used up") {
  const TestPacks packs;
  InventoryRigAdapters adapters;
  auto session = woundedWithTonic(packs, adapters);
  const auto used =
      adapters.inventory->parts().partnerUse.use(*session, items::handleOf(items::Tonic));
  REQUIRE_MESSAGE(used.has_value(), errorOf(used));
  CHECK(used->outcome == UseOutcome::Used);
  const auto& stats = session->partner().state().stats;
  CHECK(stats.currentHp == std::min(1 + 500, stats.base[Stat::Hp]));
  CHECK(adapters.inventory->inventory().countOf(items::handleOf(items::Tonic)) == 0);
}

TEST_CASE("the feeding scene offers an item first and gives it once the partner ate it") {
  const TestPacks packs;
  InventoryRigAdapters adapters;
  auto session = woundedWithTonic(packs, adapters);
  const auto offered =
      adapters.inventory->parts().partnerUse.offer(*session, items::handleOf(items::Tonic));
  REQUIRE_MESSAGE(offered.has_value(), errorOf(offered));
  CHECK(offered->outcome == UseOutcome::Accepted);
  CHECK(session->partner().state().stats.currentHp == 1);
  CHECK(adapters.inventory->inventory().countOf(items::handleOf(items::Tonic)) == 1);
  const auto given =
      adapters.inventory->parts().partnerUse.give(*session, items::handleOf(items::Tonic));
  REQUIRE_MESSAGE(given.has_value(), errorOf(given));
  CHECK(given->outcome == UseOutcome::Used);
  CHECK(session->partner().state().stats.currentHp > 1);
  CHECK(adapters.inventory->inventory().countOf(items::handleOf(items::Tonic)) == 0);
}

TEST_CASE("food feeds the partner: energy, weight and the training boost of its flag's stats") {
  const TestPacks packs;
  InventoryRigAdapters adapters;
  auto session = sessionWithItems(packs, adapters);
  const PartnerState before = session->partner().state();
  adapters.inventory->inventory().add(items::handleOf(items::Steak), 1);
  const auto used =
      adapters.inventory->parts().partnerUse.use(*session, items::handleOf(items::Steak));
  REQUIRE_MESSAGE(used.has_value(), errorOf(used));
  REQUIRE(used->outcome == UseOutcome::Used);
  const PartnerState& after = session->partner().state();
  CHECK(after.weight == before.weight + 2);
  // Flag 1 is the offense (trn_reward.c), for 4 hours.
  CHECK(after.training.boost.stats.contains(Stat::Offense));
  CHECK_FALSE(after.training.boost.stats.contains(Stat::Brain));
  CHECK(after.training.boost.value == 2);
}

TEST_CASE("a chip raises the stats through the partner's gains and may lower the tamer level") {
  const TestPacks packs;
  InventoryRigAdapters adapters;
  auto session = sessionWithItems(packs, adapters);
  const PartnerState before = session->partner().state();
  adapters.inventory->inventory().add(items::handleOf(items::BrainChip), 1);
  const auto used =
      adapters.inventory->parts().partnerUse.use(*session, items::handleOf(items::BrainChip));
  REQUIRE_MESSAGE(used.has_value(), errorOf(used));
  REQUIRE(used->outcome == UseOutcome::Used);
  CHECK(session->partner().state().stats.base[Stat::Brain] == before.stats.base[Stat::Brain] + 50);
}

TEST_CASE("item.c handleChips: the auto pilot chip asks once for its map-head section") {
  const TestPacks packs;
  InventoryRigAdapters adapters;
  auto session = sessionWithItems(packs, adapters);
  CHECK_FALSE(adapters.inventory->parts().partnerUse.takeScriptSection().has_value());
  adapters.inventory->inventory().add(items::handleOf(items::ScriptChip), 1);
  const auto used =
      adapters.inventory->parts().partnerUse.use(*session, items::handleOf(items::ScriptChip));
  REQUIRE_MESSAGE(used.has_value(), errorOf(used));
  REQUIRE(used->outcome == UseOutcome::Used);
  // case 0x16: section 0x4dd.
  CHECK(adapters.inventory->parts().partnerUse.takeScriptSection() == 0x4DD);
  CHECK_FALSE(adapters.inventory->parts().partnerUse.takeScriptSection().has_value());
}

TEST_CASE("the partner never takes some items, and nothing is used up") {
  const TestPacks packs;
  InventoryRigAdapters adapters;
  auto session = sessionWithItems(packs, adapters);
  adapters.inventory->inventory().add(items::handleOf(items::Charm), 1);
  const auto used =
      adapters.inventory->parts().partnerUse.use(*session, items::handleOf(items::Charm));
  REQUIRE_MESSAGE(used.has_value(), errorOf(used));
  CHECK(used->outcome == UseOutcome::Refused);
  CHECK(adapters.inventory->inventory().countOf(items::handleOf(items::Charm)) == 1);
}

TEST_CASE("a fixed evolution item is refused away from its level and evolves the partner at it") {
  const TestPacks packs;
  InventoryRigAdapters adapters;
  auto session = sessionWithItems(packs, adapters);
  // The partner starts as a rookie (level 3); giga_hand asks for a champion (level 4).
  adapters.inventory->inventory().add(items::handleOf(items::BigCrest), 1);
  const auto refused =
      adapters.inventory->parts().partnerUse.use(*session, items::handleOf(items::BigCrest));
  REQUIRE_MESSAGE(refused.has_value(), errorOf(refused));
  CHECK(refused->outcome == UseOutcome::Refused);

  PartnerState state = session->partner().state();
  state.species = "species_b";
  REQUIRE(session->partner().lineage().restore(state).has_value());
  const auto used =
      adapters.inventory->parts().partnerUse.use(*session, items::handleOf(items::BigCrest));
  REQUIRE_MESSAGE(used.has_value(), errorOf(used));
  CHECK(used->outcome == UseOutcome::Used);
}

TEST_CASE(
    "a pack's food is a meal when item_use names its id, whatever number the engine gave it") {
  // A pack adds a food the engine numbered inside the original's meal range: only its id makes it a
  // meal.
  constexpr std::string_view HoneyBun = "my_mod:honey_bun";
  constexpr std::int32_t EngineNumber = 50;
  std::vector<dwe::assets::ItemEntry> entries{std::from_range, items::fixtureItems().entries()};
  entries.push_back(
      {.id = std::string{HoneyBun}, .index = EngineNumber, .originalIndex = false, .value = 10});
  dwe::assets::ItemEffectTable effects = items::fixtureEffects();
  dwe::assets::ItemEffectEntry food{.item = std::string{HoneyBun},
                                    .index = EngineNumber,
                                    .handler = dwe::assets::ItemHandler::Food};
  food.food = dwe::assets::FoodValues{.energy = 12, .weight = 1};
  effects.effects.push_back(std::move(food));

  const TestPacks packs;
  const TableFixture forms;
  auto evolution = evolutionAdapter(packs, forms);
  auto inventory = std::make_unique<InventoryAdapter>(
      InventoryAdapterDesc{.files = &packs.files(),
                           .items = dwe::assets::ItemTable{entries},
                           .effects = std::move(effects),
                           .evolution = evolution.get()});
  InventoryAdapter& adapter = *inventory;
  auto session = newGameWith(packs, systemsOf(std::move(evolution), std::move(inventory)));
  const auto feedHungry = [&] {
    PartnerState state = session->partner().state();
    state.mood.discipline = FullDiscipline;
    state.conditions.set(Condition::Hungry);
    state.hunger.energy = InventoryRigBits;
    REQUIRE(session->partner().lineage().restore(state).has_value());
    const dwe::assets::ItemHandle bun = adapter.items().handleOf(HoneyBun).value();
    adapter.inventory().add(bun, 1);
    const auto used = adapter.parts().partnerUse.use(*session, bun);
    REQUIRE_MESSAGE(used.has_value(), errorOf(used));
    REQUIRE(used->outcome == UseOutcome::Used);
    return !session->partner().state().conditions.has(Condition::Hungry);
  };
  CHECK_FALSE(feedHungry());

  // The ruleset adds it by id, with no code.
  REQUIRE(session->rules()
              .store()
              .setValue("item_use", "meals",
                        std::format("[{{from: 38, to: 70}}, {{from: 121, to: 122}}, {}]", HoneyBun))
              .has_value());
  session->tick(0.0);
  CHECK(feedHungry());
}
