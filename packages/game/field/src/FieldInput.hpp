#pragma once

#include <CoreMath.hpp>
#include <SceneComponents.hpp>
#include <SceneWorld.hpp>

#include <cstddef>
#include <cstdint>
#include <optional>

namespace dwe::game::field {

// What the player wants this tick, as plain values: the app turns keys, sticks and clicks into
// this.
struct FieldInput {
  // A direction relative to the map's camera: x to the right of the screen, y away from the camera
  // (up on the stick or the W key). Length 0 to 1; shorter than the dead zone is no movement. It
  // cancels a move target.
  glm::vec2 stick{};
  // Run instead of walk.
  bool run = false;
  // Sprint while running: SprintSpeedFactor times the run speed (an engine improvement).
  bool sprint = false;
  // Click-to-move: a ground point (from picking on the map) to walk to around walls. It replaces
  // the previous one; it stays until reached, until the stick is used or until cancelTarget.
  std::optional<glm::vec3> moveTarget = std::nullopt;
  bool cancelTarget = false;
  // The confirm button was pressed this tick: on a cell of value 80-109 it runs the map's script
  // (tamer.c: checkMapInteraction).
  bool confirm = false;
  // The scoop key was pressed this tick: the poop kit picks up the pile in its longer reach, or
  // empties the bag into a bin there (apps/docs/reference/poop-care.md).
  bool scoop = false;
};

using PlayerId = std::uint8_t;
inline constexpr PlayerId HostPlayerId = 0;
inline constexpr PlayerId GuestPlayerId = 1;
// The most players one field holds: the host and up to three guests.
inline constexpr std::size_t MaxFieldPlayers = 4;

// A character as the minimap and the debug views see it.
struct CharacterState {
  glm::vec3 position{};
  float yaw = 0.0F;
  scene::Motion motion = scene::Motion::Idle;
  // The body's Transform::placements: a driven body whose count changes is placed, not moved.
  std::uint8_t placements = 0;
};

// A body's state for the session and the peers.
[[nodiscard]] CharacterState characterStateOf(const entt::registry& registry, scene::Entity entity);

} // namespace dwe::game::field
