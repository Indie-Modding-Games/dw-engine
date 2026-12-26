#pragma once

#include <cstddef>
#include <cstdint>
#include <span>

namespace dwe::render {

// The two textures map_water.slang makes the water from, RGBA, that go on at every side.
inline constexpr std::uint32_t WaterNoiseSize = 512;

// Soft noise of four scales, one per channel, three deviations on each side of the middle.
[[nodiscard]] std::span<const std::byte> waterNoise();
// How far each texel is from the nearest wall between cells of three sizes: the lace of the foam
// and the net of light.
[[nodiscard]] std::span<const std::byte> waterLace();

} // namespace dwe::render
