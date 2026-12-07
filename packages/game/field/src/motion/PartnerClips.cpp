#include "motion/PartnerClips.hpp"

#include <PartnerFollow.hpp>

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace dwe::game::field {

namespace {

std::int32_t stepOf(float speed, float frameSeconds) {
  return static_cast<std::int32_t>(std::lround(speed * frameSeconds));
}

} // namespace

assets::ClipMotions defaultPartnerClips(const MoverRules& mover, float frameSeconds) {
  const auto walking = [&](float speed) {
    return assets::ClipMotion{.steps = {{}, {.side = 0, .forward = stepOf(speed, frameSeconds)}},
                              .repeatFrom = 1};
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

assets::ClipMotions withPartnerWalkSteps(assets::ClipMotions clips, const MoverRules& mover,
                                         float frameSeconds) {
  assets::carryRootless(clips, PartnerWalkClip, stepOf(mover.walkSpeed, frameSeconds));
  assets::carryRootless(clips, PartnerWalkTiredClip, stepOf(mover.walkSpeed, frameSeconds));
  assets::carryRootless(clips, PartnerRunClip, stepOf(mover.runSpeed, frameSeconds));
  return clips;
}

scene::Motion motionOfClip(std::int32_t clip) {
  if (clip == PartnerRunClip) {
    return scene::Motion::Run;
  }
  return clip == PartnerWalkClip || clip == PartnerWalkTiredClip ? scene::Motion::Walk
                                                                 : scene::Motion::Idle;
}

} // namespace dwe::game::field
