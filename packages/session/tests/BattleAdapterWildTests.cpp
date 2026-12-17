#include <Battle.hpp>
#include <BattleAdapter.hpp>

#include <doctest/doctest.h>

#include <ostream>

#include "BattleAdapterRig.hpp"

namespace {

namespace wild_testing = dwe::session::testing;
using wild_testing::TestPacks;

TestPacks wildPacks() {
  return TestPacks{{"rules/wild/ruleset.yaml",
                    "id: wild\nname: wild\nversion: 0.1.0\ndescription: test\nextends: original\n"
                    "sections:\n  - battle_extras\n"},
                   {"rules/wild/battle_extras.yaml",
                    "wild_evolution:\n  targets: { foe: agum_copy }\n"
                    "  roll: { hp_percent: 95, chance: 100, chance_far: 100 }\n"}};
}

} // namespace

TEST_CASE("a plain wild fight gets its enemy's form only with the player's option on") {
  const TestPacks packs = wildPacks();
  wild_testing::battle_rig::BattleRigAdapters adapters;
  auto session = wild_testing::battle_rig::sessionWithBattle(packs, adapters, nullptr, "wild");
  REQUIRE(adapters.battle->tables().rules().extras.wildEvolution.on);
  auto request = wild_testing::battle_rig::duelWithFoe();
  request.enemies.front().level = 2;

  auto off = adapters.battle->start(*session, request);
  REQUIRE_MESSAGE(off.has_value(), wild_testing::errorOf(off));
  CHECK_FALSE(off->state().wildEvolution.has_value());

  adapters.battle->fighters().setWildEvolution(true);
  auto on = adapters.battle->start(*session, request);
  REQUIRE_MESSAGE(on.has_value(), wild_testing::errorOf(on));
  REQUIRE(on->state().wildEvolution.has_value());
  REQUIRE(on->state().wildEvolution->forms.front().has_value());
  CHECK(on->state().wildEvolution->forms.front()->species == "agum_copy");

  request.scripted = true;
  auto story = adapters.battle->start(*session, request);
  REQUIRE_MESSAGE(story.has_value(), wild_testing::errorOf(story));
  CHECK_FALSE(story->state().wildEvolution.has_value());
}
