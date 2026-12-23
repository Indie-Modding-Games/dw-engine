#include <WorldChartFog.hpp>

#include <algorithm>
#include <cmath>
#include <iterator>
#include <span>

namespace dwe::game::world_chart {

namespace {

constexpr float Margin = 5.0F;
constexpr float FullCover = 1.0F;
constexpr float NextZoneCover = 0.88F;
constexpr float KnownClears = 0.8F;
// Each softening averages this many texels to each side, three times over: close to a Gaussian.
constexpr int SoftTexels = 5;
constexpr int SoftPasses = 3;

// A grid of cover from 0 to 1 over the chart.
struct Grid {
  std::size_t width;
  std::size_t height;
  std::vector<float> cover;

  Grid(std::size_t columns, std::size_t rows)
      : width{columns}, height{rows}, cover(columns * rows) {}
};

void fill(Grid& grid, const Outline& outline, glm::vec2 origin, float cover) {
  const auto column = [&](float x) {
    const float texel = std::round((x - origin.x) * FogTexelsPerUnit);
    return static_cast<std::size_t>(std::clamp(texel, 0.0F, static_cast<float>(grid.width)));
  };
  for (std::size_t row = 0; row < grid.height; ++row) {
    const float y = origin.y + ((static_cast<float>(row) + 0.5F) / FogTexelsPerUnit);
    const std::vector<float> xs = outlineCrossings(outline, y);
    for (std::size_t pair = 0; pair + 1 < xs.size(); pair += 2) {
      const auto line = std::span{grid.cover}.subspan(row * grid.width, grid.width);
      for (std::size_t x = column(xs[pair]); x < column(xs[pair + 1]); ++x) {
        line[x] = std::max(line[x], cover);
      }
    }
  }
}

// Averages each value of a line with its neighbours; `step` apart in the grid.
void softenLine(std::vector<float>& cover, std::size_t first, std::size_t step, std::size_t count,
                std::vector<float>& sums) {
  sums.assign(count + 1, 0.0F);
  for (std::size_t i = 0; i < count; ++i) {
    sums[i + 1] = sums[i] + cover[first + (i * step)];
  }
  for (std::size_t i = 0; i < count; ++i) {
    const std::size_t from = i < SoftTexels ? 0 : i - SoftTexels;
    const std::size_t to = std::min(i + SoftTexels + 1, count);
    cover[first + (i * step)] = (sums[to] - sums[from]) / static_cast<float>(to - from);
  }
}

void soften(Grid& grid) {
  std::vector<float> sums;
  for (int pass = 0; pass < SoftPasses; ++pass) {
    for (std::size_t row = 0; row < grid.height; ++row) {
      softenLine(grid.cover, row * grid.width, 1, grid.width, sums);
    }
    for (std::size_t column = 0; column < grid.width; ++column) {
      softenLine(grid.cover, column, grid.width, grid.height, sums);
    }
  }
}

} // namespace

std::uint8_t FogMask::at(glm::vec2 point) const {
  if (!box.contains(point) || cover.empty()) {
    return 0;
  }
  const glm::vec2 texel = (point - box.min) * FogTexelsPerUnit;
  const auto x = std::min(static_cast<std::size_t>(texel.x), std::size_t{width} - 1);
  const auto y = std::min(static_cast<std::size_t>(texel.y), std::size_t{height} - 1);
  return cover[(y * width) + x];
}

FogMask fogOver(const WorldChart& chart, const Known& known) {
  if (chart.zones.empty()) {
    return {};
  }
  Box box = boxOf(chart.zones.front());
  for (const Zone& zone : chart.zones) {
    box.include(boxOf(zone));
  }
  box.min -= Margin;
  box.max += Margin;
  const glm::uvec2 size{glm::ceil(box.size() * FogTexelsPerUnit)};
  Grid unknownGround{size.x, size.y};
  Grid knownGround{size.x, size.y};
  for (const Zone& zone : chart.zones) {
    const bool seen = known.zones.contains(zone.id);
    const float cover = known.nextZones.contains(zone.id) ? NextZoneCover : FullCover;
    for (const Outline& outline : zone.outlines) {
      fill(seen ? knownGround : unknownGround, outline, box.min, seen ? FullCover : cover);
    }
  }
  soften(unknownGround);
  soften(knownGround);
  FogMask mask{.box = box, .width = size.x, .height = size.y, .cover = {}};
  mask.box.max = box.min + (glm::vec2{size} / FogTexelsPerUnit);
  std::ranges::transform(unknownGround.cover, knownGround.cover, std::back_inserter(mask.cover),
                         [](float unknown, float clear) {
                           const float cover = unknown * (1.0F - (clear * KnownClears));
                           return static_cast<std::uint8_t>(std::lround(cover * 255.0F));
                         });
  return mask;
}

} // namespace dwe::game::world_chart
