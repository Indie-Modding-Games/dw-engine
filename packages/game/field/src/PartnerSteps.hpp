#pragma once

#include <MapDocument.hpp>
#include <PartnerBody.hpp>
#include <PartnerFrame.hpp>

#include <cstdint>

namespace dwe::game::field {

// What entityCheckCollision found ahead of the partner.
enum class PartnerBlocker : std::uint8_t { None, Player, Npc, Map };

// The partner's square against the map, the player and the NPCs (map.c: entityCheckCollision,
// collisionGrace), and its distance to the player.
class PartnerSteps {
public:
  explicit PartnerSteps(std::int32_t radius) : radius_(radius) {}

  // The partner's radius (its species' radius in the original's table).
  [[nodiscard]] auto& radius(this auto& self) { return self.radius_; }
  // partner.c: the partner's closeness to the player: 0 it runs, 1 it walks, 2 it stands.
  [[nodiscard]] std::int32_t closeness(OriginalPoint partner, OriginalPoint player) const;
  // What the clip's next step forward runs into; `pastPlayer` leaves the player out.
  [[nodiscard]] PartnerBlocker check(const PartnerFrame& frame, const PartnerBody& body,
                                     bool pastPlayer) const;
  // map.c: collisionGrace(player, partner): past the player, the first free cardinal rotation of
  // the partner's eighth of a turn turns it at most 0x50 toward it; the blocked ones before it
  // cancel the step toward them. With none free it turns 32 and holds its step.
  void grace(const PartnerFrame& frame, PartnerBody& body) const;

private:
  [[nodiscard]] bool mapBlocks(const assets::MapCollision& map, OriginalPoint at,
                               OriginalPoint step) const;
  [[nodiscard]] bool playerBlocks(const PartnerFrame& frame, OriginalPoint to,
                                  OriginalPoint step) const;

  std::int32_t radius_;
};

} // namespace dwe::game::field
