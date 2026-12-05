#pragma once

#include <CoreError.hpp>
#include <IndexedImage.hpp>
#include <Renderer.hpp>

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace dwe::render {

// The colours of a palette row; the background's indices are bytes.
inline constexpr std::uint32_t PaletteColors = 256;

// A palette padded to PaletteColors with transparent colours, as RGBA bytes.
std::vector<assets::PaletteColor> paletteRow(std::span<const assets::PaletteColor> palette);

// Palette indices as RGBA texels, the index in red (map.slang reads it back).
std::vector<std::byte> indexTexels(std::span<const std::uint8_t> indices);

// A texture queued for the next frame's uploads, or uploaded at once when it cannot be queued.
core::Result<TextureId> makeMapTexture(Renderer& renderer, rhi::Extent extent,
                                       std::span<const std::byte> pixels);

// Queues new texels for the whole of a texture; false, with a warning, when that fails.
bool rewriteMapTexture(Renderer& renderer, TextureId texture, rhi::Extent extent,
                       std::span<const std::byte> texels);

} // namespace dwe::render
