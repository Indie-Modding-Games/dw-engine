#include "weather/WeatherNoise.hpp"

#include <WeatherClimate.hpp>
#include <WeatherParticles.hpp>

#include <glm/common.hpp>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <numbers>
#include <optional>
#include <utility>
#include <vector>

namespace dwe::app {

namespace {

// Lightning: how often a slot strikes.
constexpr float StrikeChance = 0.7F;

using game::weather::splitmix;

} // namespace

float weatherNoise(std::uint64_t particle, std::uint64_t cycle, std::uint64_t property) {
  const std::uint64_t value =
      splitmix(splitmix(splitmix(particle) ^ cycle) ^ (property * 0x100000001B3ULL));
  return static_cast<float>(value >> 40U) / static_cast<float>(1U << 24U);
}

std::optional<LightningStrike> lightningStrike(std::int64_t slot) {
  const auto key = static_cast<std::uint64_t>(slot) ^ 0x7A3D0000ULL;
  if (weatherNoise(key, 0, 1) >= StrikeChance) {
    return std::nullopt;
  }
  // It flashes in the slot early enough to fade within it.
  const double at = (static_cast<double>(slot) * LightningSlotSeconds) +
                    (static_cast<double>(weatherNoise(key, 0, 2)) * (LightningSlotSeconds - 1.0));
  // A near strike is bright and its thunder comes soon; a far one is dim and late.
  const float near = weatherNoise(key, 0, 3);
  return LightningStrike{.at = at,
                         .strength = 0.45F + (0.55F * near),
                         .thunder = at + 0.4 + ((LongestThunderDelay - 0.4) * (1.0 - near))};
}

namespace {

// The strength of the strike lighting `seconds` and how long ago it struck, while within `longest`.
std::optional<std::pair<float, float>> strikeNow(double seconds, float longest) {
  const auto slot = static_cast<std::int64_t>(std::floor(seconds / LightningSlotSeconds));
  const std::optional<LightningStrike> strike = lightningStrike(slot);
  if (!strike) {
    return std::nullopt;
  }
  const auto since = static_cast<float>(seconds - strike->at);
  if (since < 0.0F || since > longest) {
    return std::nullopt;
  }
  return std::pair{strike->strength, since};
}

} // namespace

float lightningFlash(double seconds) {
  const auto lit = strikeNow(seconds, 0.7F);
  if (!lit) {
    return 0.0F;
  }
  const auto [strength, since] = *lit;
  // A first flicker and a second, brighter one just after.
  constexpr float Second = 0.13F;
  const float first = std::exp(-since * 14.0F);
  const float again = since >= Second ? std::exp(-(since - Second) * 8.0F) : 0.0F;
  return strength * std::min(std::max(first * 0.8F, again), 1.0F);
}

float lightningGlow(double seconds) {
  const auto lit = strikeNow(seconds, LightningGlowSeconds);
  if (!lit) {
    return 0.0F;
  }
  const auto [strength, since] = *lit;
  return strength * ReducedFlashPeak *
         std::sin(std::numbers::pi_v<float> * since / LightningGlowSeconds);
}

std::vector<std::byte> cloudNoisePixels(std::uint32_t side) {
  // Value noise on lattices of 4, 8 and 16 cells, each wrapping at the picture's edge.
  const auto lattice = [](std::uint32_t cells, std::uint32_t x, std::uint32_t y) {
    return weatherNoise(
        (static_cast<std::uint64_t>(cells) << 32U) | ((x % cells) << 16U) | (y % cells), 0, 9);
  };
  const auto smooth = [](float t) { return t * t * (3.0F - (2.0F * t)); };
  std::vector<std::byte> pixels(static_cast<std::size_t>(side) * side * 4U);
  for (std::uint32_t y = 0; y < side; ++y) {
    for (std::uint32_t x = 0; x < side; ++x) {
      float value = 0.0F;
      float weight = 0.0F;
      float amplitude = 1.0F;
      for (const std::uint32_t cells : {4U, 8U, 16U}) {
        const float fx =
            static_cast<float>(x) * static_cast<float>(cells) / static_cast<float>(side);
        const float fy =
            static_cast<float>(y) * static_cast<float>(cells) / static_cast<float>(side);
        const auto cx = static_cast<std::uint32_t>(fx);
        const auto cy = static_cast<std::uint32_t>(fy);
        const float tx = smooth(fx - static_cast<float>(cx));
        const float ty = smooth(fy - static_cast<float>(cy));
        const float top = glm::mix(lattice(cells, cx, cy), lattice(cells, cx + 1, cy), tx);
        const float bottom =
            glm::mix(lattice(cells, cx, cy + 1), lattice(cells, cx + 1, cy + 1), tx);
        value += glm::mix(top, bottom, ty) * amplitude;
        weight += amplitude;
        amplitude *= 0.5F;
      }
      const auto level = static_cast<std::byte>(std::clamp(value / weight, 0.0F, 1.0F) * 255.0F);
      const std::size_t at = (static_cast<std::size_t>(y) * side + x) * 4U;
      pixels[at] = level;
      pixels[at + 1] = level;
      pixels[at + 2] = level;
      pixels[at + 3] = std::byte{255};
    }
  }
  return pixels;
}

} // namespace dwe::app
