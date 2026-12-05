#pragma once

#include <RenderSceneryUpscale.hpp>
#include <Renderer.hpp>

#include <map/MapHdTarget.hpp>
#include <map/MapPush.hpp>

#include <cstdint>
#include <span>
#include <vector>

namespace dwe::render {

// HD scenery's upscaled background on the GPU: one texture per palette variant, used once all
// are uploaded. Whenever what it shows changes, the HD target is filled again.
class MapUpscaledTextures {
public:
  MapUpscaledTextures(Renderer& renderer, MapHdTarget& target)
      : renderer_(&renderer), target_(&target) {}

  // Queues the upload of every variant, in bands that fit a frame's upload memory.
  void upload(const UpscaledScenery& scenery);
  void release();
  // Whether every texture is uploaded, checked once per frame.
  void poll();
  [[nodiscard]] bool ready() const { return ready_; }
  // map.slang's upscaled textures for colours that are `weights` of each variant: the (at most
  // three) variants they mix, heaviest first.
  [[nodiscard]] MapPushUpscaled push(std::span<const double> weights) const;

private:
  Renderer* renderer_;
  MapHdTarget* target_;
  std::vector<TextureId> textures_;
  bool ready_ = false;
  // Where the background's texels fall in the textures (UpscaledScenery::scale and shift).
  std::uint32_t scale_ = 2;
  float shift_ = 0.0F;
};

} // namespace dwe::render
