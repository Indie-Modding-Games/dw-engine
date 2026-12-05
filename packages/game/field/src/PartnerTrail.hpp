#pragma once

#include <MapDocument.hpp>
#include <PartnerFrame.hpp>

#include <array>
#include <cstdint>
#include <optional>
#include <vector>

namespace dwe::game::field {

// The cells the partner walks back through to the player while the player is out of its sight
// (map.c: partnerTickCollision, the PARTNER_WAYPOINT ring).
class PartnerTrail {
public:
  // map.c: getModelTile: the original's cell of a point.
  [[nodiscard]] static assets::CollisionCell cellOf(OriginalPoint point);
  // The centre of a cell (entityLookAtTile, tickPartnerWaypoints).
  [[nodiscard]] static OriginalPoint centreOf(assets::CollisionCell cell);

  // map.c: initializePartnerWaypoint: no trail, and the player's cell is the last one seen.
  void forget(OriginalPoint player);
  // One field frame: when the player changes cell out of the partner's sight, its last cell joins
  // the trail, unless the newest one is still in sight; in sight, no trail.
  void tick(const assets::MapCollision* map, OriginalPoint player, OriginalPoint partner);
  // One battle frame, after the fighters moved (battle_main.c: BTL_tickPartnerWaypointTrail): when
  // the fighting partner changes cell out of the player's sight, the cell it left goes at the head
  // of the trail (the one it heads for first) unless the head is still in its own sight, so after
  // the fight it walks back the way it came. `startBattle` takes its cell as the last one.
  void startBattle(OriginalPoint partner) { battleCell_ = cellOf(partner); }
  void tickBattle(const assets::MapCollision& map, OriginalPoint player, OriginalPoint partner);

  // The cell the partner heads for, while there is a trail.
  [[nodiscard]] std::optional<assets::CollisionCell> head() const;
  // map.c: popPartnerWaypoint: the reached cell leaves the trail.
  void pop();
  // The trail's cells, the oldest (the one it heads for) first.
  [[nodiscard]] std::vector<assets::CollisionCell> cells() const;

private:
  static constexpr std::int32_t Capacity = 30;

  [[nodiscard]] assets::CollisionCell& at(std::int32_t index);
  [[nodiscard]] const assets::CollisionCell& at(std::int32_t index) const;
  void dropSeen(const assets::MapCollision& map, assets::CollisionCell player);

  // PARTNER_WAYPOINT_X/Y, _CURRENT and _COUNT, and the player's cell last seen.
  std::array<assets::CollisionCell, Capacity> cells_{};
  std::int32_t current_ = 0;
  std::int32_t count_ = 0;
  assets::CollisionCell playerCell_{};
  // PARTNER_PREVIOUS_TILE: the partner's cell in the last battle frame.
  assets::CollisionCell battleCell_{};
};

} // namespace dwe::game::field
