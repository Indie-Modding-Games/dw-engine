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
// in order before its passes as far as its upload memory goes.
class TextureUploads {
public:
  // initialize: a texture made without its pixels, cleared before anything samples it.
  void queue(rhi::TextureId texture, const rhi::Rect& region, std::span<const std::byte> pixels,
             bool initialize);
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
