#pragma once

#include <BattleBoostedMoves.hpp>
#include <GameSession.hpp>

#include <doctest/doctest.h>

#include <utility>

#include "session_fixture.hpp"

namespace dwe::session::testing {

// The boosted techniques' section of the session's ruleset, read.
inline game::battle::BoostedMoveRules boostedMoveRules(GameSession& session) {
  const ruleset::Section* section =
      session.rules().store().current().section(game::battle::BoostedMovesSection);
  REQUIRE(section != nullptr);
  auto rules = game::battle::readBoostedMoveRules(*section);
  REQUIRE_MESSAGE(rules.has_value(), errorOf(rules));
  return std::move(*rules);
}

} // namespace dwe::session::testing
