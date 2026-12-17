#include "champion/ChampionCamera.hpp"

#include <CoreOriginalMath.hpp>

#include <algorithm>
#include <cstddef>

#include "show/ShowMath.hpp"

namespace dwe::game::tournament {

namespace {

using core::original::rcos;
using core::original::rsin;

using show::AngleMask;
// STD_setChampionCamera: the eye 200 up, the radius twice plus 800 back.
constexpr std::int32_t EyeY = -0xc8;
constexpr std::int32_t EyeBack = 0x320;
// STD_CHAMPION_CAMERA_Y: the eye's climb (doubled) once the pose is over, until 2000 up; the
// projection grows 20 a frame for 7 frames.
constexpr std::array<std::int16_t, 8> ClimbY{-0x170, -0x205, -0x285, -0x2f2,
                                             -0x34a, -0x390, -0x3df, -0x3e8};
constexpr std::int32_t ClimbTop = -0x7cf;
constexpr std::int32_t ZoomFrames = 8;
constexpr std::int32_t ZoomStep = 0x14;

} // namespace

ChampionCamera::ChampionCamera(ShowBody partner)
    : body_(partner), view_{.eye = {0, EyeY, -(partner.radius * 2 + EyeBack)},
                            .target = {0, -partner.height * 2 / 3, 0},
                            .projection = ChampionProjection} {
  // STD_loadChampionModels: a quarter turn and a half, easing in over 40 frames and out over 39.
  constexpr std::int32_t Sweep = 0xa00;
  constexpr std::int32_t Steps = 0x28;
  for (std::int32_t i = 1; i <= Steps; ++i) {
    orbit_.at(static_cast<std::size_t>(i - 1)) = Sweep * (i * i) / (Steps * Steps);
  }
  for (std::int32_t i = 0; i < Steps - 1; ++i) {
    orbit_.at(static_cast<std::size_t>(i + Steps)) =
        2 * Sweep - orbit_.at(static_cast<std::size_t>(0x26 - i));
  }
}

void ChampionCamera::circle(std::int32_t frame, std::int32_t partnerY) {
  // RotMatrix about y applied to (0, 0, -distance): the eye goes round, its height kept.
  const std::int32_t angle = orbit_.at(static_cast<std::size_t>(frame - 1)) & AngleMask;
  const std::int64_t back = -(body_.radius * 2 + EyeBack);
  view_.eye[0] = static_cast<std::int32_t>((rsin(angle) * back) >> 12);
  view_.eye[2] = static_cast<std::int32_t>((rcos(angle) * back) >> 12);
  view_.target[1] = partnerY - body_.height * 2 / 3;
}

void ChampionCamera::climb(std::int32_t frame) {
  if (view_.eye[1] >= ClimbTop) {
    view_.eye[1] = ClimbY.at(static_cast<std::size_t>(std::min<std::int32_t>(
                       frame, static_cast<std::int32_t>(ClimbY.size()) - 1))) *
                   2;
  }
  if (frame + 1 < ZoomFrames) {
    view_.projection += ZoomStep;
  }
}

} // namespace dwe::game::tournament
