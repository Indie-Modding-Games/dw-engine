#pragma once

#include <ActingNotes.hpp>

#include <array>
#include <cstdint>
#include <span>
#include <vector>

#include "acting/Motion.hpp"
#include "acting/Skeleton.hpp"

namespace dwe::animation::acting {

// The feet of a body: each stays where it stands. Once the body wants it elsewhere it takes a step,
// and when a clip or a jump lifts it, it lets go and lands softly where the clip has it by then.
class Feet {
public:
  Feet(const Skeleton& skeleton, const ActingBody& body, const Pose& rest, float height,
       std::uint32_t hips);

  // Bends the legs of `pose` so that the feet are where they stand; a leg that is too short pulls
  // the body along. `held` is 0 while the figure lies down, 1 when its feet carry it.
  void stand(Pose& pose, double seconds, bool inAir, float held);

private:
  enum class State : std::uint8_t { Down, Step, Up };
  struct Leg {
    std::array<std::uint32_t, 3> joints{};
    // The middle of the sole, in the foot's own space.
    glm::vec3 sole{0.0F};
    float length = 0.0F;
    State state = State::Down;
    double since = 0.0;
    glm::vec3 stands{0.0F};
    glm::vec3 from{0.0F};
  };
  // Where the pose has the sole, and how far off the ground its lowest point is.
  struct Wish {
    glm::vec3 sole{0.0F};
    float above = 0.0F;
  };
  [[nodiscard]] Wish wishOf(const Leg& leg) const;
  void change(Leg& leg, const Wish& wish, bool inAir);
  glm::vec3 place(Leg& leg, const Wish& wish, bool inAir);
  void reach(Pose& pose, const Leg& leg, const glm::vec3& move) const;

  const Skeleton* skeleton_;
  float height_;
  std::uint32_t hips_;
  float ground_ = 0.0F;
  float stepBeyond_;
  float stepSeconds_;
  float stepLift_;
  double now_ = 0.0;
  double busyUntil_ = 0.0;
  std::vector<Leg> legs_;
  std::vector<JointPlace> places_;
  Follower<glm::vec3> pull_{3.0, 1.0};
};

} // namespace dwe::animation::acting
