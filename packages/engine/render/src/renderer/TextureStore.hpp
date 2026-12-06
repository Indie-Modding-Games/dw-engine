#pragma once

#include <CoreError.hpp>
#include <RhiBindless.hpp>
#include <RhiImage.hpp>
#include <RhiTypes.hpp>

#include <cstddef>
#include <memory>
#include <optional>
#include <span>
#include <vector>

namespace dwe::render {

// The renderer's textures: their images, indexed by their ids in the bindless table.
class TextureStore {
public:
  explicit TextureStore(std::unique_ptr<rhi::BindlessTable> bindless)
      : bindless_(std::move(bindless)) {}

  core::Result<rhi::TextureId> add(rhi::Image image);
  // Puts another image under the same id; frames in flight must not sample the old one.
  void replace(rhi::TextureId texture, rhi::Image image);
  void remove(rhi::TextureId texture);
  // Replaces a region of a texture's pixels, waiting for the GPU.
  core::Result<void> write(rhi::TextureId texture, const rhi::Rect& region,
                           std::span<const std::byte> pixels);
  [[nodiscard]] const rhi::Image* find(rhi::TextureId texture) const;
  [[nodiscard]] const rhi::BindlessTable& bindless() const { return *bindless_; }

private:
  std::unique_ptr<rhi::BindlessTable> bindless_;
  std::vector<std::optional<rhi::Image>> textures_;
};

} // namespace dwe::render
