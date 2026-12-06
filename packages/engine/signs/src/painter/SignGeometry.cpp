#include "SignGeometry.hpp"

#include <cmath>
#include <cstddef>
#include <numbers>

namespace dwe::signs::painter {

bool insideQuad(const Quad& quad, float x, float y) {
  bool inside = false;
  for (std::size_t index = 0, previous = quad.size() - 1; index < quad.size(); previous = index++) {
    const PixelPoint& a = quad.at(index);
    const PixelPoint& b = quad.at(previous);
    if ((a.y > y) != (b.y > y) && x < ((b.x - a.x) * (y - a.y) / (b.y - a.y)) + a.x) {
      inside = !inside;
    }
  }
  return inside;
}

std::optional<Matrix> invert(const Matrix& m) {
  const double a = (m[4] * m[8]) - (m[5] * m[7]);
  const double b = (m[5] * m[6]) - (m[3] * m[8]);
  const double c = (m[3] * m[7]) - (m[4] * m[6]);
  const double determinant = (m[0] * a) + (m[1] * b) + (m[2] * c);
  if (std::abs(determinant) < 1e-12) {
    return std::nullopt;
  }
  const double inverse = 1.0 / determinant;
  return Matrix{a * inverse,
                ((m[2] * m[7]) - (m[1] * m[8])) * inverse,
                ((m[1] * m[5]) - (m[2] * m[4])) * inverse,
                b * inverse,
                ((m[0] * m[8]) - (m[2] * m[6])) * inverse,
                ((m[2] * m[3]) - (m[0] * m[5])) * inverse,
                c * inverse,
                ((m[1] * m[6]) - (m[0] * m[7])) * inverse,
                ((m[0] * m[4]) - (m[1] * m[3])) * inverse};
}

Matrix squareToQuad(const Quad& quad) {
  const double x0 = quad[0].x;
  const double y0 = quad[0].y;
  const double x1 = quad[1].x;
  const double y1 = quad[1].y;
  const double x2 = quad[2].x;
  const double y2 = quad[2].y;
  const double x3 = quad[3].x;
  const double y3 = quad[3].y;
  const double sx = x0 - x1 + x2 - x3;
  const double sy = y0 - y1 + y2 - y3;
  if (std::abs(sx) < 1e-9 && std::abs(sy) < 1e-9) {
    return {x1 - x0, x3 - x0, x0, y1 - y0, y3 - y0, y0, 0.0, 0.0, 1.0};
  }
  const double dx1 = x1 - x2;
  const double dx2 = x3 - x2;
  const double dy1 = y1 - y2;
  const double dy2 = y3 - y2;
  const double determinant = (dx1 * dy2) - (dx2 * dy1);
  const double g = ((sx * dy2) - (dx2 * sy)) / determinant;
  const double h = ((dx1 * sy) - (sx * dy1)) / determinant;
  return {x1 - x0 + (g * x1),
          x3 - x0 + (h * x3),
          x0,
          y1 - y0 + (g * y1),
          y3 - y0 + (h * y3),
          y0,
          g,
          h,
          1.0};
}

std::optional<PixelPoint> mapPoint(const Matrix& m, double x, double y) {
  const double w = (m[6] * x) + (m[7] * y) + m[8];
  if (std::abs(w) < 1e-12) {
    return std::nullopt;
  }
  return PixelPoint{.x = static_cast<float>(((m[0] * x) + (m[1] * y) + m[2]) / w),
                    .y = static_cast<float>(((m[3] * x) + (m[4] * y) + m[5]) / w)};
}

std::pair<Quad, PixelPoint> placeBox(const Sign& sign) {
  const PixelRect& region = sign.region;
  if (sign.corners) {
    const auto& c = *sign.corners;
    const auto distance = [](PixelPoint a, PixelPoint b) {
      return std::hypot(a.x - b.x, a.y - b.y);
    };
    const PixelPoint size = sign.box.value_or(PixelPoint{
        .x = (distance(c[0], c[1]) + distance(c[3], c[2])) / 2.0F,
        .y = (distance(c[0], c[3]) + distance(c[1], c[2])) / 2.0F,
    });
    return {c, size};
  }
  const PixelPoint size = sign.box.value_or(
      PixelPoint{.x = static_cast<float>(region.width), .y = static_cast<float>(region.height)});
  const float centerX = static_cast<float>(region.x) + (static_cast<float>(region.width) / 2.0F);
  const float centerY = static_cast<float>(region.y) + (static_cast<float>(region.height) / 2.0F);
  const float angle = sign.rotation * std::numbers::pi_v<float> / 180.0F;
  const float lean = std::tan(sign.skew * std::numbers::pi_v<float> / 180.0F);
  const auto place = [&](float x, float y) {
    const float leaned = x - (lean * y);
    return PixelPoint{.x = centerX + (leaned * std::cos(angle)) - (y * std::sin(angle)),
                      .y = centerY + (leaned * std::sin(angle)) + (y * std::cos(angle))};
  };
  const float halfWidth = size.x / 2.0F;
  const float halfHeight = size.y / 2.0F;
  return {{place(-halfWidth, -halfHeight), place(halfWidth, -halfHeight),
           place(halfWidth, halfHeight), place(-halfWidth, halfHeight)},
          size};
}

} // namespace dwe::signs::painter
