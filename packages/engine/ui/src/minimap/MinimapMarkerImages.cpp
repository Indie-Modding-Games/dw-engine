#include <UiMinimap.hpp>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <numbers>
#include <vector>

#include "minimap/MinimapPixels.hpp"

namespace dwe::ui {
namespace {

constexpr int Samples = 4;
constexpr std::uint32_t Ink = 0x0A0F18;
// The outline's width round a shape, in parts of the image's side.
constexpr float Outline = 0.09F;

struct Point {
  float x = 0.0F;
  float y = 0.0F;
};
using Polygon = std::vector<Point>;

// A shape and what is inked over it, with y down in a unit square.
struct Drawing {
  Polygon shape;
  std::vector<Polygon> ink{};
};

// The points of an arc round `centre`, from one angle to another in degrees clockwise from the
// right.
Polygon arc(Point centre, Point radius, float from, float to) {
  constexpr int Steps = 28;
  Polygon points;
  for (int step = 0; step <= Steps; ++step) {
    const float angle =
        std::lerp(from, to, static_cast<float>(step) / Steps) * std::numbers::pi_v<float> / 180.0F;
    points.push_back({.x = centre.x + (radius.x * std::cos(angle)),
                      .y = centre.y + (radius.y * std::sin(angle))});
  }
  return points;
}

Polygon box(Point first, Point last) {
  return {first, {.x = last.x, .y = first.y}, last, {.x = first.x, .y = last.y}};
}

Polygon joined(Polygon points, std::initializer_list<Point> more) {
  points.insert(points.end(), more);
  return points;
}

Drawing drawingOf(MinimapShape shape) {
  switch (shape) {
  case MinimapShape::Player:
    return {.shape = {{0.5F, 0.02F}, {0.92F, 0.95F}, {0.5F, 0.74F}, {0.08F, 0.95F}}};
  case MinimapShape::Partner:
    return {.shape = joined(arc({0.5F, 0.6F}, {0.36F, 0.36F}, -38.0F, 218.0F), {{0.5F, 0.0F}})};
  case MinimapShape::Enemy:
    return {.shape =
                joined(arc({0.5F, 0.6F}, {0.4F, 0.36F}, -8.0F, 188.0F),
                       {{0.0F, 0.02F}, {0.3F, 0.27F}, {0.5F, 0.24F}, {0.7F, 0.27F}, {1.0F, 0.02F}}),
            .ink = {box({0.27F, 0.46F}, {0.4F, 0.68F}), box({0.6F, 0.46F}, {0.73F, 0.68F})}};
  case MinimapShape::Item:
    return {.shape = {{0.5F, 0.04F}, {0.96F, 0.5F}, {0.5F, 0.96F}, {0.04F, 0.5F}}};
  case MinimapShape::Talker:
    return {.shape = {{0.08F, 0.1F},
                      {0.92F, 0.1F},
                      {0.92F, 0.7F},
                      {0.55F, 0.7F},
                      {0.32F, 0.95F},
                      {0.32F, 0.7F},
                      {0.08F, 0.7F}}};
  case MinimapShape::Shop:
    return {.shape = {{0.1F, 0.42F},
                      {0.02F, 0.42F},
                      {0.16F, 0.08F},
                      {0.84F, 0.08F},
                      {0.98F, 0.42F},
                      {0.9F, 0.42F},
                      {0.9F, 0.94F},
                      {0.1F, 0.94F}},
            .ink = {box({0.38F, 0.56F}, {0.62F, 0.94F})}};
  case MinimapShape::Door:
    return {.shape = {{0.12F, 0.97F},
                      {0.12F, 0.42F},
                      {0.2F, 0.2F},
                      {0.36F, 0.06F},
                      {0.5F, 0.03F},
                      {0.64F, 0.06F},
                      {0.8F, 0.2F},
                      {0.88F, 0.42F},
                      {0.88F, 0.97F}},
            .ink = {{{0.34F, 0.97F}, {0.34F, 0.5F}, {0.5F, 0.34F}, {0.66F, 0.5F}, {0.66F, 0.97F}}}};
  case MinimapShape::North:
    return {.shape = {{0.5F, 0.14F}, {0.98F, 0.86F}, {0.02F, 0.86F}}};
  case MinimapShape::Sun:
    return {.shape = arc({0.5F, 0.5F}, {0.5F, 0.5F}, 0.0F, 360.0F)};
  case MinimapShape::Moon:
    return {.shape = arc({0.5F, 0.5F}, {0.5F, 0.5F}, 0.0F, 360.0F),
            .ink = {arc({0.72F, 0.36F}, {0.34F, 0.34F}, 0.0F, 360.0F)}};
  }
  return {};
}

bool inside(const Polygon& polygon, Point p) {
  bool odd = false;
  for (std::size_t i = 0, j = polygon.size() - 1; i < polygon.size(); j = i++) {
    const Point a = polygon[i];
    const Point b = polygon[j];
    if ((a.y > p.y) != (b.y > p.y) && p.x < ((b.x - a.x) * (p.y - a.y) / (b.y - a.y)) + a.x) {
      odd = !odd;
    }
  }
  return odd;
}

float distanceToEdge(Point a, Point b, Point p) {
  const float dx = b.x - a.x;
  const float dy = b.y - a.y;
  const float length = std::max((dx * dx) + (dy * dy), 1e-9F);
  const float t = std::clamp((((p.x - a.x) * dx) + ((p.y - a.y) * dy)) / length, 0.0F, 1.0F);
  return std::hypot(p.x - (a.x + (t * dx)), p.y - (a.y + (t * dy)));
}

float distanceTo(const Polygon& polygon, Point p) {
  float best = distanceToEdge(polygon.back(), polygon.front(), p);
  for (std::size_t end = 1; end < polygon.size(); ++end) {
    best = std::min(best, distanceToEdge(polygon[end - 1], polygon[end], p));
  }
  return best;
}

// The colour of a pixel of a drawing `size` pixels wide: white, and ink outside and inside of it.
std::uint32_t pixelOf(const Drawing& drawing, std::uint32_t x, std::uint32_t y,
                      std::uint32_t size) {
  int covered = 0;
  int white = 0;
  const auto along = [&](std::uint32_t pixel, int part) {
    const float at = (static_cast<float>(pixel) +
                      ((static_cast<float>(part) + 0.5F) / static_cast<float>(Samples))) /
                     static_cast<float>(size);
    return (at - Outline) / (1.0F - (2.0F * Outline));
  };
  for (int sample = 0; sample < Samples * Samples; ++sample) {
    const Point p{.x = along(x, sample % Samples), .y = along(y, sample / Samples)};
    const bool in = inside(drawing.shape, p);
    if (!in && distanceTo(drawing.shape, p) > Outline) {
      continue;
    }
    ++covered;
    const bool inked =
        std::ranges::any_of(drawing.ink, [&](const Polygon& ink) { return inside(ink, p); });
    white += in && !inked ? 1 : 0;
  }
  if (covered == 0) {
    return 0;
  }
  const float share = static_cast<float>(white) / static_cast<float>(covered);
  std::uint32_t rgb = 0;
  for (const unsigned shift : {16U, 8U, 0U}) {
    rgb = (rgb << 8U) | static_cast<std::uint32_t>(std::lround(
                            std::lerp(static_cast<float>((Ink >> shift) & 0xFFU), 255.0F, share)));
  }
  return (rgb << 8U) | static_cast<std::uint32_t>((covered * 255) / (Samples * Samples));
}

} // namespace

assets::Image buildMinimapMark(MinimapShape shape, std::uint32_t size) {
  const Drawing drawing = drawingOf(shape);
  assets::Image image = blankSquare(size);
  for (std::uint32_t y = 0; y < size; ++y) {
    for (std::uint32_t x = 0; x < size; ++x) {
      putPixel(image, x, y, pixelOf(drawing, x, y, size));
    }
  }
  return image;
}

} // namespace dwe::ui
