#include "field/weather/FieldMistLayer.hpp"

#include <dwe/core/log.hpp>
#include <dwe/render/map_camera.hpp>
#include <dwe/rhi/bindless.hpp>

#include <glm/vec2.hpp>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <iterator>
#include <optional>
#include <vector>

#include "field/scene/FieldCore.hpp"
#include "field/scene/TextureImages.hpp"
#include "field/weather/FieldMist.hpp"
#include "scene_prims.hpp"

namespace dwe::app {

void FieldMistLayer::addMist(std::vector<ScenePrim>& prims, double frameSeconds, bool paused) {
  const render::MapCamera& camera = core_.mapRenderer->camera();
  const glm::vec2 scroll = camera.scroll();
  const glm::ivec2 cameraNow{static_cast<std::int32_t>(std::floor(scroll.x)),
                             static_cast<std::int32_t>(std::floor(scroll.y))};
  const bool drawn = state_.mistShown && !core_.frame.mapLayerHidden &&
                     !core_.stage.sceneryHidden && !core_.stage.camera;
  // map.c: renderMap runs renderMist once a frame of the original, 20 a second, the pause
  // menu's included (PLAYTIME_FRAMES counts on under it), and in a battle; the field's own pause
  // stops it.
  const double originalFrame = core_.field->rules().transition.frameSeconds;
  if (!paused && originalFrame > 0.0) {
    state_.mistSeconds += frameSeconds;
    while (state_.mistSeconds >= originalFrame) {
      state_.mistSeconds -= originalFrame;
      if (drawn) {
        ++state_.mistFrames;
        state_.mist.frame(cameraNow, state_.mistFrames % 2 == 0);
      } else {
        state_.mist.keepCamera(cameraNow);
      }
    }
  }
  if (!drawn) {
    return;
  }
  // Between two frames of the original the layers keep up with the camera, as they would on its
  // next frame: no shudder against the background.
  const glm::vec2 shift = glm::vec2{state_.mist.camera()} - scroll;
  const render::PixelRect inside = camera.backgroundRect();
  const glm::vec2 centre = camera.viewportSize() * 0.5F;
  const float scale = camera.scale();
  const glm::vec2 areaMin = (inside.origin - centre) / scale;
  const glm::vec2 areaMax = (inside.origin + inside.size - centre) / scale;
  const MistTextures textures{.back = mistTexture(state_.mistShown->back),
                              .front = mistTexture(state_.mistShown->front)};
  std::ranges::move(mistPrims(state_.mist, textures, shift, areaMin, areaMax),
                    std::back_inserter(prims));
}

void FieldMistLayer::releaseMistTextures() {
  for (const auto& [palette, texture] : state_.mistTextures) {
    if (texture) {
      core_.renderer->destroyTexture(*texture);
    }
  }
  state_.mistTextures.clear();
}

std::optional<rhi::TextureId> FieldMistLayer::mistTexture(std::int32_t palette) {
  if (const auto found = state_.mistTextures.find(palette); found != state_.mistTextures.end()) {
    return found->second;
  }
  std::optional<rhi::TextureId> texture;
  if (auto image = mistImage(core_.map.images, palette)) {
    if (auto made = queueImage(*core_.renderer, *image)) {
      texture = *made;
    } else {
      core::logWarning("field: no texture for the mist of {}: {}", core_.map.document.id,
                       made.error().message);
    }
  } else {
    // Palettes with no colour (the cleared mist's) and maps without the picture draw nothing.
    core::logDebug("field: map {} has no mist picture with palette {}", core_.map.document.id,
                   palette);
  }
  state_.mistTextures.emplace(palette, texture);
  return texture;
}

void FieldMistLayer::leaveMap() {
  releaseMistTextures();
  state_.mistShown.reset();
}

} // namespace dwe::app
