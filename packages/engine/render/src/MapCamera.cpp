#include <MapCamera.hpp>

#include <algorithm>
#include <cmath>

namespace dwe::render {

namespace {

// The top-left background pixel of a window of `visible` pixels centred on `focus` along one axis:
// clamped to the background like the original's cameraX (map.c: updateDrawingOffsets and
// cameraIsAtEdge keep it in [0, width - 320], so the player leaves the centre only near the edges),
// or centred when the background is the smaller one. The corner is snapped to whole viewport pixels
// so the background does not shimmer while it scrolls.
float scrollAxis(float focus, float visible, float background, float scale) {
  if (background < visible) {
    return (background - visible) * 0.5F;
  }
  const float snapped = std::round((focus - (visible * 0.5F)) * scale) / scale;
  return std::clamp(snapped, 0.0F, background - visible);
}

// Background pixel x = H * x / d + centre.x, with d = -z the view depth; the visible window maps
// to NDC -1..1. Vulkan's NDC y points down like the background's rows, and the original's view Y
// is the negated view y.
glm::mat4 offAxisProjection(const MapCameraDesc& desc, glm::vec2 visible, glm::vec2 scroll) {
  const glm::vec2 centre = desc.backgroundSize * 0.5F;
  const float focal = desc.focalLength;
  glm::mat4 projection{0.0F};
  projection[0][0] = 2.0F * focal / visible.x;
  projection[2][0] = 1.0F - (2.0F * (centre.x - scroll.x) / visible.x);
  projection[1][1] = -2.0F * focal / visible.y;
  projection[2][1] = 1.0F - (2.0F * (centre.y - scroll.y) / visible.y);
  projection[2][2] = -MapFarClip / (MapFarClip - MapNearClip);
  projection[3][2] = -MapFarClip * MapNearClip / (MapFarClip - MapNearClip);
  projection[2][3] = -1.0F;
  return projection;
}

} // namespace

// map.c: setupMap starts centred: cameraX = width / 2 - 160.
MapCamera::MapCamera(const MapCameraDesc& desc, glm::vec2 viewport)
    : MapViewpoint(desc), focus_(desc.backgroundSize * 0.5F) {
  setViewport(viewport);
}

void MapCamera::setViewport(glm::vec2 size, float whole) {
  viewport_ = glm::max(size, glm::vec2{1.0F});
  const float own =
      std::min(viewport_.x / OriginalScreenSize.x, viewport_.y / OriginalScreenSize.y);
  const glm::vec2 fitting = viewport_ / desc().backgroundSize;
  const float all = std::min({own, fitting.x, fitting.y});
  // Even steps of `whole` look like an even pace when each scales by the same factor.
  scale_ = own * std::pow(all / own, whole);
  followBackgroundPixel(focus_);
}

// map.c: tickCameraFollowPlayer moves the camera by the player's whole projected movement every
// frame, with no easing or dead zone. It only does so while the d-pad moves the player, which here
// is the same as always, and while the tamer's state is 0: during a map change's walk-out the
// camera stays put, which the caller does by keeping the focus (tamer.c: checkMapInteraction calls
// unsetCameraFollowPlayer).
void MapCamera::follow(glm::vec3 worldFocus) {
  if (const auto point = projectToBackground(worldFocus)) {
    followBackgroundPixel(point->pixel);
  }
}

void MapCamera::followBackgroundPixel(glm::vec2 pixel) {
  focus_ = pixel;
  const glm::vec2 visible = visibleSize();
  scroll_ = {
      scrollAxis(pixel.x, visible.x, desc().backgroundSize.x, scale_),
      scrollAxis(pixel.y, visible.y, desc().backgroundSize.y, scale_),
  };
  // A drawing offset moves what is drawn the other way from the window's scroll.
  scroll_ -= shake_;
  projection_ = offAxisProjection(desc(), visible, scroll_);
}

PixelRect MapCamera::backgroundRect() const {
  const glm::vec2 topLeft = glm::max(backgroundToWindow({0.0F, 0.0F}), glm::vec2{0.0F});
  const glm::vec2 bottomRight = glm::min(backgroundToWindow(desc().backgroundSize), viewport_);
  return {.origin = topLeft, .size = glm::max(bottomRight - topLeft, glm::vec2{0.0F})};
}

glm::vec2 MapCamera::backgroundToWindow(glm::vec2 pixel) const {
  return (pixel - scroll_) * scale_;
}

glm::vec2 MapCamera::windowToBackground(glm::vec2 window) const {
  return (window / scale_) + scroll_;
}

std::optional<glm::vec2> MapCamera::worldToWindow(glm::vec3 world) const {
  const auto point = projectToBackground(world);
  if (!point) {
    return std::nullopt;
  }
  return backgroundToWindow(point->pixel);
}

std::optional<glm::vec3> MapCamera::pickGround(glm::vec2 window, float groundHeight) const {
  return groundAt(windowToBackground(window), groundHeight);
}

float MapCamera::depthBufferValue(float viewDepth) {
  return MapFarClip * (viewDepth - MapNearClip) / (viewDepth * (MapFarClip - MapNearClip));
}

glm::vec4 MapCamera::backgroundToClip(glm::vec2 pixel, float viewDepth) const {
  const glm::vec2 ndc = ((pixel - scroll_) / visibleSize() * 2.0F) - 1.0F;
  return {ndc, depthBufferValue(viewDepth), 1.0F};
}

MapCameraDesc mapCameraDesc(const OriginalMapCamera& camera) {
  // map.c: loadMapSetup applies the viewpoint and the reference shifted left by one.
  const auto doubled = [](glm::ivec3 value) {
    return core::fromOriginalAxes(glm::vec3{value * 2});
  };
  return {
      .eye = doubled(camera.viewpoint),
      .target = doubled(camera.reference),
      .focalLength = static_cast<float>(camera.projection),
      .backgroundSize = glm::vec2{camera.tiles * TileSize},
  };
}

MapCameraDesc mapCameraDesc(const assets::MapDocument& map) {
  return mapCameraDesc(OriginalMapCamera{
      .viewpoint = map.camera.viewpoint,
      .reference = map.camera.reference,
      .projection = map.camera.projection,
      .tiles = {map.tiles.width, map.tiles.height},
  });
}

} // namespace dwe::render
