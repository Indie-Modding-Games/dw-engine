#include <DigimonTable.hpp>

#include <doctest/doctest.h>

#include "battle_effect_bodies.hpp"

namespace dwe::app {

TEST_CASE("an effect reads a species' size and joints, and only an added one's starting points") {
  assets::DigimonTable table;
  assets::DigimonRow& plain = table.digimon.emplace_back();
  plain.id = "plain";
  plain.boneCount = 9;
  plain.radius = 80;
  plain.height = 150;
  assets::DigimonRow& added = table.digimon.emplace_back(plain);
  added.id = "pack:new";
  added.boneCount = 20;
  added.radius = 130;
  added.effects.like = "plain";
  game::battle::EffectBody body;
  setEffectSpecies(body, &table, "plain");
  CHECK(body.radius == 80);
  CHECK(body.height == 150);
  CHECK(body.joints == 9);
  CHECK(body.effects == nullptr);
  setEffectSpecies(body, &table, "pack:new");
  CHECK(body.joints == 20);
  REQUIRE(body.effects != nullptr);
  CHECK(body.effects->like == "plain");
  CHECK(speciesRadius(&table, "pack:new") == 130);
  CHECK_FALSE(speciesRadius(&table, "missing").has_value());
  CHECK_FALSE(speciesRadius(nullptr, "plain").has_value());
}

} // namespace dwe::app
