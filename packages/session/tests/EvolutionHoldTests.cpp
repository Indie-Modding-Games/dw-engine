#include <EvolutionAdapter.hpp>
#include <GameSession.hpp>
#include <PartnerEvents.hpp>
#include <PartnerState.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <optional>
#include <ostream>
#include <string>
#include <vector>

#include "EvolutionRig.hpp"

using dwe::game::partner::EventKind;
using dwe::game::partner::PartnerEvent;
using dwe::session::testing::errorOf;
using namespace evolution_rig;

namespace {

// The evolution into koro the check held, applied.
void commitHeldKoro(EvolutionGame& game) {
  CHECK(game.adapter->parts().hold.heldTarget() == std::optional<std::string>{"koro"});
  CHECK(game.adapter->parts().actions.commitHeld(*game.session));
  CHECK(game.session->partner().state().species == "koro");
}

} // namespace

TEST_CASE("hold to cancel: the periodic check's evolution waits for its scene to apply it") {
  EvolutionGame game;
  game.adapter->parts().hold.setHoldNaturalEvolutions(true);
  dueBaby(*game.session);
  playTenth(*game.session);
  CHECK(game.session->partner().state().species == "bota");
  CHECK(game.adapter->parts().hold.heldTarget() == std::optional<std::string>{"koro"});
  CHECK(game.adapter->parts().record.takeEvolutions().empty());
  game.session->tick(0.1);
  commitHeldKoro(game);
  CHECK_FALSE(game.adapter->parts().hold.heldTarget());
  CHECK(game.adapter->parts().record.takeEvolutions().size() == 1);
}

TEST_CASE(
    "hold to cancel: the held evolution's Evolved event reaches its scene once, at the commit") {
  EvolutionGame game;
  game.adapter->parts().hold.setHoldNaturalEvolutions(true);
  dueBaby(*game.session);
  playTenth(*game.session);
  (void)game.session->care().takePartnerEvents();
  const auto evolvedCount = [](const std::vector<PartnerEvent>& events) {
    return std::ranges::count(events, EventKind::Evolved, &PartnerEvent::kind);
  };
  // The scene applies it while the field is held: no session tick routes the partner's events.
  CHECK(game.adapter->parts().actions.commitHeld(*game.session));
  CHECK(evolvedCount(game.session->care().takePartnerEvents()) == 1);
  // The field goes on after the scene: the evolution is not shown again.
  game.session->tick(0.1);
  CHECK(evolvedCount(game.session->care().takePartnerEvents()) == 0);
  CHECK_FALSE(game.adapter->parts().actions.commitHeld(*game.session));
}

TEST_CASE("hold to cancel: a stopped evolution keeps the partner and comes back after a sleep") {
  EvolutionGame game;
  game.adapter->parts().hold.setHoldNaturalEvolutions(true);
  dueBaby(*game.session);
  playTenth(*game.session);
  REQUIRE(game.adapter->parts().hold.heldTarget());
  game.adapter->parts().hold.cancelHeld();
  CHECK_FALSE(game.adapter->parts().hold.heldTarget());
  CHECK(game.adapter->parts().hold.checkPaused());
  CHECK(game.session->partner().state().species == "bota");
  CHECK(game.session->partner().state().evolution.hours == BabyHours);
  for (int frame = 0; frame < 5; ++frame) {
    game.session->tick(0.1);
  }
  CHECK_FALSE(game.adapter->parts().hold.heldTarget());
  CHECK(game.session->partner().state().species == "bota");
  game.adapter->routePartnerEvent(*game.session, {.kind = EventKind::Slept});
  CHECK_FALSE(game.adapter->parts().hold.checkPaused());
  game.session->tick(0.1);
  commitHeldKoro(game);
}

TEST_CASE("hold to cancel: a story script's evolution applies at once and cannot be stopped") {
  EvolutionGame game;
  game.adapter->parts().hold.setHoldNaturalEvolutions(true);
  const auto evolved = game.adapter->parts().actions.evolveByScript(*game.session, "species_b");
  REQUIRE_MESSAGE(evolved.has_value(), errorOf(evolved));
  CHECK(game.session->partner().state().species == "species_b");
  CHECK_FALSE(game.adapter->parts().hold.heldTarget());
}

TEST_CASE("hold to cancel off: the periodic check's evolution applies at once, as the original") {
  EvolutionGame game;
  dueBaby(*game.session);
  playTenth(*game.session);
  CHECK(game.session->partner().state().species == "koro");
  CHECK_FALSE(game.adapter->parts().hold.heldTarget());
  game.adapter->parts().hold.cancelHeld();
  CHECK_FALSE(game.adapter->parts().hold.checkPaused());
}
