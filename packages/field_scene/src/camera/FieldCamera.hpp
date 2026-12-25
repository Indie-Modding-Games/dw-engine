#pragma once

#include <MapCamera.hpp>
#include <RenderMapLayers.hpp>
#include <UiFrame.hpp>

#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

#include <optional>

#include "camera/CameraFollow.hpp"
#include "camera/PartnerFraming.hpp"
#include "camera/RideLook.hpp"
#include "camera/WholeView.hpp"
#include "scene/FieldCore.hpp"

namespace dwe::app {

class FieldFeature;
struct FieldCore;

// Where the player stands on the window, in percent (the settings field.player_x and
// field.player_y), for the original look's boxes that grow from the player (game_menu.c:
// createMenuBox and inventory.c: createInventoryView start from getEntityScreenPos(ENTITY_TABLE[0],
// 1), the player's second bone). Published as the game menu or the bag opens; the player does not
// move while either is open.
void publishPlayerPoint(ui::UiFrame& ui, const FieldFeature& scene);

struct FieldCameraState {
  // What the camera centres on; it stays put during a map change's walk-out.
  std::optional<glm::vec3> cameraFocus;
  bool cameraHeld = false;
  FieldCameraFollow cameraFollow;
  std::optional<glm::vec2> cameraPixel;
  bool frameTallPartner = false;
  PartnerFraming framing;
  WholeView whole;
  RideLook rideLook;
};

// The partner the camera frames: where it stands and its height in world units.
struct FramedPartner {
  glm::vec3 feet{0.0F};
  float height = 0.0F;
};

class FieldCamera {
public:
  FieldCamera(FieldCore& core, FieldCameraState& state) : core_(core), state_(state) {}
  // The background pixel the map's camera centres on instead of following the player, until
  // cleared (the fishing's camera; nothing gives the camera back to the field).
  void setCameraPixel(std::optional<glm::vec2> pixel) { state_.cameraPixel = pixel; }
  // While held the camera stays where it points: map.c: tickCameraFollowPlayer follows the player
  // only in its state 0, never in a battle, where the player runs back on screen.
  void holdCamera(bool held) { state_.cameraHeld = held; }
  // The map's camera, while a map is shown.
  [[nodiscard]] const render::MapCamera* camera() const;
  // The map's camera, which a scene's camera starts from.
  [[nodiscard]] const render::MapCamera& mapCamera() const { return core_.mapRenderer->camera(); }
  // The ground point under a window pixel (drawable pixels, as MouseMoved gives), for
  // click-to-move.
  [[nodiscard]] std::optional<glm::vec3> pickGround(glm::vec2 windowPixel) const;
  // Where a world point appears in the window, in drawable pixels; nothing if it is behind the
  // camera.
  [[nodiscard]] std::optional<glm::vec2> worldToWindow(glm::vec3 world) const;
  // The same point as fractions of the window's width and height from its top-left corner.
  [[nodiscard]] std::optional<glm::vec2> worldToWindowFraction(glm::vec3 world) const;
  // map.c: entityIsOffScreen: a corner of the box of that radius and height standing on `feet`
  // shows in the window.
  [[nodiscard]] bool boxOnScreen(glm::vec3 feet, float radius, float height) const;
  // The map's sprite objects, which scripts and the gym's courses move (overworld.c:
  // tickMoveObjectTo, moveMapObjectsWithLimit).
  [[nodiscard]] render::MapDepthLayers& mapLayers() { return core_.mapRenderer->layers(); }
  // A technique hid the map's layer this frame (battle_effect.c: BTL_disableMapLayer,
  // setMapLayerEnabled(0)): the map's picture and its objects are not drawn, the fighters are.
  void setMapLayerHidden(bool hidden) { core_.frame.mapLayerHidden = hidden; }
  // The background pixel the map's camera centres on (FieldCameraFollow), and the field told where
  // that is on the ground; nothing without a map.
  [[nodiscard]] std::optional<glm::vec2> followPixel(glm::vec3 player, bool following);
  // The same with the partner framed (frame_tall_partner) over `seconds` of this frame.
  [[nodiscard]] std::optional<glm::vec2> followPixel(glm::vec3 player, bool following,
                                                     std::optional<FramedPartner> partner,
                                                     double seconds);
  void setFrameTallPartner(bool on) {
    if (state_.frameTallPartner != on) {
      state_.frameTallPartner = on;
      state_.framing.reset();
    }
  }

private:
  glm::vec2 frameShift(const render::MapCamera& camera, glm::vec2 player,
                       std::optional<FramedPartner> partner, double seconds);

  FieldCore& core_;
  FieldCameraState& state_;
};

} // namespace dwe::app
