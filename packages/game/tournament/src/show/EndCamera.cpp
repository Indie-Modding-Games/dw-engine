#include "show/EndCamera.hpp"

#include <CoreOriginalMath.hpp>

#include <algorithm>
#include <cstddef>
#include <utility>

#include "show/ShowMath.hpp"

namespace dwe::game::tournament {

namespace {

using core::original::atan4096;
using show::AngleMask;

// STD_tickCameraIntro: from frame 30 the turn grows, up to 0x5b a frame by frame 60
// (STD_interpolateClamped2).
constexpr std::int32_t TurnFrom = 0x1e;
constexpr std::int32_t TurnFull = 0x3c;
constexpr std::int32_t TurnTop = 0x5b;

// effect_common.c: processSomeArenaArrays with its slopes all 0 (initializeSomeArenaArrays): the
// value between the two keys around t, the step per key rounded first.
std::int32_t keyed(const std::array<std::int32_t, 22>& values, std::int32_t t) {
  // std_main.c: STD_D_8007A41C, the keys (frames) of the end camera; the last two are unused.
  static constexpr std::array<std::int32_t, 22> Keys{-1,  0,   30,  45,  60,  80,  100, 120,
                                                     140, 160, 180, 200, 220, 240, 260, 280,
                                                     300, 320, 340, 360, 360, 360};
  std::size_t lo = 0;
  std::size_t hi = Keys.size() - 1;
  while (lo < hi) {
    const std::size_t mid = (lo + hi) / 2;
    if (Keys.at(mid) < t) {
      lo = mid + 1;
    } else {
      hi = mid;
    }
  }
  if (lo > 0) {
    --lo;
  }
  lo = std::min(lo, Keys.size() - 2);
  const std::int32_t dx = Keys.at(lo + 1) - Keys.at(lo);
  if (dx == 0) {
    return values.at(lo);
  }
  const std::int32_t dt = t - Keys.at(lo);
  return values.at(lo) + (dt * ((values.at(lo + 1) - values.at(lo)) / dx));
}

std::int32_t randomBetween(ruleset::Random& random, std::int32_t low, std::int32_t high) {
  if (high == low) {
    return low;
  }
  if (high < low) {
    std::swap(low, high);
  }
  return low + random.below(high - low + 1);
}

} // namespace

EndCamera::EndCamera(ArenaPoint partner, ShowBody partnerBody, ArenaPoint rival, ShowBody rivalBody,
                     ruleset::Random& random)
    : target_(partnerBody) {
  const std::int32_t dx = rival.x - partner.x;
  const std::int32_t dz = rival.z - partner.z;
  angle_ = (-atan4096(dz, dx) + 0x7de) & AngleMask;
  const std::int32_t d = show::groundDistance(dx, dz) + 0x2bc;
  const std::int32_t far = std::max(d, 0x5dc);
  const std::int32_t around = partnerBody.radius * 3 * 2;
  distances_ = {d, d, far * 120 / 100, far * 80 / 100, around};
  heights_ = {rivalBody.height, rivalBody.height, rivalBody.height * 200 / 100,
              partnerBody.height * 380 / 100, partnerBody.height * 250 / 100};
  // The keys from 5 on: heights first, then distances, as STD_startCameraIntro draws them.
  for (std::size_t i = 5; i < heights_.size(); ++i) {
    heights_.at(i) = randomBetween(random, 0x50, partnerBody.height * 180 / 100);
  }
  for (std::size_t i = 5; i < distances_.size(); ++i) {
    distances_.at(i) = randomBetween(random, around * 90 / 100, around * 180 / 100);
  }
}

void EndCamera::tick() {
  if (frame_ >= TurnFrom) {
    angle_ += TurnTop * (std::min(frame_, TurnFull) - TurnFrom) / (TurnFull - TurnFrom);
  }
  ++frame_;
}

ShowView EndCamera::view(ArenaPoint rival, const std::optional<ShowBones>& rivalBones) const {
  // The ticks hang the camera on the rival (STD_D_8007B9D0.entity), at the partner's eye height.
  const std::int32_t frame = std::max(frame_ - 1, 0);
  ShowView view = show::viewFromBone(rivalBones.value_or(show::defaultBones(rival, {})), 0,
                                     angle_ & AngleMask, keyed(distances_, frame));
  view.target[1] = -(target_.height * 2) / 3;
  view.eye[1] = -keyed(heights_, frame);
  return view;
}

} // namespace dwe::game::tournament
