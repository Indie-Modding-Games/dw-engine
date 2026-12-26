#pragma once

#include <CoopAuthority.hpp>
#include <CoopProtocol.hpp>
#include <Field.hpp>
#include <MapDocument.hpp>

#include <string>
#include <vector>

#include "coop/world/CoopWorldState.hpp"

namespace dwe::app {

// A field character's pose as the session keeps it, and back (the wire's integral units).
[[nodiscard]] game::coop::PlayerPose coopPoseOf(std::string mapId,
                                                const game::field::CharacterState& state);
[[nodiscard]] game::field::CharacterState fieldStateOf(const game::coop::TrackedPose& pose);
[[nodiscard]] scene::Motion sceneMotionOf(game::coop::Motion motion);
// Where a pose puts a player arriving on its map (CoopViews::moveCoopSelf).
[[nodiscard]] assets::SpawnPoint coopSpawnOf(const game::coop::PlayerPose& pose);

// A message for one other player of the session.
struct CoopOutgoing {
  game::coop::PlayerId to = game::coop::HostPlayerId;
  game::coop::Message message;
};

// What a game takes from the shared world in a tick (#357): the messages to send, the other
// players' live map edits for its scene (applyCoopMapEdits), the shared facts they changed in its
// story and the ones its own scripts changed (for the NPCs its map head puts on the map:
// CoopNpcPresence).
struct CoopWorldShare {
  std::vector<CoopOutgoing> out;
  std::vector<game::coop::WorldEdit> mapEdits;
  // The map edits say how the map already was when this game came to it: nothing of them moves.
  bool arriving = false;
  std::vector<CoopFactChange> facts;
  std::vector<CoopFactChange> ownFacts;
};

} // namespace dwe::app
