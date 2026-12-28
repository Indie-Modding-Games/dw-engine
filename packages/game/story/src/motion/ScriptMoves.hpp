#pragma once

#include <CoreMath.hpp>

#include <cstdint>
#include <optional>
#include <variant>

// The moves a story order puts in a move slot, ticked once a frame of the original until done
// (script_interp.c: tickScriptedMovement).
namespace dwe::game::story::motion {

// The original's slots: the characters' below the camera's (SCRIPT_MOVEMENT[10]), then the 3D
// objects' (SCRIPT_MOVEMENT[11]) and the sprite objects' (move_object_to adds 0xc).
inline constexpr std::int64_t CameraSlot = 10;
inline constexpr std::int64_t FirstObjectSlot = 11;
inline constexpr std::int64_t FirstSpriteSlot = 12;

struct LookAt {
  std::int64_t target = 0;
  std::optional<glm::vec3> point;
};

struct SetRotation {
  float yaw = 0.0F;
};

struct Walk {
  std::optional<std::int64_t> target;
  glm::vec3 point{};
  std::int64_t clip = 0;
  // The run (any walk animation but the first) rather than the walk.
  bool running = false;
  bool withCamera = false;
  // Whether a frame of the walk went by. On the first the walk's clip has just started, with no
  // momentum (anim.c: startAnimation), so entityCheckCollision steps nowhere and meets nobody.
  bool stepped = false;
  std::int64_t frames = 0;
};

struct MoveTo {
  std::optional<std::int64_t> target;
  glm::vec3 point{};
  std::int64_t frames = 1;
  bool withCamera = false;
  // Whether the target character's place was taken (on the move's first frame).
  bool aimed = false;
};

struct MoveToAxis {
  std::int64_t axis = 0;
  float position = 0.0F;
  std::int64_t frames = 1;
  bool withCamera = false;
};

// A drop, faster every frame, that ends exactly on `floor`.
struct Fall {
  float floor = 0.0F;
  // World units a second, each second.
  float pull = 0.0F;
  float speed = 0.0F;
};

struct MapObjectTurn {
  std::int64_t direction = 0;
};

struct SpriteMove {
  glm::ivec2 target{};
  std::int64_t steps = 0;
  std::optional<glm::ivec2> perFrame;
};

struct CameraPan {
  std::optional<std::int64_t> target;
  glm::vec3 point{};
  std::int64_t frames = 1;
  bool started = false;
};

using Move = std::variant<LookAt, SetRotation, Walk, MoveTo, MoveToAxis, CameraPan, MapObjectTurn,
                          SpriteMove, Fall>;

struct MotionSlot {
  // The character, or the map object of a MapObjectTurn or a SpriteMove.
  std::int64_t character = 0;
  Move move;
  // Where the mover stood on the last frame the camera followed it (PREVIOUS_CAMERA_POS).
  std::optional<glm::vec3> cameraFrom;
};

} // namespace dwe::game::story::motion
