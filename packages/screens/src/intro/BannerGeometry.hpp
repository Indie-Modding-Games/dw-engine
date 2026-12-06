#pragma once

#include <BattleIntroBanner.hpp>

#include <array>
#include <cstdint>

namespace dwe::screens::intro {

// A piece of the banner is an 8 x 12 cell of its plane.
inline constexpr std::int32_t PieceWidth = 8;
inline constexpr std::int32_t PieceHeight = 12;
// The centre of the original's 320 x 240 screen, which the banner's plane is drawn about.
inline constexpr float ScreenCentreX = 160.0F;
inline constexpr float ScreenCentreY = 120.0F;

// A piece's turn in the burst, in 4096ths of a full turn about x, y and z.
using Angles = std::array<std::int32_t, 3>;

struct ScreenPoint {
  float x = 0.0F;
  float y = 0.0F;
};

// The first corner of a bursting piece on the screen (BTL_renderBattleStartTextBurst's ft->x0,
// y0): (-4, -6) turned by its angles, from half a piece up and left of where the banner had it.
[[nodiscard]] ScreenPoint burstCorner(std::int32_t x, std::int32_t y, const Angles& angles);
// The rectangle a piece of the plane covers on the screen: `width` wide from (x, y), a piece high.
[[nodiscard]] BannerPiece placedBounds(float x, float y, float width);
// The rectangle a bursting piece covers on the screen, turned about its centre.
[[nodiscard]] BannerPiece burstBounds(std::int32_t x, std::int32_t y, const Angles& angles);

} // namespace dwe::screens::intro
