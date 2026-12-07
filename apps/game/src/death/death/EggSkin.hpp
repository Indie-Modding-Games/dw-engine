#pragma once

#include <AssetsImage.hpp>
#include <BodyFace.hpp>
#include <ModelData.hpp>

#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>
#include <vector>

namespace dwe::app {

// TAMA.TMD: the four base eggs, the same mesh six pieces each, told apart by their texture and
// palette. An egg with a skin (apps/docs/modding/species.md "Eggs") is the first one's pieces
// painted by its egg.png.
inline constexpr std::string_view EggModel = "model/etcdat/tama";
inline constexpr std::size_t EggPieceCount = 6;
inline constexpr std::uint32_t EggIconSide = 32;
// Texels per icon pixel: the original's three dp a pixel, so the UI's filtering keeps it sharp.
inline constexpr std::uint32_t EggIconTexel = 3;

// The first egg's pieces with `skin` as their texture, wrapped round the egg like a world map: u
// goes once round from the back through the front (0.5) to the back again, v from the top (0)
// through the middle (0.5) to the bottom (1), seen from the egg's middle.
[[nodiscard]] std::vector<std::vector<BodyFace>>
skinEggPieces(std::span<const std::vector<BodyFace>> objects, rhi::TextureId skin);

// The egg box's icon of an egg with a skin, EggIconSide pixels of EggIconTexel texels a side: the
// egg model's first egg seen from the front, painted as skinEggPieces lays the skin, as large,
// shaded and outlined as the base eggs' drawn icons.
[[nodiscard]] assets::Image paintEggIcon(const assets::ModelData& egg, const assets::Image& skin);

} // namespace dwe::app
