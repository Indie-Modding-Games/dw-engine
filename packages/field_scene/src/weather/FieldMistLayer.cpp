#include "weather/FieldMistLayer.hpp"

#include <CoreLog.hpp>
#include <MapCamera.hpp>
#include <RhiBindless.hpp>
#include <ScenePrims.hpp>

#include <glm/vec2.hpp>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <optional>
#include <vector>

#include "scene/FieldCore.hpp"
#include "scene/TextureImages.hpp"
#include "weather/FieldMist.hpp"
#include "weather/MistCover.hpp"
#include "weather/SoftMist.hpp"

namespace dwe::app {

MistDrawn FieldMistLayer::advanceMist(double frameSeconds, bool paused) {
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
    return {};
  }
  // Between two frames of the original the layers keep up with the camera, as they would on its
  // next frame: no shudder against the background.
  const glm::vec2 shift = glm::vec2{state_.mist.camera()} - scroll;
  const render::PixelRect inside = camera.backgroundRect();
  const glm::vec2 centre = camera.viewportSize() * 0.5F;
  const float scale = camera.scale();
  const glm::vec2 areaMin = (inside.origin - centre) / scale;
  const glm::vec2 areaMax = (inside.origin + inside.size - centre) / scale;
  const MistPicture back = mistPicture(state_.mistShown->back);
  const MistPicture front = mistPicture(state_.mistShown->front);
  const bool soft = core_.map.images.finished;
  const float night = nightShown();
  const MistTextures textures{.back = back.texture,
                              .front = front.texture,
                              .soft = soft,
                              .backShare = soft ? mistShare(back.grey, night) : MistShare{},
                              .frontShare = soft ? mistShare(front.grey, night) : MistShare{},
                              .backPeak = back.peak,
                              .frontPeak = front.peak};
  return {.prims = mistPrims(state_.mist, textures, shift, areaMin, areaMax),
          .shownOver = soft ? shownOverMist(mistCover(textures)) : 0.0F};
}

void FieldMistLayer::releaseMistTextures() {
  for (const auto& [palette, picture] : state_.mistTextures) {
    if (picture.texture) {
      core_.renderer->destroyTexture(*picture.texture);
    }
  }
  state_.mistTextures.clear();
}

float FieldMistLayer::nightShown() const {
  const auto shown = core_.mapRenderer->colors().fade().shownWeights();
  return shown.size() > assets::NightHour ? static_cast<float>(shown[assets::NightHour]) : 0.0F;
}

MistPicture FieldMistLayer::mistPicture(std::int32_t palette) {
  if (const auto found = state_.mistTextures.find(palette); found != state_.mistTextures.end()) {
    return found->second;
  }
  MistPicture picture;
  if (auto image = mistImage(core_.map.images, palette)) {
    if (core_.map.images.finished) {
      image = softMist(*image);
      picture.grey = mistGrey(*image);
      picture.peak = mistPeak(*image);
    }
    if (auto made = queueImage(*core_.renderer, *image)) {
      picture.texture = *made;
    } else {
      core::logWarning("field: no texture for the mist of {}: {}", core_.map.document.id,
                       made.error().message);
    }
  } else {
    // Palettes with no colour (the cleared mist's) and maps without the picture draw nothing.
    core::logDebug("field: map {} has no mist picture with palette {}", core_.map.document.id,
                   palette);
  }
  state_.mistTextures.emplace(palette, picture);
  return picture;
}

void FieldMistLayer::leaveMap() {
  releaseMistTextures();
  state_.mistShown.reset();
}

} // namespace dwe::app
