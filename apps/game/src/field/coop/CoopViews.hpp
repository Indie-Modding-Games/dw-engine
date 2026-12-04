#pragma once

#include <dwe/assets/map_document.hpp>
#include <dwe/game/field/field.hpp>

#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "field/coop/CoopBody.hpp"

namespace dwe::app {

class ActorPoses;
class FieldCamera;
struct FieldCast;
struct FieldCore;

class CoopViews {
public:
  CoopViews(FieldCore& core, FieldCast& cast, ActorPoses& actorPoses, FieldCamera& fieldCamera)
      : core_(core), cast_(cast), actorPoses_(actorPoses), fieldCamera_(fieldCamera) {}
  // The other players this scene draws, by id (field bodies on the host, presented ones on a
  // guest).
  [[nodiscard]] std::vector<game::field::PlayerId> coopPlayers() const;
  // Where co-op player `id` is drawn now; nothing while it is hidden.
  [[nodiscard]] std::optional<game::field::CharacterState>
  coopDrawnPose(game::field::PlayerId id) const;
  // Where co-op player `id`'s partner is drawn now; nothing while it is hidden.
  [[nodiscard]] std::optional<glm::vec3> coopDrawnPartnerAt(game::field::PlayerId id) const;
  [[nodiscard]] std::optional<CoopStanding> coopStandingOf(game::field::PlayerId id) const;
  // Where co-op player `id`'s head lands in the window (fractions of it, outside 0..1 off it).
  // Nothing while it is not drawn in this field or the map's camera cannot project it.
  [[nodiscard]] std::optional<glm::vec2> coopHeadInWindow(game::field::PlayerId id) const;
  [[nodiscard]] std::optional<glm::vec3>
  coopPlayerNodePoint(game::field::PlayerId id, std::uint32_t node, glm::vec3 offset) const;
  // A co-op guest's own player, put where the host says (a PlayerCorrection, #354): on this map at
  // once; on another through a map change that arrives at `at` (the exit, if any, is the one the
  // host came in by, for the change's look; the place is `at` either way). `reload` loads this map
  // again too (a script's warp reset the room on the host); `beside` stands next to whoever is at
  // `at` instead (Field::spotBeside, «Go to»).
  void moveCoopSelf(const std::string& mapId, std::optional<std::int32_t> exit,
                    assets::SpawnPoint at, bool reload = false, bool beside = false);
  // Whether the field still goes to the map moveCoopSelf asked for.
  [[nodiscard]] bool movingCoopSelf() const { return coopArrival_.has_value(); }
  // The co-op arrival waiting for the map just entered, given once; one for another map is dropped.
  [[nodiscard]] std::optional<CoopArrival> claimArrival(std::string_view map);

private:
  FieldCore& core_;
  FieldCast& cast_;
  ActorPoses& actorPoses_;
  FieldCamera& fieldCamera_;
  std::optional<CoopArrival> coopArrival_;
};

} // namespace dwe::app
