#include <RenderUploadBudget.hpp>

#include <renderer/TextureUploads.hpp>

#include <algorithm>
#include <optional>
#include <utility>

namespace dwe::render {

namespace {

// A texture's pixels kept until the upload: from plain pointers, a single block copy also in debug
// builds, where the checked iterators copied a sprite sheet byte by byte.
std::vector<std::byte> copied(std::span<const std::byte> pixels) {
  return {pixels.data(), pixels.data() + pixels.size()};
}

// The copies leave a share of the memory to the passes, which upload their vertices after them:
// filling it all once left a map's first frame without room for its vertices.
bool copyFits(const rhi::UploadRing& upload, std::size_t bytes, bool firstCopy) {
  return textureCopyFits(upload.used(), bytes + PixelAlignment, upload.bytesPerFrame(),
                         upload.bytesPerFrame() / DrawUploadShare, firstCopy);
}

} // namespace

void TextureUploads::queue(rhi::TextureId texture, const rhi::Rect& region,
                           std::span<const std::byte> pixels, bool initialize,
                           std::size_t perFrame) {
  if (pixels.empty() || region.height == 0) {
    pending_.push_back(
        {.texture = texture, .region = region, .pixels = copied(pixels), .initialize = initialize});
    return;
  }
  const std::size_t rowBytes = pixels.size() / region.height;
  std::size_t offset = 0;
  for (const rhi::Rect& band : textureBands(region, rowBytes, perFrame)) {
    const std::size_t bytes = rowBytes * band.height;
    pending_.push_back({.texture = texture,
                        .region = band,
                        .pixels = copied(pixels.subspan(offset, bytes)),
                        .initialize = initialize && offset == 0});
    offset += bytes;
  }
}

bool TextureUploads::pending(rhi::TextureId texture) const {
  return std::ranges::any_of(
      pending_, [texture](const PendingWrite& write) { return write.texture == texture; });
}

void TextureUploads::forget(rhi::TextureId texture) {
  std::erase_if(pending_,
                [texture](const PendingWrite& write) { return write.texture == texture; });
}

void TextureUploads::apply(rhi::CommandList& commands, const TextureStore& store,
                           rhi::UploadRing& upload) {
  std::vector<PendingWrite> later;
  bool copied = false;
  for (PendingWrite& write : pending_) {
    const rhi::Image* image = store.find(write.texture);
    if (image == nullptr) {
      continue;
    }
    // New textures are cleared even when their pixels must wait: this frame may already draw them.
    if (write.initialize) {
      commands.initializeImage(*image);
      write.initialize = false;
    }
    if (write.pixels.empty()) {
      continue;
    }
    // Once one copy waits, the ones after it wait too, so updates of a texture keep their order. A
    // copy that does not fit in this frame's upload memory waits for the next frame: many textures
    // made at once (a skin's sprite sheets on its first frame) are not an error.
    std::optional<rhi::UploadAllocation> staging;
    if (later.empty() && copyFits(upload, write.pixels.size(), !copied)) {
      staging = upload.upload(std::span<const std::byte>{write.pixels}, PixelAlignment);
    }
    if (!staging) {
      later.push_back(std::move(write));
      continue;
    }
    copied = true;
    commands.writeImage(*image, write.region, *staging);
  }
  pending_ = std::move(later);
}

} // namespace dwe::render
