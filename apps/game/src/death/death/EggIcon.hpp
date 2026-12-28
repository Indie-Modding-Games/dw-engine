#pragma once

#include <AssetsImage.hpp>
#include <ModelData.hpp>

#include <cstdint>

namespace dwe::app {

// The icon of an egg with a skin, in the three finishes of the icons (ui/common/disc_art.lua):
// the disc's look at the top left (paintEggIcon), pixel art under it and the smooth one on the
// right.
struct EggIconPlace {
  std::uint32_t x = 0;
  std::uint32_t y = 0;
  std::uint32_t side = 0;
};
inline constexpr EggIconPlace DiscEggIcon{.x = 0, .y = 0, .side = 96};
inline constexpr EggIconPlace PixelEggIcon{.x = 0, .y = 96, .side = 96};
inline constexpr EggIconPlace SmoothEggIcon{.x = 96, .y = 0, .side = 192};
inline constexpr std::uint32_t EggIconSheetWidth = 288;
inline constexpr std::uint32_t EggIconSheetHeight = 192;

[[nodiscard]] assets::Image paintEggIconSheet(const assets::ModelData& egg,
                                              const assets::Image& skin);

} // namespace dwe::app
