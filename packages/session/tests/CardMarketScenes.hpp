#pragma once

#include <StoryAdapter.hpp>
#include <StoryScenes.hpp>

#include <doctest/doctest.h>

#include <cstdint>
#include <memory>

#include "CardMarketRig.hpp"
#include "packages/session/src/story_routines/routines.hpp"
#include "packages/session/src/story_scenes_context.hpp"

namespace dwe::session::testing {

// The story's scenes with the routines of the card shops.
[[nodiscard]] inline std::unique_ptr<StoryScenesContext> marketScenes(const CardMarketRig& rig,
                                                                      std::int64_t operand) {
  auto made = std::make_unique<StoryScenesContext>(StoryScenesDesc{.story = rig.systems.story});
  made->session = rig.session.get();
  made->setup.cardMarket = rig.market;
  made->rules.operandVariable = CardMarketAnswer;
  REQUIRE(registerCardMarketRoutine(*made));
  REQUIRE(registerCollectorRoutines(*made));
  REQUIRE(registerStoryImprovementRoutine(*made));
  REQUIRE(made->state().setVariable(CardMarketAnswer, operand).has_value());
  return made;
}

} // namespace dwe::session::testing
