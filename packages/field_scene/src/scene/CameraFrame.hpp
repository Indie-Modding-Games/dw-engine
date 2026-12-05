#pragma once

#include <MapCamera.hpp>
#include <ScenePrims.hpp>

namespace dwe::app {

// The frame the scene's primitives are placed in: the map camera's view.
[[nodiscard]] inline ScenePrimFrame cameraFrame(const render::MapCamera& camera) {
  return {.view = camera.view(), .projection = camera.projection(), .pixelScale = camera.scale()};
}

} // namespace dwe::app
