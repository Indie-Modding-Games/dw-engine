#pragma once

#include <CommandList.hpp>
#include <RhiTypes.hpp>
#include <UploadRing.hpp>

#include <renderer/TextureStore.hpp>

#include <cstddef>
#include <span>
#include <vector>

namespace dwe::render {

// Texture uploads queued for the next frame (Renderer::queueTexture, queueTextureUpdate), copied
// in order before its passes as far as its upload memory goes. A write larger than a frame's
// memory less the passes' share (textureBandRows) is queued as bands of rows, which go up over as
// many frames as they need.
class TextureUploads {
public:
  // initialize: a texture made without its pixels, cleared before anything samples it. perFrame:
  // the upload memory of a frame, which sets the bands.
  void queue(rhi::TextureId texture, const rhi::Rect& region, std::span<const std::byte> pixels,
             bool initialize, std::size_t perFrame);
  [[nodiscard]] bool pending(rhi::TextureId texture) const;
  void forget(rhi::TextureId texture);
  // Records the queued uploads that fit in this frame's upload memory.
  void apply(rhi::CommandList& commands, const TextureStore& store, rhi::UploadRing& upload);

private:
  struct PendingWrite {
    rhi::TextureId texture;
    rhi::Rect region;
    std::vector<std::byte> pixels;
    bool initialize = false;
  };

  std::vector<PendingWrite> pending_;
};

} // namespace dwe::render
