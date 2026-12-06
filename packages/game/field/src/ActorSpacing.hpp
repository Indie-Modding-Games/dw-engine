#pragma once

#include <FieldBodies.hpp>
#include <FieldNpcs.hpp>
#include <MapDocument.hpp>
#include <OverlapWatch.hpp>

#include <glm/vec3.hpp>

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace dwe::game::field {

class Field;

// Whether two characters' squares overlap deep enough to stand in each other: by more than half
// their summed half sides on both axes. The original's squares are wide, and a partner stopped by
// the player on a diagonal overlaps it by a corner (partner.c:971 measures a circle).
[[nodiscard]] bool bodiesOverlap(const GroundSquare& a, const GroundSquare& b);

// Where the characters stand against each other: the release rule after something held them,
// placements and the overlap watch (apps/docs/modules/game/field.md, "Posiciones").
class ActorSpacing {
public:
  ActorSpacing(Field& field, FieldBodies& bodies);

  // Something that held the characters let them go: a script, a care scene, a battle, a gym
  // course, a map entry or load (the engine's). The partner's trail and stuck time and the
  // player's last cell start over, and on the next tick the field runs unheld, separate puts a
  // partner standing in someone or in a wall, or a player in a wall, on the nearest free spot;
  // NPCs stay where they are. After a script, it waits for the partner to make room on foot first.
  // An NPC put on the map or let go asks for the same check by itself.
  void releaseHandoff(std::string_view why);
  // A loaded game (an engine rule: dwe saves anywhere, the original only where no enemy stands):
  // until the player first moves (or the map changes), the release rule also takes him out of an
  // NPC's square he stands in (a wild enemy the map's entry script spawns where he was saved), to
  // the nearest free spot, at once rather than after the partner made room, so a load never starts
  // a battle by itself.
  void yieldOnLoad() { yields_ = true; }
  [[nodiscard]] auto& yields(this auto& self) { return self.yields_; }
  // Puts the player, the partner or an NPC at a place and facing at once, drawn there with no move
  // in between (the console's place command, which starts a run where a trace of the original
  // starts). It lets go as above, but nothing moves them off it: no release check and no making
  // room, as the original's characters stand where its trace starts.
  void placeAt(scene::Entity entity, glm::vec3 position, float yaw);
  // Moves the player and its partner next to it as a map entry does; a scripted partner stays.
  void placePlayerWithPartner(assets::SpawnPoint spot);
  // Where the player stands beside someone at `at` (co-op «Go to», #450): the nearest free spot
  // clear of that one, its sides first, reached from `at` without a wall between, facing it; `at`
  // itself if there is none. The partner then comes along as on any placement.
  [[nodiscard]] assets::SpawnPoint spotBeside(assets::SpawnPoint at) const;
  // The release rule now, the engine's (the original has none): the partner in a wall cell or deep
  // in another's collision square (bodiesOverlap), or the player in a wall cell, goes to the
  // nearest spot where it fits on the grid, touches nobody, reaches from where it stood and warps
  // nothing. NPCs never move: the original keeps them where the map, their path or a script put
  // them, even on a wall cell (a bed, behind a counter). How many it moved.
  std::int32_t separate(std::string_view why);
  void requestSeparation(std::string_view why);
  // The release check asked for, once the partner has made room (at once for a loaded game's
  // player).
  void separateDue();
  // The partner's collision size, its species' radius (the original's species table): it sizes
  // the grid collision, the NPCs' and the follow distances (partner.c:971), and asks for the
  // release check when it changes, as a bigger partner after an evolution may stand in someone.
  // Zero or less keeps the size.
  void setPartnerRadius(float radius);
  // Whether a character a script walks to another runs into anyone on its next step (tamer.c:
  // tickEntityWalkTo, map.c: entityCheckCollision against every character). The step is its clip's
  // momentum, forward along its facing (entityMoveForward): none on the clip's first frame, as
  // startAnimation clears it. The player tests its whole square, as on the field, and anyone else
  // only the edges it moves toward.
  [[nodiscard]] bool scriptWalkBumps(scene::Entity walker) const;
  [[nodiscard]] auto& watch(this auto& self) { return self.watch_; }

private:
  Field* field_;
  FieldBodies* bodies_;
  // Until the player first moves or the map changes (yieldOnLoad).
  bool yields_ = false;
  // The release check waiting for the next unheld tick, and why.
  std::optional<std::string> due_;
  OverlapWatch watch_;
};

} // namespace dwe::game::field
