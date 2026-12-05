#include "figures/LaneGaits.hpp"

#include <PartnerFollow.hpp>

namespace dwe::app {

bool LaneGaits::start(animation::AnimationPlayer& pose) {
  const auto walk = static_cast<std::uint32_t>(game::field::PartnerWalkClip);
  const auto run = static_cast<std::uint32_t>(game::field::PartnerRunClip);
  const bool hasWalk = pose.play(walk);
  const bool hasRun = pose.play(run);
  walkClip_ = hasWalk ? walk : run;
  runClip_ = hasRun ? run : walk;
  if (!hasWalk && !hasRun) {
    walkClip_ = runClip_ = 0;
  }
  clip_ = clipOf(runner_.gait());
  return pose.play(clip_);
}

void LaneGaits::advance(animation::AnimationPlayer& pose, float seconds) {
  // The legs stop while it turns at an end, unless the next lap's gait is another clip: then the
  // turn blends into it, from the stride where the last lap ended to the new clip's start.
  if (!runner_.turning() || switching_) {
    static_cast<void>(pose.advance(seconds));
  }
  const std::uint32_t lap = runner_.lap();
  runner_.advance(seconds);
  if (runner_.lap() != lap) {
    const std::uint32_t clip = clipOf(runner_.gait());
    switching_ = clip != clip_ && pose.play(clip, LaneRunner::TurnSeconds);
    if (switching_) {
      clip_ = clip;
    }
  }
  if (!runner_.turning()) {
    switching_ = false;
  }
}

} // namespace dwe::app
