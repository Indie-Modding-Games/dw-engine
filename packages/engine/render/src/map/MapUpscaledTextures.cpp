#include <CoreLog.hpp>

#include <map/MapUpscaledTextures.hpp>

#include <algorithm>
#include <cstddef>
#include <numeric>

namespace dwe::render {

namespace {

// Rows of an upscaled variant uploaded per queued update, so no update outgrows a frame's upload
// memory.
constexpr std::size_t UpscaledBandBytes = std::size_t{4} << 20U;

} // namespace

void MapUpscaledTextures::upload(const UpscaledScenery& scenery) {
  release();
  scale_ = scenery.scale;
  shift_ = scenery.shift;
  const rhi::Extent extent{.width = scenery.width, .height = scenery.height};
  const std::size_t rowBytes = std::size_t{scenery.width} * sizeof(assets::PaletteColor);
  const auto bandRows =
      static_cast<std::uint32_t>(std::max<std::size_t>(1, UpscaledBandBytes / rowBytes));
  for (const std::vector<assets::PaletteColor>& texels : scenery.variants) {
    auto texture = renderer_->queueTexture(extent);
    if (!texture) {
      core::logWarning("map: cannot make the upscaled background's texture: {}",
                       texture.error().message);
      release();
      return;
    }
    textures_.push_back(*texture);
    const auto bytes = std::as_bytes(std::span{texels});
    for (std::uint32_t row = 0; row < scenery.height; row += bandRows) {
      const std::uint32_t rows = std::min(bandRows, scenery.height - row);
      const auto written = renderer_->queueTextureUpdate(
          *texture,
          {.x = 0, .y = static_cast<std::int32_t>(row), .width = scenery.width, .height = rows},
          bytes.subspan(row * rowBytes, rows * rowBytes));
      if (!written) {
        core::logWarning("map: cannot upload the upscaled background: {}", written.error().message);
        release();
        return;
      }
    }
  }
}

void MapUpscaledTextures::release() {
  for (const TextureId texture : textures_) {
    renderer_->destroyTexture(texture);
  }
  textures_.clear();
  if (ready_) {
    target_->invalidate();
  }
  ready_ = false;
}

void MapUpscaledTextures::poll() {
  if (!ready_ && !textures_.empty() && std::ranges::none_of(textures_, [this](TextureId texture) {
        return renderer_->textureWritePending(texture);
      })) {
    ready_ = true;
    target_->invalidate();
  }
}

MapPushUpscaled MapUpscaledTextures::push(std::span<const double> weights) const {
  MapPushUpscaled push{.scale = static_cast<float>(scale_), .shift = shift_};
  std::vector<std::size_t> order(std::min(weights.size(), textures_.size()));
  std::iota(order.begin(), order.end(), std::size_t{0});
  std::ranges::stable_sort(
      order, [&weights](std::size_t lhs, std::size_t rhs) { return weights[lhs] > weights[rhs]; });
  order.resize(std::min<std::size_t>(order.size(), push.textures.size()));
  double total = 0.0;
  for (const std::size_t variant : order) {
    total += weights[variant];
  }
  for (std::size_t slot = 0; slot < order.size(); ++slot) {
    push.textures[slot] = textures_[order[slot]].index;
    push.weights[slot] =
        total > 0.0 ? static_cast<float>(weights[order[slot]] / total) : (slot == 0 ? 1.0F : 0.0F);
  }
  for (std::size_t slot = order.size(); slot < push.textures.size(); ++slot) {
    push.textures[slot] = push.textures[0];
  }
  return push;
}

} // namespace dwe::render
