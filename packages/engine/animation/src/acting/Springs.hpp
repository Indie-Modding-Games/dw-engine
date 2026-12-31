#pragma once

#include <ActingNotes.hpp>

#include <vector>

#include "acting/Skeleton.hpp"

namespace dwe::animation::acting {

// The loose joints of a body: each hangs on a damped spring from where its parent carries it.
class Springs {
public:
  Springs(const Skeleton& skeleton, const ActingBody& body, const Pose& rest);

  // Turns the loose joints of `pose` to where their springs are after these seconds.
  void swing(Pose& pose, double seconds);

private:
  struct Joint {
    double hertz = 0.0;
    double damping = 0.5;
    double push = 0.0;
    double limit = 0.3;
    // Towards the middle of what hangs from it, in its own space.
    glm::dvec3 tip{0.0, 1.0, 0.0};
    glm::dquat bend{1.0, 0.0, 0.0, 0.0};
    glm::dvec3 position{0.0};
    glm::dvec3 speed{0.0};
    glm::dquat rotation{1.0, 0.0, 0.0, 0.0};
    glm::dvec3 spin{0.0};
  };
  void step(const Pose& pose, double part, double seconds);
  void pull(Joint& joint, const glm::dquat& wanted, const glm::dvec3& push, double seconds) const;

  const Skeleton* skeleton_;
  std::vector<Joint> joints_;
  Pose before_;
  bool any_ = false;
  bool moving_ = false;
};

} // namespace dwe::animation::acting
