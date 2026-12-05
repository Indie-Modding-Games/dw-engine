#include "intro/BannerGeometry.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <numbers>

namespace dwe::screens::intro {
namespace {

constexpr float FullTurn = 4096.0F;

// The banner's plane (battle_effect.c: BTL_BATTLE_START_TEXT_MATRIX, in 4096ths) and the projection
// it is drawn with (GsSetProjection(0x200)), about the screen's centre.
constexpr float MatrixOne = 4096.0F;
constexpr std::array<std::array<float, 3>, 3> PlaneMatrix{{
    {0x100a / MatrixOne, 0.0F, 0.0F},
    {0.0F, 0x08e4 / MatrixOne, -0x0d67 / MatrixOne},
    {0.0F, 0x0d5e / MatrixOne, 0x08e9 / MatrixOne},
}};
constexpr std::array<float, 3> PlaneOffset{0.0F, -2.0F, 724.0F};
constexpr float Projection = 512.0F;

struct Point3 {
  float x = 0.0F;
  float y = 0.0F;
  float z = 0.0F;
};

// A point of the banner's plane on the screen, as the GTE puts it (rtps).
ScreenPoint project(Point3 point) {
  const std::array<float, 3> in{point.x, point.y, point.z};
  std::array<float, 3> out = PlaneOffset;
  for (std::size_t row = 0; row < out.size(); ++row) {
    for (std::size_t column = 0; column < in.size(); ++column) {
      out.at(row) += PlaneMatrix.at(row).at(column) * in.at(column);
    }
  }
  const float depth = std::max(out[2], 1.0F);
  return {.x = ScreenCentreX + (Projection * out[0] / depth),
          .y = ScreenCentreY + (Projection * out[1] / depth)};
}

// The rectangle round the screen points of four corners.
BannerPiece boundsOf(const std::array<ScreenPoint, 4>& corners) {
  auto [minX, maxX] = std::ranges::minmax(corners, {}, &ScreenPoint::x);
  auto [minY, maxY] = std::ranges::minmax(corners, {}, &ScreenPoint::y);
  return {.x = minX.x,
          .y = minY.y,
          .width = maxX.x - minX.x,
          .height = maxY.y - minY.y,
          .texture = 0,
          .trail = 0.0F,
          .trailLeft = false};
}

// RotMatrix: the turn of a bursting piece, about x, then y, then z.
Point3 rotate(Point3 point, const Angles& angles) {
  const auto radians = [](std::int32_t angle) {
    return static_cast<float>(angle) / FullTurn * 2.0F * std::numbers::pi_v<float>;
  };
  const float ax = radians(angles[0]);
  const float ay = radians(angles[1]);
  const float az = radians(angles[2]);
  Point3 out = point;
  out = {.x = out.x,
         .y = (out.y * std::cos(ax)) - (out.z * std::sin(ax)),
         .z = (out.y * std::sin(ax)) + (out.z * std::cos(ax))};
  out = {.x = (out.x * std::cos(ay)) + (out.z * std::sin(ay)),
         .y = out.y,
         .z = (-out.x * std::sin(ay)) + (out.z * std::cos(ay))};
  out = {.x = (out.x * std::cos(az)) - (out.y * std::sin(az)),
         .y = (out.x * std::sin(az)) + (out.y * std::cos(az)),
         .z = out.z};
  return out;
}

constexpr auto Width = static_cast<float>(PieceWidth);
constexpr auto Height = static_cast<float>(PieceHeight);

// A corner of a bursting piece on the screen: its offset from the piece's centre turned by the
// piece's angles; the burst puts that centre half a piece up and left of where the banner had it.
ScreenPoint burstPoint(Point3 offset, std::int32_t x, std::int32_t y, const Angles& angles) {
  const Point3 turned = rotate(offset, angles);
  return project({.x = turned.x + static_cast<float>(x) - (Width / 2),
                  .y = turned.y + static_cast<float>(y) - (Height / 2),
                  .z = turned.z});
}

} // namespace

ScreenPoint burstCorner(std::int32_t x, std::int32_t y, const Angles& angles) {
  return burstPoint({.x = -Width / 2, .y = -Height / 2, .z = 0.0F}, x, y, angles);
}

BannerPiece placedBounds(float x, float y, float width) {
  return boundsOf({project({.x = x, .y = y, .z = 0.0F}),
                   project({.x = x + width, .y = y, .z = 0.0F}),
                   project({.x = x, .y = y + Height, .z = 0.0F}),
                   project({.x = x + width, .y = y + Height, .z = 0.0F})});
}

BannerPiece burstBounds(std::int32_t x, std::int32_t y, const Angles& angles) {
  return boundsOf({burstPoint({.x = -Width / 2, .y = -Height / 2, .z = 0.0F}, x, y, angles),
                   burstPoint({.x = Width / 2, .y = -Height / 2, .z = 0.0F}, x, y, angles),
                   burstPoint({.x = -Width / 2, .y = Height / 2, .z = 0.0F}, x, y, angles),
                   burstPoint({.x = Width / 2, .y = Height / 2, .z = 0.0F}, x, y, angles)});
}

} // namespace dwe::screens::intro
