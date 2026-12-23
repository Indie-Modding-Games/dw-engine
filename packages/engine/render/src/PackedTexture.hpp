#pragma once

#include <Renderer.hpp>
#include <RhiTexture.hpp>

namespace dwe::render {

// Creates a texture from levels made ahead, such as the BC7 ones of a KTX2 picture, whose pixels
// never change; Renderer::destroyTexture takes it away. It copies them at once, a millisecond or
// two for a megabyte: at most one a frame while the game runs, outside Drawer::draw.
core::Result<TextureId> createPackedTexture(Renderer& renderer, const rhi::TextureDesc& desc);

} // namespace dwe::render
