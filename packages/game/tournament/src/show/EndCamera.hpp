#pragma once

#include <RulesetRandom.hpp>
#include <Tournament.hpp>

#include <array>
#include <cstdint>
#include <optional>

#include "show/ShowTypes.hpp"

namespace dwe::game::tournament {

// STD_startCameraIntro and STD_tickCameraIntro: as a match ends the camera hangs on the rival at
// the partner's eye height and circles it, ever faster after 30 frames, its distance and height
// following key frames, some drawn at random.
class EndCamera {
public:
  EndCamera(ArenaPoint partner, ShowBody partnerBody, ArenaPoint rival, ShowBody rivalBody,
            ruleset::Random& random);
  void tick();
  [[nodiscard]] ShowView view(ArenaPoint rival, const std::optional<ShowBones>& rivalBones) const;

private:
  ShowBody target_;
  std::int32_t frame_ = 0;
  std::int32_t angle_ = 0;
  std::array<std::int32_t, 22> distances_{};
  std::array<std::int32_t, 22> heights_{};
};

} // namespace dwe::game::tournament
