#pragma once

#include <CoreMath.hpp>
#include <Renderer.hpp>
#include <RhiBindless.hpp>

#include <cstdint>

namespace dwe::render {

// How the background and the depth layers read HD scenery this frame: smooth when the
// background's colours are resolved, from the HD target when its pass filled it for this frame.
struct MapHdSampling {
  bool smooth = false;
  bool screen = false;
  // The background's resolved colours.
  TextureId colors{};
  // The HD target when screen, else no texture, and where it has the window's top-left pixel.
  std::uint32_t screenTexture = rhi::TextureId::InvalidIndex;
  glm::uvec2 screenShift{0};
};

} // namespace dwe::render
