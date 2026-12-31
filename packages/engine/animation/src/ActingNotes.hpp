#pragma once

#include <CoreMath.hpp>

#include <array>
#include <cstdint>
#include <limits>
#include <vector>

namespace dwe::animation {

enum class ActingKind : std::uint8_t {
  Clip,
  // The head turns: nod, turn and tilt in degrees.
  Look,
  // The back bends: the same three.
  Lean,
  // The body goes down, by a part of its height (x).
  Sink,
  // Sideways (x) and forward (z), by parts of its height.
  Shift,
  // A jump, its height a part of the body's (x), with a crouch before and a soft landing.
  Hop,
  // The feet are not held: it sits or lies.
  Lie,
  // The eyelids: half closed, or closed from an amount (x) of 1.
  Eyes,
};

inline constexpr double EndlessNote = std::numeric_limits<double>::infinity();

// How a Clip note plays its clip.
struct ActingClip {
  std::uint32_t id = 0;
  float from = 0.0F;
  // The clip's second it stops at; negative: its end.
  float to = -1.0F;
  float speed = 1.0F;
  float weight = 1.0F;
  float fadeIn = 0.22F;
  float fadeOut = 0.4F;
  // How much of the clip's own travel is kept, per axis.
  glm::vec3 travel{0.3F, 1.0F, 0.3F};
  // Only these joints and what hangs from them; empty: the whole body.
  std::vector<std::uint32_t> joints{};
};

// One thing a figure does for a while; many overlap.
struct ActingNote {
  ActingKind kind = ActingKind::Look;
  // On the figure's own clock (FigureActing::now).
  double at = 0.0;
  // 0 for a clip: as long as the clip.
  double seconds = 1.0;
  glm::vec3 amount{0.0F};
  ActingClip clip{};
  // A gesture of rest: FigureActing::settle ends it when something real happens.
  bool idle = false;
};

struct ActingJoint {
  std::uint32_t joint = 0;
  float share = 1.0F;
};

// A joint on a damped spring that trails the body: a tail, an ear, a wing.
struct LooseJoint {
  std::uint32_t joint = 0;
  float hertz = 3.0F;
  float damping = 0.5F;
  float push = 0.3F;
  float limitDegrees = 15.0F;
  // Turned this much from what the clips say, in degrees round its own axes.
  glm::vec3 bend{0.0F};
};

// What the acting needs to know of a body. Joints are the numbers of the model's bone_NN nodes.
struct ActingBody {
  std::uint32_t idleClip = 0;
  float idleSpeed = 0.5F;
  // How fast head and back follow a wish, in turns a second.
  float quickness = 1.5F;
  std::vector<ActingJoint> head;
  std::vector<ActingJoint> spine;
  // Hip, knee and foot of each leg.
  std::vector<std::array<std::uint32_t, 3>> legs;
  // A foot steps once the body wants it this far, in parts of the height.
  float stepBeyond = 0.1F;
  float stepSeconds = 0.24F;
  float stepLift = 0.055F;
  std::vector<LooseJoint> loose;
};

} // namespace dwe::animation
