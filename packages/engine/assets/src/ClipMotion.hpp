#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <vector>

namespace dwe::assets {

// One frame of a clip's root motion (anim.c: tickMomentum, applyRootMomentum), in the character's
// own axes: `forward` along its facing, `side` along its model's x axis (its left).
struct RootStep {
  std::int32_t side = 0;
  std::int32_t forward = 0;

  friend bool operator==(const RootStep&, const RootStep&) = default;
};

// A clip of a character's model as the original plays it, one entry a frame: steps[k] moves the
// character on the clip's frame k (0 the frame it starts). A clip that repeats forever goes on from
// repeatFrom after its last frame; any other ends there (anim.c: tickAnimation clears animFlag
// bit 0), so its length is steps.size().
struct ClipMotion {
  std::vector<RootStep> steps;
  std::optional<std::size_t> repeatFrom;
  // The model moves no root on this clip: whoever plays it carries the character (carryRootless).
  bool rootless = false;

  [[nodiscard]] std::size_t length() const { return steps.size(); }
  // The step of frame `frame`; nothing once a clip that does not repeat has ended.
  [[nodiscard]] std::optional<RootStep> stepAt(std::size_t frame) const {
    if (frame < steps.size()) {
      return steps[frame];
    }
    if (!repeatFrom || *repeatFrom >= steps.size()) {
      return std::nullopt;
    }
    const std::size_t period = steps.size() - *repeatFrom;
    return steps[*repeatFrom + ((frame - steps.size()) % period)];
  }
  [[nodiscard]] bool ended(std::size_t frame) const { return !repeatFrom && frame >= steps.size(); }
};

// Every clip of a character's model, by the original's animation id.
using ClipMotions = std::map<std::int32_t, ClipMotion>;

// Gives a clip with no root motion a step of `forward` a frame, so its character still goes at its
// own speed; a clip that moves, or one the model lacks, stays as it is.
inline void carryRootless(ClipMotions& clips, std::int32_t clip, std::int32_t forward) {
  const auto found = clips.find(clip);
  if (found != clips.end() && found->second.rootless) {
    std::ranges::fill(found->second.steps, RootStep{.side = 0, .forward = forward});
  }
}

} // namespace dwe::assets
