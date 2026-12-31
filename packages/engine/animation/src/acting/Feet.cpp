#include "acting/Feet.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <numbers>

namespace dwe::animation::acting {

namespace {

// Parts of the height: a foot this far off the ground is lifted.
constexpr float Lifted = 0.035F;
constexpr double LetGoSeconds = 0.16;
constexpr double ShortestLift = 0.08;
// A leg never stretches fully.
constexpr float Reach = 0.985F;
constexpr int ReachRounds = 8;

glm::vec3 onGround(glm::vec3 point) {
  return {point.x, 0.0F, point.z};
}

glm::quat turnBy(const glm::vec3& vector) {
  const float angle = glm::length(vector);
  return angle < 1e-7F ? glm::quat{1.0F, 0.0F, 0.0F, 0.0F} : glm::angleAxis(angle, vector / angle);
}

} // namespace

Feet::Feet(const Skeleton& skeleton, const ActingBody& body, const Pose& rest, float height,
           std::uint32_t hips)
    : skeleton_(&skeleton), height_(height), hips_(hips), stepBeyond_(body.stepBeyond * height),
      stepSeconds_(body.stepSeconds), stepLift_(body.stepLift * height), places_(skeleton.size()) {
  skeleton.place(rest, places_);
  ground_ = skeleton.box(places_).first.y;
  for (const auto& numbers : body.legs) {
    Leg leg;
    bool whole = true;
    for (std::size_t i = 0; i < numbers.size(); ++i) {
      const auto node = skeleton.bone(numbers[i]);
      whole = whole && node.has_value();
      leg.joints[i] = node.value_or(0);
    }
    const auto& skin = skeleton.skin(leg.joints.back()).points;
    if (!whole || skin.empty()) {
      continue;
    }
    const JointPlace& foot = places_[leg.joints.back()];
    float low = std::numeric_limits<float>::max();
    for (const glm::vec3 point : skin) {
      low = std::min(low, (foot.position + (foot.rotation * point)).y);
    }
    glm::vec3 sum{0.0F};
    float count = 0.0F;
    for (const glm::vec3 point : skin) {
      const glm::vec3 at = foot.position + (foot.rotation * point);
      if (at.y < low + (0.05F * height)) {
        sum += at;
        count += 1.0F;
      }
    }
    const glm::vec3 sole{sum.x / count, low, sum.z / count};
    leg.sole = glm::inverse(foot.rotation) * (sole - foot.position);
    leg.stands = onGround(sole);
    leg.length =
        Reach * (glm::distance(places_[leg.joints[0]].position, places_[leg.joints[1]].position) +
                 glm::distance(places_[leg.joints[1]].position, foot.position));
    legs_.push_back(leg);
  }
}

Feet::Wish Feet::wishOf(const Leg& leg) const {
  const JointPlace& foot = places_[leg.joints.back()];
  float low = std::numeric_limits<float>::max();
  for (const glm::vec3 point : skeleton_->skin(leg.joints.back()).points) {
    low = std::min(low, (foot.position + (foot.rotation * point)).y);
  }
  return {.sole = foot.position + (foot.rotation * leg.sole), .above = low - ground_};
}

void Feet::change(Leg& leg, const Wish& wish, bool inAir) {
  if (leg.state != State::Down) {
    return;
  }
  const float away = glm::distance(onGround(wish.sole), leg.stands);
  if (inAir || wish.above > Lifted * height_) {
    leg.state = State::Up;
    leg.since = now_;
    leg.from = leg.stands - onGround(wish.sole);
  } else if (away > stepBeyond_ && (now_ > busyUntil_ || away > 2.2F * stepBeyond_)) {
    leg.state = State::Step;
    leg.since = now_;
    leg.from = leg.stands;
    busyUntil_ = now_ + (static_cast<double>(stepSeconds_) * 0.75);
  }
}

// How far the sole has to move from where the pose has it.
glm::vec3 Feet::place(Leg& leg, const Wish& wish, bool inAir) {
  change(leg, wish, inAir);
  const double since = now_ - leg.since;
  const glm::vec3 wanted = onGround(wish.sole);
  const float above = std::max(wish.above, 0.0F);
  glm::vec3 goal = leg.stands;
  if (leg.state == State::Step) {
    const double part = since / static_cast<double>(stepSeconds_);
    goal = glm::mix(leg.from, wanted, ease(part));
    const double arc = std::sin(std::numbers::pi * std::min(1.0, part));
    goal.y = stepLift_ * static_cast<float>(std::pow(std::max(arc, 0.0), 1.3));
    if (part >= 1.0) {
      leg.state = State::Down;
      leg.stands = wanted;
    }
  } else if (leg.state == State::Up) {
    goal = wanted + (leg.from * (1.0F - ease(since / LetGoSeconds)));
    if (above < Lifted * 0.5F * height_ && !inAir && since > ShortestLift) {
      leg.state = State::Down;
      leg.stands = goal;
    }
    goal.y = above;
  }
  return {goal.x - wish.sole.x, goal.y - wish.above, goal.z - wish.sole.z};
}

void Feet::stand(Pose& pose, double seconds, bool inAir, float held) {
  now_ += seconds;
  skeleton_->place(pose, places_);
  std::vector<glm::vec3> moves;
  glm::vec3 pull{0.0F};
  for (Leg& leg : legs_) {
    const bool down = leg.state == State::Down;
    const glm::vec3 move = place(leg, wishOf(leg), inAir) * held;
    moves.push_back(move);
    const glm::vec3 whole =
        places_[leg.joints.back()].position + move - places_[leg.joints.front()].position;
    const float length = glm::length(whole);
    if (down && length > leg.length) {
      const glm::vec3 over = whole * ((length - leg.length) / length);
      for (int axis = 0; axis < 3; ++axis) {
        pull[axis] = std::abs(over[axis]) > std::abs(pull[axis]) ? over[axis] : pull[axis];
      }
    }
  }
  const glm::vec3 pulled = pull_.follow(pull, seconds);
  pose[hips_].translation += pulled;
  for (std::size_t i = 0; i < legs_.size(); ++i) {
    const glm::vec3 move = moves[i] - pulled;
    if (glm::length(move) > 0.002F * height_) {
      reach(pose, legs_[i], move);
    }
  }
}

// Moves the foot with small turns of the joints above it; it keeps its own direction.
void Feet::reach(Pose& pose, const Leg& leg, const glm::vec3& move) const {
  std::array<glm::vec3, 3> at{};
  std::array<glm::quat, 3> turn{};
  for (std::size_t i = 0; i < 3; ++i) {
    at[i] = places_[leg.joints[i]].position;
    turn[i] = places_[leg.joints[i]].rotation;
  }
  const glm::vec3 goal = at[2] + move;
  const float ease = 0.001F * height_ * height_;
  for (int round = 0; round < ReachRounds; ++round) {
    const glm::vec3 left = goal - at[2];
    if (glm::length(left) < 0.0008F * height_) {
      break;
    }
    const std::array<glm::vec3, 2> arms{at[2] - at[0], at[2] - at[1]};
    glm::mat3 sum{ease};
    for (const glm::vec3& arm : arms) {
      sum += (glm::mat3{1.0F} * glm::dot(arm, arm)) - glm::outerProduct(arm, arm);
    }
    const glm::vec3 push = glm::inverse(sum) * left;
    std::array<glm::vec3, 2> turns{glm::cross(arms[0], push), glm::cross(arms[1], push)};
    const float most = std::max(glm::length(turns[0]), glm::length(turns[1]));
    const float scale = std::min(1.0F, 0.5F / std::max(most, 1e-9F));
    const glm::quat hip = turnBy(turns[0] * scale);
    const glm::quat knee = turnBy(turns[1] * scale);
    turn[0] = hip * turn[0];
    turn[1] = knee * hip * turn[1];
    at[1] = at[0] + (hip * (at[1] - at[0]));
    at[2] = at[1] + (knee * (hip * arms[1]));
  }
  const auto parent = skeleton_->parent(leg.joints[0]);
  glm::quat up = parent ? places_[*parent].rotation : glm::quat{1.0F, 0.0F, 0.0F, 0.0F};
  turn[2] = places_[leg.joints[2]].rotation;
  for (std::size_t i = 0; i < 3; ++i) {
    pose[leg.joints[i]].rotation = glm::normalize(glm::inverse(up) * turn[i]);
    up = turn[i];
  }
}

} // namespace dwe::animation::acting
