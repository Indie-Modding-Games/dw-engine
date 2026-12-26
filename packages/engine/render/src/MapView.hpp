#pragma once

#include <CoreMath.hpp>
#include <MapCamera.hpp>

#include <optional>

namespace dwe::render {

// Where a field map is looked at from: the map's camera following a world point (or a pixel of
// the background), and the camera of a stage of its own that may stand in for it.
class MapView {
public:
  // The map's camera for `desc`, keeping the window's size.
  void reset(const MapCameraDesc& desc) { camera_ = MapCamera{desc, camera_.viewportSize()}; }
  // The world point the map's camera centres on.
  void follow(glm::vec3 worldFocus) { focus_ = worldFocus; }
  // Sizes the cameras to the frame and centres them.
  void prepare(glm::vec2 viewport);

  // A background pixel the camera centres on in place of the world focus, until cleared: a
  // minigame that scrolls the view itself (the fishing's camera: fish.c: FISH_scrollCameraTo).
  void setFocusPixel(std::optional<glm::vec2> pixel) { focusPixel_ = pixel; }
  // The camera's shake (MapCamera::setShake), in background pixels.
  void setShake(glm::vec2 offset) { camera_.setShake(offset); }
  // How far the map's camera backs off to show the whole background (MapCamera::setViewport).
  void setWhole(float amount) { whole_ = amount; }
  // A camera of a stage of its own instead of the map's (a tournament arena: std_setup.c:
  // STD_initializeTournament): while set, camera() is it, centred on its background, and neither
  // the background nor the depth layers are drawn (the models stand on the cleared frame); the
  // markers, the billboards and the bars stay. Unset, the map's camera is back.
  void setStageCamera(const std::optional<MapCameraDesc>& desc);
  [[nodiscard]] bool staged() const { return stageCamera_.has_value(); }

  // The map's camera, or the stage's: the view and projection models must be drawn with.
  [[nodiscard]] const MapCamera& camera() const { return stageCamera_ ? *stageCamera_ : camera_; }
  // The map's own camera, a stage's camera set or not: where the field's camera points.
  [[nodiscard]] const MapCamera& mapCamera() const { return camera_; }

private:
  // The default camera until a map is set.
  MapCamera camera_{MapCameraDesc{}};
  std::optional<MapCamera> stageCamera_;
  glm::vec3 focus_{0.0F};
  std::optional<glm::vec2> focusPixel_;
  float whole_ = 0.0F;
};

} // namespace dwe::render
