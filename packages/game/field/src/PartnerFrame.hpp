#pragma once

#include <MapDocument.hpp>

#include <cstdint>
#include <functional>
#include <optional>

namespace dwe::game::field {

// A ground point in the original's axes and units (x as its memory holds it, z the other way from
// the world's).
struct OriginalPoint {
  std::int32_t x = 0;
  std::int32_t z = 0;

  friend bool operator==(const OriginalPoint&, const OriginalPoint&) = default;
};

// The partner's clips by the original's ids (partner.c: setPartnerIdle, setPartnerSlowWalking,
// partnerTickWalking).
inline constexpr std::int32_t PartnerIdleClip = 0;
inline constexpr std::int32_t PartnerIdleTiredClip = 1;
inline constexpr std::int32_t PartnerWalkClip = 2;
inline constexpr std::int32_t PartnerWalkTiredClip = 3;
inline constexpr std::int32_t PartnerRunClip = 4;

// What the partner's state says about how it stands and walks (partner.c).
struct PartnerMood {
  // setPartnerIdle, setPartnerSlowWalking: sleepy, tired, injured or sick, it stands and walks
  // tired.
  bool tired = false;
  // partnerTickWalking: unhappy (condition 0x10), it walks instead of running.
  bool unhappy = false;
  // updateConditionAnimation: the gesture of its first condition or its mood; nothing when it
  // just stands (setPartnerIdle).
  std::optional<std::int32_t> gesture;
};

// The clip the partner plays, and how many times one started, so the drawing side restarts it
// when the same clip starts again.
struct PartnerClip {
  std::int32_t id = PartnerIdleClip;
  std::uint32_t starts = 0;

  friend bool operator==(const PartnerClip&, const PartnerClip&) = default;
};

// What one frame of the partner's follow looks at.
struct PartnerFrame {
  const assets::MapCollision* map = nullptr;
  // The player where its own frame left it (the original ticks the player first).
  OriginalPoint player;
  std::int32_t playerRadius = 100;
  // Whether a step from `from` to `to` runs into an NPC (entityCheckEntityCollision on the
  // others).
  std::function<bool(OriginalPoint from, OriginalPoint to)> npcBlocks;
  PartnerMood mood;
  // randomLimit(n): a number from 0 to n - 1.
  std::function<std::int32_t(std::int32_t)> randomBelow;
};

} // namespace dwe::game::field
