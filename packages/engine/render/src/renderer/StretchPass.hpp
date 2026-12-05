#pragma once

#include <RenderDrawer.hpp>

#include <memory>

namespace dwe::render {

class Renderer;

// The post pass of frames drawn at a render scale without one of their own: it stretches the
// scene back to the region (SceneGrade). Made on first use.
class StretchPass {
public:
  explicit StretchPass(Renderer& renderer) : renderer_(&renderer) {}

  // Nothing if it cannot be made.
  Drawer* drawer();

private:
  Renderer* renderer_;
  std::unique_ptr<Drawer> stretch_;
  bool failed_ = false;
};

} // namespace dwe::render
