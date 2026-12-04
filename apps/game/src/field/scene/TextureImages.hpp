#pragma once

#include <dwe/assets/image.hpp>
#include <dwe/core/error.hpp>
#include <dwe/rhi/bindless.hpp>

#include <cstddef>

namespace dwe::render {
class MapRenderer;
class Renderer;
} // namespace dwe::render

namespace dwe::app {

// Every drawn texel of the image (alpha not 0) gets that alpha.
void setDrawnAlpha(assets::Image& image, std::byte alpha);
// The image as one of the renderer's textures.
[[nodiscard]] core::Result<rhi::TextureId> queueImage(render::Renderer& renderer,
                                                      const assets::Image& image);
// The image as a billboard texture of the map, or why either could not be made.
[[nodiscard]] core::Result<std::size_t> addBillboard(render::MapRenderer& map,
                                                     const core::Result<assets::Image>& image);

} // namespace dwe::app
