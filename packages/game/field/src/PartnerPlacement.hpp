#pragma once

#include <FieldBodies.hpp>
#include <MapDocument.hpp>

#include <glm/vec3.hpp>

#include <cstdint>

namespace dwe::game::field {

class Field;

// Where the host's partner is put when following cannot bring it: next to the player, back from
// off screen, at a saved spot, out of the player's way, and its trail through a battle.
class PartnerPlacement {
public:
  PartnerPlacement(Field& field, const FieldBodies& bodies) : field_(&field), bodies_(&bodies) {}

  // Next to the player: behind it, on its trail, on its last cell or around it, on the first spot
  // clear of the map and of everyone.
  void placeNearPlayer();
  // A partner too far and out of view: on the first cell out of the camera's view along the line
  // from the player to it (map.c: getClosestTileOffScreen); whether there was one to stand on,
  // nearer than it is.
  bool placeOffScreen();
  // Puts the partner at `spot` if it fits there clear of the others; whether it did.
  bool placeAt(const assets::SpawnPoint& spot);
  // After a script lets the player go: a partner left against the player, in an NPC or hiding the
  // player from the camera steps off first; whether it took this tick.
  bool makeRoom(float seconds);
  // A battle's frames (battle_main.c: BTL_tickPartnerWaypointTrail): the fighting partner's cells
  // out of the player's sight go on its trail, which the release after the battle keeps.
  void startBattleTrail(glm::vec3 partner);
  void tickBattleTrail(glm::vec3 partner);
  // A battle started its partner's trail: the next release keeps it.
  [[nodiscard]] auto& battleTrail(this auto& self) { return self.battleTrail_; }
  [[nodiscard]] auto& stuckSeconds(this auto& self) { return self.stuckSeconds_; }
  // How many times the partner was placed next to the player because it was stuck or too far.
  [[nodiscard]] auto& teleports(this auto& self) { return self.teleports_; }
  // Set when a script lets the player go, until the partner has made room (makeRoom).
  [[nodiscard]] auto& makesRoom(this auto& self) { return self.makesRoom_; }

private:
  // The partner stands where it was put: its trail starts over from the player.
  void settle(glm::vec3 player);

  Field* field_;
  const FieldBodies* bodies_;
  float stuckSeconds_ = 0.0F;
  std::int32_t teleports_ = 0;
  bool makesRoom_ = false;
  bool battleTrail_ = false;
};

} // namespace dwe::game::field
