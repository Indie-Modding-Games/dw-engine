#include <Battle.hpp>
#include <BattleAdapter.hpp>
#include <GameSession.hpp>
#include <Traits.hpp>

#include <doctest/doctest.h>

#include "BattleAdapterRig.hpp"

using dwe::session::testing::errorOf;
using dwe::session::testing::TestPacks;
namespace traits_rig = dwe::session::testing::battle_rig;

namespace {

// A ruleset whose made-up partner and foe both have a trait.
TestPacks traitPacks() {
  return TestPacks{
      {"rules/traited/ruleset.yaml",
       "id: traited\nname: traited\nversion: 0.1.0\ndescription: test\nextends: original\n"
       "sections:\n  - traits\n  - species_extra\n"},
      {"rules/traited/traits.yaml", "traits:\n  - id: strong\n    effects:\n"
                                    "      melee_damage_percent: 20\n"
                                    "  - id: young\n    until_level: 1\n    effects:\n"
                                    "      damage_taken_percent: -10\n"},
      {"rules/traited/species_extra.yaml",
       "species:\n  agum:\n    trait: strong\n  foe:\n    trait: young\n"}};
}

} // namespace

TEST_CASE("traits: the partner fights with its own, a species' trait holds up to its level") {
  const TestPacks packs = traitPacks();
  traits_rig::BattleRigAdapters adapters;
  auto session = traits_rig::sessionWithBattle(packs, adapters, nullptr, "traited");
  const auto& forms = adapters.battle->tables().forms();
  CHECK(forms.traitsOf("agum", 3).meleeDamagePercent == 20);
  CHECK(forms.traitsOf("foe", 1).damageTakenPercent == -10);
  CHECK(forms.traitsOf("foe", 2) == dwe::ruleset::TraitEffects{});
  CHECK(forms.traitsOf("nobody", 1) == dwe::ruleset::TraitEffects{});

  REQUIRE(session->partner().traits().held.size() == 1);
  auto partner = adapters.battle->fighters().partnerCombatant(*session);
  REQUIRE_MESSAGE(partner.has_value(), errorOf(partner));
  CHECK(partner->traits == session->partner().traits().effects);

  auto battle = adapters.battle->start(*session, traits_rig::duelWithFoe());
  REQUIRE_MESSAGE(battle.has_value(), errorOf(battle));
  CHECK(battle->state().partner().combatant.traits.meleeDamagePercent == 20);
  CHECK(battle->state().fighters.at(1).combatant.traits == dwe::ruleset::TraitEffects{});
}

TEST_CASE("traits: a ruleset without them gives the partner none") {
  const TestPacks packs;
  traits_rig::BattleRigAdapters adapters;
  auto session = traits_rig::sessionWithBattle(packs, adapters);
  CHECK(session->partner().traits().held.empty());
  auto partner = adapters.battle->fighters().partnerCombatant(*session);
  REQUIRE_MESSAGE(partner.has_value(), errorOf(partner));
  CHECK(partner->traits == dwe::ruleset::TraitEffects{});
}
