#pragma once

#include <Evolution.hpp>
#include <EvolutionStrategies.hpp>
#include <SpeciesExtra.hpp>

#include <doctest/doctest.h>

#include <memory>
#include <optional>
#include <utility>

#include "fixture.hpp"

namespace dwe::game::evolution::testing {

// The original's evolution over the fixture's tables with a species extra on top.
inline Evolution evolutionWith(const TableFixture& fixture, const ruleset::SpeciesExtra& extra) {
  EvolutionTables tables = fixture.build();
  const auto used = tables.useExtra(extra);
  REQUIRE_MESSAGE(used.has_value(), testing::errorOf(used));
  auto built =
      Evolution::create(testing::originalRules(), std::move(tables),
                        std::make_unique<OriginalSelection>(), std::make_unique<OriginalScoring>());
  REQUIRE_MESSAGE(built.has_value(), testing::errorOf(built));
  return std::move(*built);
}

// What the periodic check would pick once due (the outlook's pick), nothing when the level never
// checks.
inline std::optional<Species> nextOf(const Evolution& evolution, const EvolutionInputs& inputs) {
  const EvolutionOutlook outlook = evolution.outlook(inputs, {});
  return outlook.checkHours ? outlook.next : std::nullopt;
}

} // namespace dwe::game::evolution::testing
