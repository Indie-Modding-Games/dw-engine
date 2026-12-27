#include "death/death/EggIcon.hpp"

#include <glm/geometric.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <iterator>
#include <numbers>
#include <span>
#include <vector>

#include "death/death/EggSkin.hpp"

namespace dwe::app {

namespace {

constexpr std::size_t PixelBytes = 4;
constexpr float ByteMax = 255.0F;

// The drawn eggs of the icon sheets, on a square of 128: their outline from the tip to the widest
// point and from there to the foot, right side only.
constexpr float Canvas = 128.0F;
constexpr float Middle = Canvas / 2.0F;
using Curve = std::array<glm::vec2, 4>;
constexpr std::array<Curve, 2> EggSide{{
    {{{64.0F, 4.0F}, {94.0F, 4.0F}, {116.0F, 52.0F}, {116.0F, 80.0F}}},
    {{{116.0F, 80.0F}, {116.0F, 108.0F}, {94.0F, 124.0F}, {64.0F, 124.0F}}},
}};
constexpr float EggTop = 4.0F;
constexpr float EggFoot = 124.0F;
constexpr std::size_t CurvePoints = 48;

struct Ellipse {
  glm::vec2 centre;
  glm::vec2 radius;

  [[nodiscard]] bool holds(glm::vec2 point) const {
    const glm::vec2 off = (point - centre) / radius;
    return glm::dot(off, off) < 1.0F;
  }
};

// The light comes from the upper left in flat bands, as on the drawn eggs.
constexpr Ellipse LitBand{.centre = {24.0F, 44.0F}, .radius = {48.0F, 58.0F}};
constexpr Ellipse BaseBand{.centre = {40.0F, 46.0F}, .radius = {60.0F, 62.0F}};
constexpr Ellipse ShadeBand{.centre = {47.0F, 34.0F}, .radius = {70.0F, 76.0F}};
constexpr Ellipse Gleam{.centre = {46.0F, 42.0F}, .radius = {14.0F, 22.0F}};
constexpr float GleamShare = 0.16F;
constexpr glm::vec2 ShineFrom{24.0F, 78.0F};
constexpr glm::vec2 ShineTo{33.0F, 48.0F};
constexpr float ShineBow = 3.0F;
constexpr float ShineReach = 2.5F;
constexpr float ShineShare = 0.6F;

constexpr float InkReach = 4.4F;
constexpr float RimReach = 3.6F;
constexpr glm::vec3 Ink{0.078F, 0.075F, 0.122F};
constexpr glm::vec3 Rim{0.329F, 0.341F, 0.404F};
constexpr glm::vec3 PixelInk{0.110F, 0.094F, 0.157F};

struct Finish {
  EggIconPlace place;
  std::uint32_t samples = 1;
  float scale = 1.0F;
  bool smooth = false;
  glm::vec3 lit;
  glm::vec3 base;
  glm::vec3 shade;
  glm::vec3 deep;
};

constexpr Finish SmoothFinish{.place = SmoothEggIcon,
                              .samples = 3,
                              .scale = 0.965F,
                              .smooth = true,
                              .lit = {1.0F, 1.0F, 1.0F},
                              .base = {0.955F, 0.945F, 0.96F},
                              .shade = {0.86F, 0.87F, 0.92F},
                              .deep = {0.68F, 0.70F, 0.79F}};
constexpr Finish PixelFinish{.place = PixelEggIcon,
                             .samples = 1,
                             .scale = 1.07F,
                             .smooth = false,
                             .lit = {0.975F, 0.97F, 0.94F},
                             .base = {0.90F, 0.87F, 0.86F},
                             .shade = {0.80F, 0.77F, 0.83F},
                             .deep = {0.60F, 0.57F, 0.66F}};

glm::vec2 curveAt(const Curve& curve, float t) {
  const float left = 1.0F - t;
  return (left * left * left * curve[0]) + (3.0F * left * left * t * curve[1]) +
         (3.0F * left * t * t * curve[2]) + (t * t * t * curve[3]);
}

class EggOutline {
public:
  EggOutline() {
    for (std::size_t index = 0; index < points_.size(); ++index) {
      const std::size_t part = std::min(index / CurvePoints, EggSide.size() - 1);
      points_[index] = curveAt(EggSide[part], static_cast<float>(index - (part * CurvePoints)) /
                                                  static_cast<float>(CurvePoints));
    }
  }

  // Half the egg's width at a height, 0 above and below it.
  [[nodiscard]] float halfWidth(float y) const {
    if (y <= EggTop || y >= EggFoot) {
      return 0.0F;
    }
    const auto below = std::ranges::lower_bound(points_, y, {}, &glm::vec2::y);
    const glm::vec2 to = below == points_.end() ? points_.back() : *below;
    const glm::vec2 from = below == points_.begin() ? to : *std::prev(below);
    const float share = to.y > from.y ? (y - from.y) / (to.y - from.y) : 0.0F;
    return from.x + ((to.x - from.x) * share) - Middle;
  }

  [[nodiscard]] bool holds(glm::vec2 point) const {
    return std::abs(point.x - Middle) < halfWidth(point.y);
  }

  [[nodiscard]] float distance(glm::vec2 point) const {
    const glm::vec2 right{Middle + std::abs(point.x - Middle), point.y};
    float nearest = Canvas;
    for (std::size_t index = 1; index < points_.size(); ++index) {
      const glm::vec2 from = points_[index - 1];
      const glm::vec2 way = points_[index] - from;
      const float along = std::clamp(glm::dot(right - from, way) / glm::dot(way, way), 0.0F, 1.0F);
      nearest = std::min(nearest, glm::distance(right, from + (way * along)));
    }
    return nearest;
  }

private:
  std::array<glm::vec2, (CurvePoints * EggSide.size()) + 1> points_;
};

// The skin enlarged without steps or blur: at each point the colour most of the texels around it
// agree on.
class SkinColours {
public:
  explicit SkinColours(const assets::Image& skin) : skin_{&skin} {}

  [[nodiscard]] glm::vec3 at(glm::vec2 uv) const {
    const glm::vec2 point = (uv * glm::vec2{skin_->width, skin_->height}) - 0.5F;
    const glm::ivec2 nearest{static_cast<int>(std::lround(point.x)),
                             static_cast<int>(std::lround(point.y))};
    std::array<Neighbour, Around> around;
    std::size_t count = 0;
    for (int row = -1; row <= 1; ++row) {
      for (int column = -1; column <= 1; ++column) {
        const glm::ivec2 cell = nearest + glm::ivec2{column, row};
        const glm::vec2 off = point - glm::vec2{cell};
        around[count++] = {.colour = texel(cell),
                           .weight = std::exp(-glm::dot(off, off) / (2.0F * Spread * Spread))};
      }
    }
    return agreed(around);
  }

private:
  static constexpr std::size_t Around = 9;
  static constexpr float Spread = 0.75F;
  static constexpr float Alike = 0.11F;

  struct Neighbour {
    glm::vec3 colour{0.0F};
    float weight = 0.0F;
  };

  static glm::vec3 agreed(std::span<const Neighbour, Around> around) {
    glm::vec3 best{0.0F};
    float votes = 0.0F;
    for (const Neighbour& candidate : around) {
      glm::vec3 sum{0.0F};
      float total = 0.0F;
      for (const Neighbour& other : around) {
        const glm::vec3 off = other.colour - candidate.colour;
        const float weight = other.weight * std::exp(-glm::dot(off, off) / (2.0F * Alike * Alike));
        sum += other.colour * weight;
        total += weight;
      }
      if (total > votes) {
        votes = total;
        best = sum / total;
      }
    }
    return best;
  }

  // The skin goes round the egg: its left and right edges touch.
  [[nodiscard]] glm::vec3 texel(glm::ivec2 cell) const {
    const int width = static_cast<int>(skin_->width);
    const int column = ((cell.x % width) + width) % width;
    const int row = std::clamp(cell.y, 0, static_cast<int>(skin_->height) - 1);
    const std::size_t at =
        ((static_cast<std::size_t>(row) * skin_->width) + static_cast<std::size_t>(column)) *
        PixelBytes;
    const auto channel = [&](std::size_t offset) {
      return static_cast<float>(std::to_integer<int>(skin_->pixels[at + offset])) / ByteMax;
    };
    return {channel(0), channel(1), channel(2)};
  }

  const assets::Image* skin_;
};

glm::vec3 band(const Finish& finish, glm::vec2 point) {
  if (!ShadeBand.holds(point)) {
    return finish.deep;
  }
  if (LitBand.holds(point)) {
    return finish.lit;
  }
  return BaseBand.holds(point) ? finish.base : finish.shade;
}

bool onShine(glm::vec2 point) {
  const glm::vec2 way = ShineTo - ShineFrom;
  const float along = std::clamp(glm::dot(point - ShineFrom, way) / glm::dot(way, way), 0.0F, 1.0F);
  const glm::vec2 bow{ShineBow * std::sin(std::numbers::pi_v<float> * along), 0.0F};
  return glm::distance(point, ShineFrom + (way * along) - bow) < ShineReach;
}

class EggPainter {
public:
  EggPainter(const assets::Image& skin, const Finish& finish)
      : colours_{skin}, finish_{finish},
        step_{Canvas / (static_cast<float>(finish.place.side * finish.samples) * finish.scale)} {}

  void paint(assets::Image& sheet) const {
    for (std::uint32_t row = 0; row < finish_.place.side; ++row) {
      for (std::uint32_t column = 0; column < finish_.place.side; ++column) {
        const glm::vec4 colour = pixel(column, row);
        const std::size_t at =
            ((std::size_t{finish_.place.y + row} * sheet.width) + finish_.place.x + column) *
            PixelBytes;
        for (std::size_t channel = 0; channel < PixelBytes; ++channel) {
          sheet.pixels[at + channel] = static_cast<std::byte>(std::lround(
              std::clamp(colour[static_cast<glm::length_t>(channel)], 0.0F, 1.0F) * ByteMax));
        }
      }
    }
  }

private:
  [[nodiscard]] glm::vec4 pixel(std::uint32_t column, std::uint32_t row) const {
    glm::vec3 sum{0.0F};
    float covered = 0.0F;
    for (std::uint32_t y = 0; y < finish_.samples; ++y) {
      for (std::uint32_t x = 0; x < finish_.samples; ++x) {
        const glm::vec2 cell{(column * finish_.samples) + x, (row * finish_.samples) + y};
        const float half = static_cast<float>(finish_.place.side * finish_.samples) / 2.0F;
        const glm::vec4 colour = sample(((cell + 0.5F - half) * step_) + Middle);
        sum += glm::vec3{colour} * colour.a;
        covered += colour.a;
      }
    }
    if (covered <= 0.0F) {
      return glm::vec4{0.0F};
    }
    return {sum / covered, covered / static_cast<float>(finish_.samples * finish_.samples)};
  }

  [[nodiscard]] glm::vec4 sample(glm::vec2 point) const {
    const bool inside = outline_.holds(point);
    if (finish_.smooth) {
      const float edge = outline_.distance(point);
      if (!inside) {
        return edge < InkReach ? glm::vec4{Ink, 1.0F} : glm::vec4{0.0F};
      }
      return {edge < RimReach ? Rim : shell(point), 1.0F};
    }
    if (!inside) {
      return glm::vec4{0.0F};
    }
    const bool rim = !outline_.holds(point + glm::vec2{step_, 0.0F}) ||
                     !outline_.holds(point - glm::vec2{step_, 0.0F}) ||
                     !outline_.holds(point + glm::vec2{0.0F, step_}) ||
                     !outline_.holds(point - glm::vec2{0.0F, step_});
    return {rim ? PixelInk : shell(point), 1.0F};
  }

  [[nodiscard]] glm::vec3 shell(glm::vec2 point) const {
    const float half = outline_.halfWidth(point.y);
    const glm::vec2 off = point - Middle;
    const float across = std::clamp(off.x / half, -1.0F, 1.0F);
    const float depth = std::sqrt(1.0F - (across * across)) * half;
    const glm::vec2 uv{0.5F + (std::atan2(off.x, depth) / (2.0F * std::numbers::pi_v<float>)),
                       std::atan2(std::hypot(off.x, depth), -off.y) / std::numbers::pi_v<float>};
    glm::vec3 colour = colours_.at(uv) * band(finish_, point);
    if (Gleam.holds(point)) {
      colour += (1.0F - colour) * GleamShare;
    }
    if (onShine(point)) {
      colour += (1.0F - colour) * ShineShare;
    }
    return colour;
  }

  EggOutline outline_;
  SkinColours colours_;
  Finish finish_;
  float step_;
};

void copyInto(assets::Image& sheet, const assets::Image& icon, const EggIconPlace& place) {
  const std::size_t bytes = std::size_t{icon.width} * PixelBytes;
  for (std::uint32_t row = 0; row < icon.height; ++row) {
    const std::size_t to = ((std::size_t{place.y + row} * sheet.width) + place.x) * PixelBytes;
    std::ranges::copy_n(icon.pixels.begin() + static_cast<std::ptrdiff_t>(row * bytes),
                        static_cast<std::ptrdiff_t>(bytes),
                        sheet.pixels.begin() + static_cast<std::ptrdiff_t>(to));
  }
}

} // namespace

assets::Image paintEggIconSheet(const assets::ModelData& egg, const assets::Image& skin) {
  assets::Image sheet{.width = EggIconSheetWidth,
                      .height = EggIconSheetHeight,
                      .pixels = std::vector<std::byte>(std::size_t{EggIconSheetWidth} *
                                                       EggIconSheetHeight * PixelBytes)};
  copyInto(sheet, paintEggIcon(egg, skin), DiscEggIcon);
  if (skin.pixels.empty() ||
      skin.pixels.size() != std::size_t{skin.width} * skin.height * PixelBytes) {
    return sheet;
  }
  EggPainter{skin, PixelFinish}.paint(sheet);
  EggPainter{skin, SmoothFinish}.paint(sheet);
  return sheet;
}

} // namespace dwe::app
