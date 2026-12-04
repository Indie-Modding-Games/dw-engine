#pragma once

#include <dwe/assets/map_document.hpp>

#include <glm/vec3.hpp>

#include <memory>
#include <string>

#include "field/actors/FieldActor.hpp"

namespace dwe::app {

// A remote partner drawn at its species' size: a guest's on the host (a field body that follows
// that guest), the others' on a guest (from snapshots).
struct CoopPartner {
  std::unique_ptr<FieldActor> actor;
  std::string species;
  std::string failedSpecies;
  float scale = 1.0F;
  bool shown = false;
};
// Another player of a co-op game: a field body on the host (its guests), drawn only on a guest
// (the host and the other guests).
struct CoopBody {
  std::unique_ptr<FieldActor> player;
  CoopPartner partner;
  bool fieldBody = false;
  bool shown = false;
  // Its clip runs while the field waits (playCoopPlayerClip).
  bool sceneClip = false;
};
// Where moveCoopSelf puts the player on the map it changes to.
struct CoopArrival {
  std::string map;
  assets::SpawnPoint at;
  bool beside = false;
};
// Where co-op player `id` and its partner stand for a battle: its bodies in this field (a host's
// guest), or as drawn when another game runs it (a map lead's battles, #450).
struct CoopStanding {
  glm::vec3 player{};
  glm::vec3 partner{};
};

} // namespace dwe::app
