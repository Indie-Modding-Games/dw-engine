#include "acting/Springs.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace dwe::animation::acting {

namespace {

constexpr double StepsPerSecond = 240.0;
// A jolt never pushes a joint harder than this.
constexpr double MostPush = 60.0;

glm::dvec3 turnVector(glm::dquat turn) {
  turn = turn.w < 0.0 ? -turn : turn;
  const glm::dvec3 axis{turn.x, turn.y, turn.z};
  const double sine = glm::length(axis);
  return sine < 1e-9 ? axis * 2.0 : axis * (2.0 * std::atan2(sine, turn.w) / sine);
}

glm::dquat turnBy(const glm::dvec3& vector) {
  const double angle = glm::length(vector);
  return angle < 1e-12 ? glm::dquat{1.0, 0.0, 0.0, 0.0} : glm::angleAxis(angle, vector / angle);
}

glm::dvec3 atMost(const glm::dvec3& vector, double most) {
  const double length = glm::length(vector);
  return length > most ? vector * (most / length) : vector;
}

// The middle of the skin a joint carries, from the joint.
glm::dvec3 tipOf(const Skeleton& skeleton, const std::vector<JointPlace>& places,
                 std::uint32_t node) {
  glm::dvec3 sum{0.0};
  double count = 0.0;
  const std::vector<bool> under = skeleton.under(node);
  for (std::uint32_t each = 0; each < under.size(); ++each) {
    if (!under[each]) {
      continue;
    }
    for (const glm::vec3 point : skeleton.skin(each).points) {
      sum += glm::dvec3{places[each].position + (places[each].rotation * point)};
      count += 1.0;
    }
  }
  return count > 0.0 ? glm::inverse(glm::dquat{places[node].rotation}) *
                           ((sum / count) - glm::dvec3{places[node].position})
                     : glm::dvec3{0.0};
}

} // namespace

Springs::Springs(const Skeleton& skeleton, const ActingBody& body, const Pose& rest)
    : skeleton_(&skeleton), joints_(skeleton.size()), before_(rest) {
  std::vector<JointPlace> places(skeleton.size());
  skeleton.place(rest, places);
  for (std::size_t node = 0; node < joints_.size(); ++node) {
    joints_[node].position = places[node].position;
    joints_[node].rotation = places[node].rotation;
  }
  for (const LooseJoint& loose : body.loose) {
    const auto node = skeleton.bone(loose.joint);
    if (!node) {
      continue;
    }
    any_ = true;
    Joint& joint = joints_[*node];
    joint.hertz = loose.hertz;
    joint.damping = loose.damping;
    joint.push = loose.push;
    joint.limit = glm::radians(static_cast<double>(loose.limitDegrees));
    joint.tip = tipOf(skeleton, places, *node);
    joint.bend = turnBy(glm::radians(glm::dvec3{loose.bend}));
    joint.rotation = joint.rotation * joint.bend;
  }
}

void Springs::swing(Pose& pose, double seconds) {
  if (!any_ || seconds <= 0.0) {
    before_ = pose;
    return;
  }
  const int steps = std::max(1, static_cast<int>(std::ceil(seconds * StepsPerSecond)));
  for (int i = 1; i <= steps; ++i) {
    step(pose, static_cast<double>(i) / steps, seconds / steps);
    moving_ = true;
  }
  before_ = pose;
  for (std::uint32_t node = 0; node < joints_.size(); ++node) {
    if (joints_[node].hertz > 0.0) {
      const auto parent = skeleton_->parent(node);
      const glm::dquat up = parent ? joints_[*parent].rotation : glm::dquat{1.0, 0.0, 0.0, 0.0};
      pose[node].rotation = glm::quat{glm::normalize(glm::inverse(up) * joints_[node].rotation)};
    }
  }
}

void Springs::step(const Pose& pose, double part, double seconds) {
  for (const std::uint32_t node : skeleton_->order()) {
    Joint& joint = joints_[node];
    const glm::dquat own =
        glm::slerp(glm::dquat{before_[node].rotation}, glm::dquat{pose[node].rotation}, part);
    const glm::dvec3 offset =
        glm::mix(glm::dvec3{before_[node].translation}, glm::dvec3{pose[node].translation}, part);
    const auto parent = skeleton_->parent(node);
    const glm::dquat wanted =
        glm::normalize((parent ? joints_[*parent].rotation * own : own) * joint.bend);
    const glm::dvec3 position =
        parent ? joints_[*parent].position + (joints_[*parent].rotation * offset) : offset;
    if (joint.hertz <= 0.0) {
      joint.rotation = wanted;
    } else {
      const glm::dvec3 speed = moving_ ? (position - joint.position) / seconds : glm::dvec3{0.0};
      const glm::dvec3 gain = (speed - joint.speed) / seconds;
      joint.speed = speed;
      const glm::dvec3 arm = joint.rotation * joint.tip;
      const double length = glm::length(arm) + 1e-6;
      pull(joint, wanted, glm::cross(arm / length, gain) * (-joint.push / length), seconds);
    }
    joint.position = position;
  }
}

void Springs::pull(Joint& joint, const glm::dquat& wanted, const glm::dvec3& push,
                   double seconds) const {
  const double rate = 2.0 * std::numbers::pi * joint.hertz;
  const glm::dvec3 away = turnVector(wanted * glm::inverse(joint.rotation));
  joint.spin += ((away * (rate * rate)) - (joint.spin * (2.0 * joint.damping * rate)) +
                 atMost(push, MostPush)) *
                seconds;
  joint.rotation = glm::normalize(turnBy(joint.spin * seconds) * joint.rotation);
  const glm::dvec3 over = turnVector(joint.rotation * glm::inverse(wanted));
  const double angle = glm::length(over);
  if (angle > joint.limit) {
    joint.rotation =
        turnBy(over * ((joint.limit + ((angle - joint.limit) * 0.25)) / angle)) * wanted;
    joint.spin *= 0.8;
  }
}

} // namespace dwe::animation::acting
