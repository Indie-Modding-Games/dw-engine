#include "motion/PartnerClips.hpp"

#include <dwe/game/field/partner_follow.hpp>

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace dwe::game::field {

assets::ClipMotions defaultPartnerClips(const MoverRules& mover, float frameSeconds) {
  const auto walking = [&](float speed) {
    const auto step = static_cast<std::int32_t>(std::lround(speed * frameSeconds));
    return assets::ClipMotion{.steps = {{}, {.side = 0, .forward = step}}, .repeatFrom = 1};
  };
  const auto standFrames = static_cast<std::size_t>(std::lround(1.0F / frameSeconds));
  const assets::ClipMotion standing{.steps = std::vector<assets::RootStep>(standFrames),
                                    .repeatFrom = 1};
  return {{PartnerIdleClip, standing},
          {PartnerIdleTiredClip, standing},
          {PartnerWalkClip, walking(mover.walkSpeed)},
          {PartnerWalkTiredClip, walking(mover.walkSpeed)},
          {PartnerRunClip, walking(mover.runSpeed)}};
}

scene::Motion motionOfClip(std::int32_t clip) {
  if (clip == PartnerRunClip) {
    return scene::Motion::Run;
  }
  return clip == PartnerWalkClip || clip == PartnerWalkTiredClip ? scene::Motion::Walk
                                                                 : scene::Motion::Idle;
}

} // namespace dwe::game::field
