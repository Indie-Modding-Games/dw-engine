#pragma once

#include <CoreMath.hpp>
#include <FieldBodies.hpp>
#include <MapDocument.hpp>

#include <optional>

namespace dwe::game::field {

// The field's camera as the logic needs it: the heading the stick goes by, and the point a script
// holds or pans it to.
class StageCamera {
public:
  explicit StageCamera(const FieldBodies& bodies) : bodies_(&bodies) {}

  // Takes the new map's camera heading and forgets the rest point.
  void enter(const assets::MapCameraSetup& camera);
  // The ground direction away from the camera, from the map's camera: where "up" on the stick goes.
  [[nodiscard]] glm::vec3 forward() const { return forward_; }
  // The ground direction the map's camera looks, unrounded.
  [[nodiscard]] glm::vec2 view() const { return view_; }
  // Where the camera looks while a script holds it; nothing: at the player.
  [[nodiscard]] std::optional<glm::vec3> scripted() const { return scripted_; }
  // Where the field's camera points while it follows the player, on the player's ground: map.c:
  // tickCameraFollowPlayer follows by differences, so after a battle it need not be the player. A
  // script's camera starts there (script_interp.c: scriptPauseGame leaves it put); nothing: at the
  // player. A new map forgets it.
  void setRest(std::optional<glm::vec3> point) { rest_ = point; }
  // Whether the camera backs off until the whole map shows. Letting go of it or a new map ends it.
  [[nodiscard]] auto& whole(this auto& self) { return self.whole_; }
  // Pans the held camera to `focus` in `seconds` (map.c: tickCameraMovement).
  void pan(glm::vec3 focus, float seconds);
  [[nodiscard]] bool panning() const { return pan_.has_value(); }
  // Moves the held camera by `by` (map.c: moveCameraByDiff).
  void shift(glm::vec3 by);
  // script_interp.c: scriptPauseGame stops following the player: the camera stays put.
  void hold() { scripted_ = start(); }
  void holdAt(glm::vec3 point) { scripted_ = point; }
  // partner.c: setCameraFollowPlayer.
  void release();
  void tick(float seconds);

private:
  struct Pan {
    glm::vec3 from{};
    glm::vec3 to{};
    float seconds = 0.0F;
    float elapsed = 0.0F;
  };

  // Where a script's camera starts: the camera's rest point, or the player.
  [[nodiscard]] glm::vec3 start() const;

  const FieldBodies* bodies_;
  glm::vec3 forward_{0.0F, 0.0F, -1.0F};
  glm::vec2 view_{0.0F, -1.0F};
  std::optional<glm::vec3> scripted_;
  std::optional<glm::vec3> rest_;
  std::optional<Pan> pan_;
  bool whole_ = false;
};

} // namespace dwe::game::field
