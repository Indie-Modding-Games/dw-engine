#include "glyphs/ModernGlyphs.hpp"

#include <GamepadSymbols.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <format>
#include <utility>

namespace dwe::ui {
namespace {

constexpr int ModernSize = 64;
constexpr int ModernSamples = 4;
constexpr std::uint8_t WhiteChannel = 255;

struct ModernPoint {
  double x;
  double y;
};

double segmentDistance(ModernPoint p, ModernPoint a, ModernPoint b) {
  const double vx = b.x - a.x;
  const double vy = b.y - a.y;
  const double t =
      std::clamp((((p.x - a.x) * vx) + ((p.y - a.y) * vy)) / ((vx * vx) + (vy * vy)), 0.0, 1.0);
  return std::hypot(p.x - (a.x + (t * vx)), p.y - (a.y + (t * vy)));
}

// How many of the pixel's samples fall inside the shape.
template <typename Inside>
int samplesInside(const Inside& inside, int x, int y) {
  int covered = 0;
  for (int sy = 0; sy < ModernSamples; ++sy) {
    for (int sx = 0; sx < ModernSamples; ++sx) {
      // The centre of the image is (0, 0) and its sides at +-32.
      const ModernPoint p{.x = x + ((sx + 0.5) / ModernSamples) - (ModernSize / 2.0),
                          .y = y + ((sy + 0.5) / ModernSamples) - (ModernSize / 2.0)};
      covered += inside(p) ? 1 : 0;
    }
  }
  return covered;
}

template <typename Inside>
assets::Image modern(Inside inside) {
  assets::Image image{.width = ModernSize, .height = ModernSize, .pixels = {}};
  image.pixels.reserve(static_cast<std::size_t>(ModernSize) * ModernSize * 4);
  for (int y = 0; y < ModernSize; ++y) {
    for (int x = 0; x < ModernSize; ++x) {
      const auto alpha = static_cast<std::uint8_t>((samplesInside(inside, x, y) * 255) /
                                                   (ModernSamples * ModernSamples));
      for (const std::uint8_t channel : {WhiteChannel, WhiteChannel, WhiteChannel, alpha}) {
        image.pixels.push_back(static_cast<std::byte>(channel));
      }
    }
  }
  return image;
}

constexpr double Stroke = 3.5; // half the width of a symbol's line
constexpr double Reach = 17.0; // how far a symbol reaches from the centre

bool insideCross(ModernPoint p) {
  const double r = Reach - 2.0;
  return segmentDistance(p, {-r, -r}, {r, r}) <= Stroke ||
         segmentDistance(p, {-r, r}, {r, -r}) <= Stroke;
}

bool insideCircle(ModernPoint p) {
  return std::abs(std::hypot(p.x, p.y) - Reach) <= Stroke;
}

bool insideSquare(ModernPoint p) {
  const double r = Reach - 2.0;
  const double d = std::max(std::abs(p.x), std::abs(p.y));
  return std::abs(d - r) <= Stroke;
}

bool insideTriangle(ModernPoint p) {
  const ModernPoint top{0.0, -Reach};
  const ModernPoint left{-Reach, Reach * 0.75};
  const ModernPoint right{Reach, Reach * 0.75};
  return segmentDistance(p, top, left) <= Stroke || segmentDistance(p, left, right) <= Stroke ||
         segmentDistance(p, right, top) <= Stroke;
}

bool insideTick(ModernPoint p) {
  const ModernPoint a{.x = -Reach * 0.6, .y = 0.0};
  const ModernPoint b{.x = -Reach * 0.15, .y = Reach * 0.5};
  const ModernPoint c{.x = Reach * 0.7, .y = -Reach * 0.55};
  return segmentDistance(p, a, b) <= Stroke || segmentDistance(p, b, c) <= Stroke;
}

bool insideBackChevron(ModernPoint p) {
  const double r = Reach - 2.0;
  return segmentDistance(p, {r * 0.4, -r * 0.7}, {-r * 0.5, 0.0}) <= Stroke ||
         segmentDistance(p, {-r * 0.5, 0.0}, {r * 0.4, r * 0.7}) <= Stroke;
}

// Three lines.
bool insideMenu(ModernPoint p) {
  const double r = Reach - 2.0;
  return std::ranges::any_of(std::array{-r * 0.8, 0.0, r * 0.8}, [&](double y) {
    return segmentDistance(p, {-r, y}, {r, y}) <= Stroke;
  });
}

// Two windows, the front one hiding a corner of the back one.
bool insideView(ModernPoint p) {
  constexpr double Half = 10.0;
  constexpr double Shift = 6.0;
  constexpr double Line = 2.5;
  const double front = std::max(std::abs(p.x - Shift), std::abs(p.y - Shift));
  const double back = std::max(std::abs(p.x + Shift), std::abs(p.y + Shift));
  return std::abs(front - Half) <= Line || (std::abs(back - Half) <= Line && front > Half + Line);
}

// A roof over a room.
bool insideHome(ModernPoint p) {
  const double r = Reach - 2.0;
  const double eaves = -r * 0.05;
  const double wall = r * 0.7;
  return segmentDistance(p, {-r, eaves}, {0.0, -r}) <= Stroke ||
         segmentDistance(p, {0.0, -r}, {r, eaves}) <= Stroke ||
         segmentDistance(p, {-wall, eaves}, {-wall, r}) <= Stroke ||
         segmentDistance(p, {wall, eaves}, {wall, r}) <= Stroke ||
         segmentDistance(p, {-wall, r}, {wall, r}) <= Stroke;
}

struct Shape {
  std::string_view name;
  bool (*inside)(ModernPoint);
};

constexpr std::array Shapes{
    Shape{.name = "@cross", .inside = insideCross},
    Shape{.name = "@circle", .inside = insideCircle},
    Shape{.name = "@square", .inside = insideSquare},
    Shape{.name = "@triangle", .inside = insideTriangle},
    Shape{.name = input::gamepad::symbols::Accept, .inside = insideTick},
    Shape{.name = input::gamepad::symbols::Back, .inside = insideBackChevron},
    Shape{.name = input::gamepad::symbols::Menu, .inside = insideMenu},
    Shape{.name = input::gamepad::symbols::View, .inside = insideView},
    Shape{.name = "@home", .inside = insideHome},
};

// An arrow, as on the arrow keys: a shaft and a head (a value's arrows, the change hint).
constexpr std::array Arrows{std::pair<std::string_view, ModernPoint>{"@left", {-1.0, 0.0}},
                            std::pair<std::string_view, ModernPoint>{"@right", {1.0, 0.0}},
                            std::pair<std::string_view, ModernPoint>{"@up", {0.0, -1.0}},
                            std::pair<std::string_view, ModernPoint>{"@down", {0.0, 1.0}}};

bool insideModernArrow(ModernPoint p, ModernPoint to) {
  const double r = Reach - 2.0;
  const double head = r * 0.7;
  const ModernPoint tip{.x = to.x * r, .y = to.y * r};
  const ModernPoint tail{.x = -to.x * r, .y = -to.y * r};
  // The head's two strokes go back from the tip, one to each side of the shaft.
  const ModernPoint back{.x = tip.x - (to.x * head), .y = tip.y - (to.y * head)};
  const ModernPoint side{.x = -to.y * head, .y = to.x * head};
  return segmentDistance(p, tail, tip) <= Stroke ||
         segmentDistance(p, tip, {.x = back.x + side.x, .y = back.y + side.y}) <= Stroke ||
         segmentDistance(p, tip, {.x = back.x - side.x, .y = back.y - side.y}) <= Stroke;
}

struct Position {
  std::string_view name;
  ModernPoint at;
};

constexpr std::array Positions{Position{"@south", {0.0, Reach}}, Position{"@east", {Reach, 0.0}},
                               Position{"@west", {-Reach, 0.0}}, Position{"@north", {0.0, -Reach}}};

// The button meant is a full dot, the other three are rings.
bool insidePositions(ModernPoint p, std::string_view meant) {
  return std::ranges::any_of(Positions, [&](const Position& position) {
    const double d = std::hypot(p.x - position.at.x, p.y - position.at.y);
    return position.name == meant ? d <= 9.0 : std::abs(d - 7.0) <= 1.5;
  });
}

} // namespace

core::Result<assets::Image> modernGlyph(std::string_view symbol) {
  if (const auto shape = std::ranges::find(Shapes, symbol, &Shape::name); shape != Shapes.end()) {
    return modern(shape->inside);
  }
  const auto arrow =
      std::ranges::find(Arrows, symbol, &std::pair<std::string_view, ModernPoint>::first);
  if (arrow != Arrows.end()) {
    return modern([to = arrow->second](ModernPoint p) { return insideModernArrow(p, to); });
  }
  const auto meant = std::ranges::find(Positions, symbol, &Position::name);
  if (meant != Positions.end()) {
    return modern([name = meant->name](ModernPoint p) { return insidePositions(p, name); });
  }
  return core::fail(std::format("no modern glyph '{}'", symbol));
}

} // namespace dwe::ui
