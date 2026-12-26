#include <CoreMath.hpp>

#include <map/WaterNoise.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <random>
#include <vector>

namespace dwe::render {

namespace {

constexpr std::size_t Size = WaterNoiseSize;
constexpr std::size_t Channels = 4;
constexpr float Deviations = 3.0F;
// Cells of noise across the texture, a channel each.
constexpr std::array<std::size_t, Channels> NoiseCells{7, 17, 44, 47};
constexpr std::array<std::size_t, 3> LaceCells{15, 34, 80};

std::byte stored(float value) {
  return static_cast<std::byte>(std::lround(std::clamp(value, 0.0F, 1.0F) * 255.0F));
}

float smooth(float t) {
  return t * t * t * ((t * ((t * 6.0F) - 15.0F)) + 10.0F);
}

// Random slopes at the corners of cells, that meet at the edges of the texture.
std::vector<float> softNoise(std::size_t cells, std::mt19937& random) {
  std::vector<glm::vec2> slopes(cells * cells);
  std::uniform_real_distribution<float> angle{0.0F, 6.2831853F};
  std::ranges::generate(slopes, [&] {
    const float a = angle(random);
    return glm::vec2{std::cos(a), std::sin(a)};
  });
  std::vector<float> values(Size * Size);
  const float step = static_cast<float>(cells) / static_cast<float>(Size);
  for (std::size_t index = 0; index < values.size(); ++index) {
    const glm::vec2 at = glm::vec2{index % Size, index / Size} * step;
    const glm::uvec2 cell{at};
    const glm::vec2 part = at - glm::vec2{cell};
    const auto corner = [&](std::uint32_t x, std::uint32_t y) {
      const std::size_t slope = (((cell.y + y) % cells) * cells) + ((cell.x + x) % cells);
      return glm::dot(slopes[slope], part - glm::vec2{x, y});
    };
    const float across = smooth(part.x);
    values[index] = glm::mix(glm::mix(corner(0, 0), corner(1, 0), across),
                             glm::mix(corner(0, 1), corner(1, 1), across), smooth(part.y));
  }
  float squares = 0.0F;
  for (const float value : values) {
    squares += value * value;
  }
  const float deviation = std::sqrt(squares / static_cast<float>(values.size()));
  std::ranges::for_each(values, [deviation](float& value) { value /= deviation; });
  return values;
}

struct LacePoints {
  std::size_t count;
  std::vector<glm::vec2> middles;
};

LacePoints scattered(std::size_t count, std::mt19937& random) {
  std::uniform_real_distribution<float> part{0.0F, 1.0F};
  LacePoints cells{.count = count, .middles = std::vector<glm::vec2>(count * count)};
  std::ranges::generate(cells.middles, [&] { return glm::vec2{part(random), part(random)}; });
  return cells;
}

// The second nearest middle less the nearest, in cells.
float wallDistance(const LacePoints& cells, glm::vec2 at) {
  const auto count = static_cast<int>(cells.count);
  const glm::vec2 cell = glm::floor(at);
  const glm::vec2 part = at - cell;
  float nearest = std::numeric_limits<float>::max();
  float second = nearest;
  for (int neighbour = 0; neighbour < 25; ++neighbour) {
    const glm::ivec2 step{(neighbour % 5) - 2, (neighbour / 5) - 2};
    const glm::ivec2 other = ((glm::ivec2{cell} + step) % count + count) % count;
    const auto index = static_cast<std::size_t>((other.y * count) + other.x);
    const float away = glm::length(glm::vec2{step} + cells.middles[index] - part);
    second = std::min(second, std::max(away, nearest));
    nearest = std::min(nearest, away);
  }
  return second - nearest;
}

std::vector<std::byte> makeNoise() {
  std::mt19937 random{5};
  std::vector<std::byte> pixels(Size * Size * Channels);
  for (std::size_t channel = 0; channel < Channels; ++channel) {
    const std::vector<float> values = softNoise(NoiseCells[channel], random);
    for (std::size_t index = 0; index < values.size(); ++index) {
      pixels[(index * Channels) + channel] = stored((values[index] / (2.0F * Deviations)) + 0.5F);
    }
  }
  return pixels;
}

std::vector<std::byte> makeLace() {
  std::mt19937 random{11};
  // Walls that are not straight.
  const std::vector<float> bendX = softNoise(17, random);
  const std::vector<float> bendY = softNoise(17, random);
  std::vector<std::byte> pixels(Size * Size * Channels, std::byte{255});
  for (std::size_t channel = 0; channel < LaceCells.size(); ++channel) {
    const LacePoints cells = scattered(LaceCells[channel], random);
    const float step = static_cast<float>(cells.count) / static_cast<float>(Size);
    for (std::size_t index = 0; index < bendX.size(); ++index) {
      const glm::vec2 at = (glm::vec2{index % Size, index / Size} * step) +
                           (glm::vec2{bendX[index], bendY[index]} * 0.13F);
      pixels[(index * Channels) + channel] = stored(wallDistance(cells, at));
    }
  }
  return pixels;
}

} // namespace

std::span<const std::byte> waterNoise() {
  static const std::vector<std::byte> Pixels = makeNoise();
  return Pixels;
}

std::span<const std::byte> waterLace() {
  static const std::vector<std::byte> Pixels = makeLace();
  return Pixels;
}

} // namespace dwe::render
