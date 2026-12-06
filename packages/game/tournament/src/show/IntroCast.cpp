#include "show/IntroCast.hpp"

#include <utility>

#include "show/ShowMath.hpp"

namespace dwe::game::tournament {

IntroCast::IntroCast(IntroFighter partner, IntroFighter rival)
    : fighters_{Fighter{.desc = std::move(partner), .mark = {}},
                Fighter{.desc = std::move(rival), .mark = {}}} {
  for (std::size_t i = 0; i < Count; ++i) {
    const IntroFighter& desc = fighters_.at(i).desc;
    figures_.at(i) = {
        .position = desc.start, .yaw = desc.yaw, .clip = IntroStanceClip, .starts = 0};
    fighters_.at(i).mark = {.x = desc.start.x - desc.walkIn, .z = desc.start.z};
  }
}

void IntroCast::play(std::size_t f, std::uint32_t clip) {
  IntroFigure& figure = figures_.at(f);
  figure.clip = clip;
  ++figure.starts;
  clipFrames_.at(f) = 0;
}

bool IntroCast::clipEnded(std::size_t f) const {
  const IntroFigure& figure = figures_.at(f);
  const auto found = fighters_.at(f).desc.clips.find(static_cast<std::int32_t>(figure.clip));
  if (found == fighters_.at(f).desc.clips.end()) {
    // A pose without its clip's length ends at once (the port's fallback).
    return figure.clip != IntroStanceClip && figure.clip != IntroRunClip;
  }
  return found->second.ended(clipFrames_.at(f));
}

void IntroCast::stepClip(std::size_t f) {
  IntroFigure& figure = figures_.at(f);
  const Fighter& who = fighters_.at(f);
  const auto found = who.desc.clips.find(static_cast<std::int32_t>(figure.clip));
  std::int32_t forward = 0;
  if (found != who.desc.clips.end()) {
    if (const auto step = found->second.stepAt(clipFrames_.at(f))) {
      forward = step->forward;
    }
  } else if (figure.clip == IntroRunClip) {
    forward = IntroRunFallbackStep;
  }
  ++clipFrames_.at(f);
  if (forward == 0) {
    return;
  }
  // anim.c: applyRootMomentum along its facing, which is toward where its run ends.
  const std::int32_t dx = who.mark.x - figure.position.x;
  const std::int32_t dz = who.mark.z - figure.position.z;
  const std::int32_t left = show::groundDistance(dx, dz);
  if (left == 0) {
    return;
  }
  figure.position.x += static_cast<std::int32_t>(static_cast<std::int64_t>(dx) * forward / left);
  figure.position.z += static_cast<std::int32_t>(static_cast<std::int64_t>(dz) * forward / left);
}

ShowBones IntroCast::bonesOf(std::size_t f, const std::optional<ShowBones>& bones) const {
  return bones.value_or(show::defaultBones(figures_.at(f).position, fighters_.at(f).desc.body));
}

} // namespace dwe::game::tournament
