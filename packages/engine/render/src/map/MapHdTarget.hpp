#pragma once

#include <CoreMath.hpp>
#include <Renderer.hpp>

#include <vector>

namespace dwe::render {

// HD scenery's background filtered at the window's size (SceneTextures::create). The
// background scaled to the window (pixel p of it at p * scale) is kept with its pixel u at u modulo
// the target's size; the window's pixel w shows the scaled background's w + shift, the scroll in
// window pixels rounded (half a window pixel at most from where the quad is). The target holds the
// window's pixels for the shift it was filled at, when filled.
class MapHdTarget {
public:
  explicit MapHdTarget(Renderer& renderer) : renderer_(&renderer) {}

  // Makes the target the window's size (a new one when the window changed size).
  void keep(rhi::Extent extent);
  void release();
  // What the target holds no longer matches the background: the next pass fills all of it.
  void invalidate() { filled_ = false; }
  // The scroll in window pixels and the scale it is seen at; another scale moves every pixel.
  void look(glm::ivec2 shift, float scale);
  // The window's pixels to filter this frame (x, y, end x, end y): all of them, or the strips the
  // scroll uncovered since the target was last filled. The target counts as filled from now on,
  // unless the colours it is filled from are still waiting for the upload memory.
  [[nodiscard]] std::vector<glm::ivec4> takeRegions(bool colorsPending);

  [[nodiscard]] TextureId texture() const { return texture_; }
  [[nodiscard]] rhi::Extent extent() const { return extent_; }
  [[nodiscard]] glm::ivec2 shift() const { return shift_; }
  // Whether the target holds what the window shows this frame, for targets of this size.
  [[nodiscard]] bool ready(rhi::Extent extent) const {
    return texture_.valid() && filled_ && extent_ == extent && filledShift_ == shift_;
  }
  // Where the target has the window's top-left pixel (MapPush::screenShiftX and Y).
  [[nodiscard]] glm::uvec2 screenShift() const;

private:
  Renderer* renderer_;
  TextureId texture_{};
  rhi::Extent extent_{};
  glm::ivec2 shift_{0};
  glm::ivec2 filledShift_{0};
  float scale_ = 1.0F;
  bool filled_ = false;
};

} // namespace dwe::render
