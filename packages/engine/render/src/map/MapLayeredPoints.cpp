#include <map/MapLayeredPoints.hpp>

#include <array>
#include <cmath>
#include <cstddef>
#include <numbers>

namespace dwe::render {

namespace {

// How the points of a kind look and move, in background pixels and seconds.
struct PointStyle {
  glm::vec4 color{1.0F};
  glm::vec2 half{1.0F};
  // How long one lives, how far it travels in that time and how far it strays on the way.
  double life = 8.0;
  glm::dvec2 travel{0.0};
  double stray = 0.0;
  // Turns a second.
  double spin = 0.0;
};

// How much of a leaf's light the night takes.
constexpr float NightDark = 0.65F;

// By assets::MapPointKind. An alpha of 0 adds its light to what is behind.
constexpr std::array Styles{
    PointStyle{.color = {0.95F, 0.9F, 0.35F, 0.0F},
               .half = {2.6F, 2.6F},
               .life = 7.0,
               .travel = {10.0, -14.0},
               .stray = 16.0},
    PointStyle{.color = {0.5F, 0.46F, 0.36F, 0.0F},
               .half = {1.1F, 1.1F},
               .life = 11.0,
               .travel = {22.0, -9.0},
               .stray = 9.0},
    PointStyle{.color = {0.5F, 0.36F, 0.12F, 1.0F},
               .half = {2.4F, 1.2F},
               .life = 9.0,
               .travel = {46.0, 120.0},
               .stray = 14.0,
               .spin = 0.35},
};

const PointStyle& styleOf(const assets::MapPoints& points) {
  return Styles.at(static_cast<std::size_t>(points.kind));
}

} // namespace

double chanceOf(std::int64_t index, std::int64_t round, std::uint32_t which) {
  std::uint64_t mixed = (static_cast<std::uint64_t>(index) << 34U) ^
                        (static_cast<std::uint64_t>(round) << 5U) ^ which;
  mixed = (mixed ^ (mixed >> 30U)) * 0xBF58476D1CE4E5B9U;
  mixed = (mixed ^ (mixed >> 27U)) * 0x94D049BB133111EBU;
  return static_cast<double>((mixed ^ (mixed >> 31U)) >> 11U) * 0x1.0p-53;
}

void addPoint(MapLayeredQuads& quads, const MapCamera& camera, const LayeredPoint& point,
              float depth, LayeredVertex look) {
  const glm::vec2 along{std::cos(point.angle), std::sin(point.angle)};
  look.pictures.w |= LayerPoint;
  if (point.colour) {
    look.part = *point.colour;
    look.pictures.w &= ~LayerLit;
  }
  look.tint.y *= point.opacity;
  look.row.y = point.hollow;
  const auto corner = [&](glm::vec2 at) {
    const glm::vec2 arm = at * point.half;
    look.position = camera.backgroundToClip(
        point.pixel + (along * arm.x) + (glm::vec2{-along.y, along.x} * arm.y), depth);
    look.uv = at;
    return look;
  };
  quads.add(
      {corner({-1.0F, -1.0F}), corner({1.0F, -1.0F}), corner({-1.0F, 1.0F}), corner({1.0F, 1.0F})});
}

LayeredPoint pointAt(const assets::MapPoints& points, std::int32_t index, double seconds) {
  constexpr double PointTurn = 2.0 * std::numbers::pi;
  const PointStyle& style = styleOf(points);
  const double lives = (seconds / style.life) + chanceOf(index, 0, 0);
  const auto round = static_cast<std::int64_t>(std::floor(lives));
  const double age = lives - std::floor(lives);
  const double turn = (age * 2.0) + chanceOf(index, round, 3);
  const glm::dvec2 start =
      glm::dvec2{chanceOf(index, round, 1), chanceOf(index, round, 2)} * glm::dvec2{points.size};
  const glm::dvec2 stray =
      glm::dvec2{std::sin(turn * PointTurn), 0.5 * std::sin(turn * 1.7 * PointTurn)} * style.stray;
  const double blink =
      points.kind == assets::MapPointKind::Fireflies
          ? 0.35 + (0.65 *
                    (0.5 + (0.5 * std::sin((seconds * 0.9 + chanceOf(index, 0, 4)) * PointTurn))))
          : 1.0;
  return {.pixel = glm::dvec2{points.position} + start + ((age - 0.5) * style.travel) + stray,
          .half = style.half * static_cast<float>(0.75 + (0.5 * chanceOf(index, round, 5))),
          .angle =
              static_cast<float>((seconds * style.spin + chanceOf(index, round, 6)) * PointTurn),
          .opacity = static_cast<float>(std::sin(age * std::numbers::pi) * blink)};
}

void MapLayeredPoints::add(MapLayeredQuads& quads, const MapCamera& camera,
                           const assets::PerHour<float>& hours, double seconds, float shade) const {
  for (const assets::MapPoints& points : points_) {
    assets::PerHour<float> shown{};
    for (std::size_t hour = 0; hour < shown.size(); ++hour) {
      shown[hour] = points.hours[hour] ? 1.0F : 0.0F;
    }
    const float opacity = mixed(shown, hours);
    if (opacity <= 0.0F) {
      continue;
    }
    const PointStyle& style = styleOf(points);
    // What adds its light keeps it at night; a leaf goes dark with the rest.
    const float light = style.color.a > 0.0F ? shade * (1.0F - (NightDark * hours.back())) : shade;
    for (std::int32_t index = 0; index < points.count; ++index) {
      addPoint(quads, camera, pointAt(points, index, seconds), MapNearClip,
               {.part = style.color, .tint = {light, opacity}});
    }
  }
}

} // namespace dwe::render
