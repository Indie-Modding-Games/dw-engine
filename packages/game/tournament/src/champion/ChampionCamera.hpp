#pragma once

#include <array>
#include <cstdint>

#include "show/ShowTypes.hpp"

namespace dwe::game::tournament {

// STD_setChampionCamera: the projection of the champion scene and of its letters.
inline constexpr std::int32_t ChampionProjection = 0x200;

// The champion scene's camera (STD_setChampionCamera, STD_tickChampionScene): behind the partner
// on the podium, it circles the partner while the podium lifts it, then climbs and zooms in once
// the pose is over.
class ChampionCamera {
public:
  // `partner`: its height and radius set the eye's distance and the point it looks at.
  explicit ChampionCamera(ShowBody partner);
  // Frame `frame` (from 1) of the lift, the partner's feet at `partnerY`.
  void circle(std::int32_t frame, std::int32_t partnerY);
  // Frame `frame` (from 0) of the climb.
  void climb(std::int32_t frame);
  [[nodiscard]] ShowView view() const { return view_; }

private:
  ShowBody body_;
  ShowView view_;
  // STD_CHAMPION_ORBIT_ANGLES: the camera's way round the partner as the podium lifts it.
  std::array<std::int32_t, 79> orbit_{};
};

} // namespace dwe::game::tournament
