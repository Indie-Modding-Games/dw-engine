#include <CoreMath.hpp>

#include <map/LampMoments.hpp>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <vector>

namespace dwe::render {

namespace {

constexpr std::uint32_t Columns = 64;
constexpr std::size_t LampPixelBytes = 4;
// How bright a lamp's cell is, of the brightest there is, and of the cells round it: what a lamp
// lights is as bright as it, but wide.
constexpr float LampLeast = 0.12F;
constexpr float LampStandsOut = 6.5F;
constexpr std::int32_t Round = 3;
// Bright cells nearer than this are one lamp's.
constexpr float SameLamp = 5.0F;
// Even steps in an order that looks like none.
constexpr float MomentStep = 0.618034F;

struct Cells {
  std::uint32_t rows = 1;
  std::vector<float> light;

  [[nodiscard]] static glm::vec2 placeOf(std::size_t cell) {
    return {static_cast<float>(cell % Columns), static_cast<float>(cell / Columns)};
  }
  [[nodiscard]] float round(std::size_t cell) const {
    const auto middle = glm::ivec2{placeOf(cell)};
    const glm::ivec2 low = glm::max(middle - Round, 0);
    const glm::ivec2 high = glm::min(middle + Round, glm::ivec2{Columns, rows} - 1);
    float sum = 0.0F;
    for (std::int32_t y = low.y; y <= high.y; ++y) {
      for (std::int32_t x = low.x; x <= high.x; ++x) {
        sum += light[(static_cast<std::size_t>(y) * Columns) + static_cast<std::size_t>(x)];
      }
    }
    constexpr float Side = (2.0F * Round) + 1.0F;
    return sum / (Side * Side);
  }
};

Cells cellsOf(const assets::Image& lamps, std::uint32_t rows) {
  Cells cells{.rows = rows, .light = std::vector<float>(std::size_t{Columns} * rows)};
  for (std::size_t y = 0; y < lamps.height; ++y) {
    const std::size_t row = (y * rows / lamps.height) * Columns;
    for (std::size_t x = 0; x < lamps.width; ++x) {
      const std::size_t at = ((y * lamps.width) + x) * LampPixelBytes;
      int sum = 0;
      for (std::size_t channel = 0; channel < 3; ++channel) {
        sum += std::to_integer<int>(lamps.pixels[at + channel]);
      }
      const float light = static_cast<float>(sum) / 765.0F;
      // A lamp counts for far more than all it lights.
      cells.light[row + (x * Columns / lamps.width)] += light * light * light * light;
    }
  }
  return cells;
}

// The brightest cell of each lamp, the brightest lamp first.
std::vector<glm::vec2> lampsOf(const Cells& cells) {
  const float least = std::ranges::max(cells.light) * LampLeast;
  std::vector<std::size_t> order;
  for (std::size_t cell = 0; cell < cells.light.size(); ++cell) {
    if (cells.light[cell] > least && cells.light[cell] > LampStandsOut * cells.round(cell)) {
      order.push_back(cell);
    }
  }
  std::ranges::stable_sort(order, std::greater{},
                           [&](std::size_t cell) { return cells.light[cell]; });
  std::vector<glm::vec2> lamps;
  for (const std::size_t cell : order) {
    const glm::vec2 place = Cells::placeOf(cell);
    if (std::ranges::none_of(
            lamps, [&](glm::vec2 lamp) { return glm::distance(lamp, place) < SameLamp; })) {
      lamps.push_back(place);
    }
  }
  return lamps;
}

std::byte momentOf(std::size_t lamp) {
  const float turn = MomentStep * static_cast<float>(lamp);
  return static_cast<std::byte>(std::lround((turn - std::floor(turn)) * 255.0F));
}

} // namespace

assets::Image lampMoments(const std::array<const assets::Image*, assets::MaxLampLights>& groups) {
  const auto first = std::ranges::find_if(groups, std::identity{});
  if (first == groups.end()) {
    return {};
  }
  const std::uint32_t rows =
      std::max((((*first)->height * Columns) + ((*first)->width / 2)) / (*first)->width, 1U);
  assets::Image moments{.width = Columns,
                        .height = rows,
                        .pixels =
                            std::vector<std::byte>(std::size_t{Columns} * rows * LampPixelBytes)};
  std::size_t before = 0;
  for (std::size_t group = 0; group < groups.size(); ++group) {
    if (groups[group] == nullptr) {
      continue;
    }
    const std::vector<glm::vec2> lamps = lampsOf(cellsOf(*groups[group], rows));
    for (std::size_t cell = 0; !lamps.empty() && cell < std::size_t{Columns} * rows; ++cell) {
      const auto nearest = std::ranges::min_element(
          lamps, {}, [&](glm::vec2 lamp) { return glm::distance(lamp, Cells::placeOf(cell)); });
      moments.pixels[(cell * LampPixelBytes) + group] =
          momentOf(before + static_cast<std::size_t>(nearest - lamps.begin()));
    }
    before += lamps.size();
  }
  return moments;
}

void addLampMoments(assets::MapLayerImages& images) {
  const std::vector<assets::MapLampLight>& lights = images.layers.lights;
  if (lights.empty()) {
    return;
  }
  std::array<const assets::Image*, assets::MaxLampLights> groups{};
  std::ranges::transform(lights, groups.begin(), [&](const assets::MapLampLight& light) {
    return images.find(light.picture);
  });
  images.pictures.emplace_back(LampMomentsName, lampMoments(groups));
}

} // namespace dwe::render
