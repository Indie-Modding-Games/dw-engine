#include <BattleAdapter.hpp>

#include <doctest/doctest.h>

#include <ostream>

#include "BattleAdapterRig.hpp"

using dwe::session::testing::errorOf;
using dwe::session::testing::TestPacks;
using dwe::session::testing::battle_rig::BattleRigAdapters;
using dwe::session::testing::battle_rig::sessionWithBattle;

TEST_CASE("a ruleset's species patches give the partner its own type and move values") {
  // A ruleset with the hidden content's partner fields for the made-up partner.
  const TestPacks packs{
      {"rules/patched/ruleset.yaml",
       "id: patched\nname: patched\nversion: 0.1.0\ndescription: test\nextends: original\n"
       "sections:\n  - species_extra\n"},
      {"rules/patched/species_extra.yaml",
       "species:\n  agum:\n    partner_type: 3\n    partner_moves:\n"
       "      punch: { power: 240, iframes: 1 }\n"}};
  BattleRigAdapters adapters;
  auto session = sessionWithBattle(packs, adapters, nullptr, "patched");
  const auto fighter = adapters.battle->fighters().partnerCombatant(*session);
  REQUIRE_MESSAGE(fighter.has_value(), errorOf(fighter));
  CHECK(fighter->type == dwe::game::battle::DigimonType::Virus);
  const auto variant = fighter->moveVariants.find("punch");
  REQUIRE(variant != fighter->moveVariants.end());
  const auto& catalog = adapters.battle->tables().catalog();
  CHECK(catalog.at(variant->second).power == 240);
  CHECK(catalog.at(variant->second).iframes == 1);
  // Everyone else's punch is the table's.
  const auto table = catalog.find("punch");
  REQUIRE(table.has_value());
  CHECK(variant->second != *table);
  CHECK(catalog.at(*table).power == 30);
}

TEST_CASE("a species drawn at another size fights with its body at that size") {
  const TestPacks packs{
      {"rules/patched/ruleset.yaml",
       "id: patched\nname: patched\nversion: 0.1.0\ndescription: test\nextends: original\n"
       "sections:\n  - species_extra\n"},
      {"rules/patched/species_extra.yaml", "species:\n  agum:\n    field_scale: 0.5\n"}};
  BattleRigAdapters usualAdapters;
  auto usualSession = sessionWithBattle(packs, usualAdapters);
  const auto usual = usualAdapters.battle->fighters().partnerCombatant(*usualSession);
  REQUIRE_MESSAGE(usual.has_value(), errorOf(usual));
  BattleRigAdapters adapters;
  auto session = sessionWithBattle(packs, adapters, nullptr, "patched");
  const auto halved = adapters.battle->fighters().partnerCombatant(*session);
  REQUIRE_MESSAGE(halved.has_value(), errorOf(halved));
  REQUIRE(usual->radius > 0);
  CHECK(halved->radius == (usual->radius + 1) / 2);
  CHECK(halved->height == (usual->height + 1) / 2);
}

TEST_CASE("the battle adapter registers the battle and partner_moves sections' checks") {
  const TestPacks packs;
  BattleRigAdapters adapters;
  auto session = sessionWithBattle(packs, adapters);
  CHECK_FALSE(
      session->rules().store().setValue("partner_moves", "new_game_slot", "16").has_value());
  CHECK_FALSE(session->rules()
                  .store()
                  .setValue("partner_moves", "new_game_species_slots", "{agum: 16}")
                  .has_value());
  CHECK_FALSE(session->rules()
                  .store()
                  .setValue("partner_moves", "new_game_species_slots", "[2]")
                  .has_value());
  CHECK_FALSE(session->rules()
                  .store()
                  .setValue("battle", "consequences.elapsed_minutes", "soon")
                  .has_value());
}

TEST_CASE("the rules read again stay where the field and a running battle point at them") {
  // A tuned value or an option that changes the rules makes the session read them again; the
  // field's mood bubble and a running battle keep pointers to the rules, the effect points and
  // the move catalog, which must go on reading the new values instead of freed ones.
  const TestPacks packs;
  BattleRigAdapters adapters;
  auto session = sessionWithBattle(packs, adapters);
  const dwe::game::battle::BattleRules* rules = &adapters.battle->tables().rules();
  const dwe::game::battle::EffectRules* effects = adapters.battle->tables().effectRules();
  const dwe::game::battle::MoveCatalog* catalog = &adapters.battle->tables().catalog();
  REQUIRE(effects != nullptr);
  REQUIRE(session->rules()
              .store()
              .setValue("battle", "damage.partner_dealt_percent", "150")
              .has_value());
  session->tick(0.0);
  CHECK(&adapters.battle->tables().rules() == rules);
  CHECK(adapters.battle->tables().effectRules() == effects);
  CHECK(&adapters.battle->tables().catalog() == catalog);
  CHECK(rules->damage.partnerDealtPercent == 150);
  CHECK(catalog->find("punch").has_value());
}
