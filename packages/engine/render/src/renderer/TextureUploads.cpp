#include <RenderUploadBudget.hpp>

#include <renderer/TextureUploads.hpp>

#include <algorithm>
#include <optional>
#include <utility>

namespace dwe::render {

namespace {

// The alignment of a texture copy's source in the upload memory: one RGBA8 pixel.
constexpr std::size_t PixelAlignment = 4;

// A texture's pixels kept until the upload: from plain pointers, a single block copy also in debug
// builds, where the checked iterators copied a sprite sheet byte by byte.
std::vector<std::byte> copied(std::span<const std::byte> pixels) {
  return {pixels.data(), pixels.data() + pixels.size()};
}

// The copies leave a share of the memory to the passes, which upload their vertices after them:
// filling it all once left a map's first frame without room for its vertices. One larger than a
// whole frame's memory never fits: the upload says so.
bool copyFits(const rhi::UploadRing& upload, std::size_t bytes, bool firstCopy) {
  return textureCopyFits(upload.used(), bytes + PixelAlignment, upload.bytesPerFrame(),
                         upload.bytesPerFrame() / DrawUploadShare, firstCopy) ||
         bytes > upload.bytesPerFrame();
}

} // namespace

void TextureUploads::queue(rhi::TextureId texture, const rhi::Rect& region,
                           std::span<const std::byte> pixels, bool initialize) {
  pending_.push_back(
      {.texture = texture, .region = region, .pixels = copied(pixels), .initialize = initialize});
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
