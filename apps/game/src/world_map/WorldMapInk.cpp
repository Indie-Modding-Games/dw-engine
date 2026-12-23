#include "world_map/WorldMapInk.hpp"

#include <glm/common.hpp>
#include <glm/geometric.hpp>

#include <algorithm>
#include <array>
#include <limits>

namespace dwe::app {

namespace {

constexpr std::uint32_t NoTexture = std::numeric_limits<std::uint32_t>::max();
// The pixels past a shape's edge that its smoothing needs.
constexpr float EdgePixels = 1.0F;
// The sharpest a corner of a line may reach, over half its width.
constexpr float LongestMitre = 2.5F;

glm::vec2 perpendicular(glm::vec2 way) {
  return {-way.y, way.x};
}

glm::vec2 wayBetween(glm::vec2 from, glm::vec2 to) {
  const glm::vec2 way = to - from;
  const float length = glm::length(way);
  return length > 0.0F ? way / length : glm::vec2{0.0F};
}

// Which way the line's side goes at a point, long enough to keep its width around the corner.
glm::vec2 sideAt(std::span<const glm::vec2> points, std::size_t index) {
  const glm::vec2 before =
      index > 0 ? wayBetween(points[index - 1], points[index]) : glm::vec2{0.0F};
  const glm::vec2 after =
      index + 1 < points.size() ? wayBetween(points[index], points[index + 1]) : glm::vec2{0.0F};
  const glm::vec2 both = before + after;
  if (glm::length(both) < 0.01F) {
    return perpendicular(before == glm::vec2{0.0F} ? after : before);
  }
  const glm::vec2 side = perpendicular(glm::normalize(both));
  const glm::vec2 reference = perpendicular(before == glm::vec2{0.0F} ? after : before);
  const float shrink = std::max(glm::dot(side, reference), 1.0F / LongestMitre);
  return side / shrink;
}

} // namespace

void WorldMapInk::quad(const Box& pixels, const Box& local, MapVertex pattern) {
  constexpr std::array<glm::vec2, 6> Corners{{{0, 0}, {1, 0}, {1, 1}, {0, 0}, {1, 1}, {0, 1}}};
  for (const glm::vec2 corner : Corners) {
    pattern.position = glm::mix(pixels.min, pixels.max, corner);
    pattern.local = glm::mix(local.min, local.max, corner);
    vertices_.push_back(pattern);
  }
}

void WorldMapInk::sea(const Box& screen, const Box& seen) {
  MapVertex pattern;
  pattern.kind = MapInk::Sea;
  quad(screen, seen, pattern);
}

void WorldMapInk::picture(const Box& pixels, const MapPictureInk& ink) {
  MapVertex pattern;
  pattern.kind = MapInk::Picture;
  pattern.color.a = ink.alpha;
  pattern.shape = {ink.seaPart.min, ink.seaPart.max};
  pattern.textures = {ink.texture, ink.sea.value_or(NoTexture)};
  quad(pixels, {.min = {0.0F, 0.0F}, .max = {1.0F, 1.0F}}, pattern);
}

void WorldMapInk::mist(const Box& pixels, const Box& units, std::uint32_t mask,
                       std::uint32_t cloud) {
  MapVertex pattern;
  pattern.kind = MapInk::Mist;
  pattern.shape = {units.min, units.size()};
  pattern.textures = {mask, cloud};
  quad(pixels, {.min = {0.0F, 0.0F}, .max = {1.0F, 1.0F}}, pattern);
}

void WorldMapInk::stroke(std::span<const glm::vec2> points, const MapStroke& style) {
  if (points.size() < 2 || style.color.a <= 0.0F) {
    return;
  }
  const float half = style.width * 0.5F;
  const float reach = half + std::max(style.softness, EdgePixels);
  MapVertex pattern;
  pattern.kind = MapInk::Stroke;
  pattern.color = style.color;
  pattern.shape = {half, style.dash, style.gap > 0.0F ? style.dash + style.gap : 0.0F,
                   style.softness};
  const auto vertex = [&](std::size_t index, glm::vec2 side, float along, float across) {
    pattern.position = points[index] + (side * across);
    pattern.local = {along, across};
    vertices_.push_back(pattern);
  };
  float along = style.phase;
  glm::vec2 side = sideAt(points, 0);
  for (std::size_t index = 1; index < points.size(); ++index) {
    const float next = along + glm::distance(points[index - 1], points[index]);
    const glm::vec2 nextSide = sideAt(points, index);
    vertex(index - 1, side, along, -reach);
    vertex(index - 1, side, along, reach);
    vertex(index, nextSide, next, reach);
    vertex(index - 1, side, along, -reach);
    vertex(index, nextSide, next, reach);
    vertex(index, nextSide, next, -reach);
    along = next;
    side = nextSide;
  }
}

void WorldMapInk::disc(glm::vec2 middle, float radius, glm::vec4 color) {
  ring(middle, radius, 0.0F, color);
}

void WorldMapInk::ring(glm::vec2 middle, float radius, float width, glm::vec4 color) {
  if (color.a <= 0.0F || radius <= 0.0F) {
    return;
  }
  MapVertex pattern;
  pattern.kind = MapInk::Disc;
  pattern.color = color;
  pattern.shape = {radius, width * 0.5F, 1.0F, 0.0F};
  const glm::vec2 reach{radius + (width * 0.5F) + EdgePixels};
  quad({.min = middle - reach, .max = middle + reach}, {.min = -reach, .max = reach}, pattern);
}

void WorldMapInk::fill(std::span<const glm::vec2> triangles, glm::vec4 color) {
  MapVertex pattern;
  pattern.kind = MapInk::Fill;
  pattern.color = color;
  for (const glm::vec2 point : triangles) {
    pattern.position = point;
    vertices_.push_back(pattern);
  }
}

} // namespace dwe::app
