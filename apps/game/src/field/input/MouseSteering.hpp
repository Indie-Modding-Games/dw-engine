#pragma once

#include <dwe/platform/events.hpp>

#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

#include <cmath>
#include <optional>
#include <utility>

namespace dwe::app {

class FieldFeature;

// The mouse on the ground (R2.2): a click walks to the point around walls (click-to-move), and
// holding the button walks towards the pointer for as long as it is held, like a stick, which also
// reaches exits at the edge of the screen that no click can point at.
class MouseSteering {
public:
  // Every move of the pointer, also those the UI takes: the UI keeps the first move after a resize
  // for itself, and a click there must still land where the pointer is, not where it was before.
  void pointerMoved(const platform::MouseMoved& moved) { pointer_ = {moved.x, moved.y}; }

  // Takes the button events the UI did not. `orders` says whether a press is a walk order now
  // (PlaySession::walksByPointer): a press while a textbox, a scene or a screen holds the player is
  // theirs (the confirm that closes a page), and neither walks to where it fell nor steers while
  // held, then or once they let go.
  void handle(const platform::Event& event, const FieldFeature& scene, bool orders);

  // The click-to-move target set since the last call.
  std::optional<glm::vec3> take() { return std::exchange(target_, std::nullopt); }

  // Once per logic tick: while the button has been held for a moment, the direction towards the
  // pointer, as a stick (game::field::FieldInput).
  std::optional<glm::vec2> steer(const FieldFeature& scene, glm::vec2 windowSize);

  // A press taken by the UI (a click on the menu) must not leave the ground held.
  void release() {
    held_ = false;
    target_.reset();
  }

  // Whether a click that walks to `target` also presses confirm where the player stands: only near
  // him (on him, the machine or the character in front of him). A click farther away only walks,
  // or walking off a confirm cell (a save machine) would ask its question again with every click.
  static bool pressesInPlace(glm::vec3 target, glm::vec3 player) {
    return std::hypot(target.x - player.x, target.z - player.z) <= PressRadius;
  }

private:
  // Two cells of the collision grid.
  static constexpr float PressRadius = 200.0F;
  // A press longer than this (a quarter of a second) steers instead of only setting a target.
  static constexpr int HoldTicks = 15;
  // Closer to the pointer than this, the player stops instead of turning on the spot.
  static constexpr float DeadRadius = 30.0F;
  // The edge of the window, as a fraction of its smaller side.
  static constexpr float EdgeBand = 0.04F;

  glm::vec2 pointer_{0.0F};
  bool held_ = false;
  int heldTicks_ = 0;
  std::optional<glm::vec3> target_;
};

} // namespace dwe::app
