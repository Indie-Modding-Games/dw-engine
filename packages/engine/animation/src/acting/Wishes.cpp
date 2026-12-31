#include "acting/Wishes.hpp"

#include <cmath>
#include <numbers>

namespace dwe::animation::acting {

namespace {

// Of a jump: its pull down in heights a second squared, the crouch and what it dips.
constexpr double Gravity = 23.4;
constexpr double CrouchSeconds = 0.2;
constexpr double Dip = 0.07;

std::vector<std::pair<std::uint32_t, float>> sharesOf(const Skeleton& skeleton,
                                                      const std::vector<ActingJoint>& joints) {
  std::vector<std::pair<std::uint32_t, float>> shares;
  for (const ActingJoint& joint : joints) {
    if (const auto node = skeleton.bone(joint.joint)) {
      shares.emplace_back(*node, joint.share);
    }
  }
  return shares;
}

glm::quat turned(const glm::vec3& degrees) {
  const glm::vec3 angle = glm::radians(degrees);
  return glm::angleAxis(angle.y, glm::vec3{0.0F, 1.0F, 0.0F}) *
         glm::angleAxis(angle.x, glm::vec3{1.0F, 0.0F, 0.0F}) *
         glm::angleAxis(angle.z, glm::vec3{0.0F, 0.0F, 1.0F});
}

} // namespace

Wishes::Wishes(const Skeleton& skeleton, const ActingBody& body, float height, std::uint32_t hips)
    : skeleton_(&skeleton), head_(sharesOf(skeleton, body.head)),
      spine_(sharesOf(skeleton, body.spine)), height_(height), hips_(hips),
      look_(body.quickness * 1.3, 0.85), lean_(body.quickness, 0.8), body_(body.quickness, 0.8) {}

Wishes::Asked Wishes::ask(std::span<const PlayedNote> notes, double now) {
  Asked asked;
  for (const PlayedNote& played : notes) {
    const ActingNote& note = played.note;
    if (now < note.at || now >= note.at + note.seconds) {
      continue;
    }
    if (note.kind == ActingKind::Look) {
      asked.look = note.amount;
    } else if (note.kind == ActingKind::Lean) {
      asked.lean += note.amount;
    } else if (note.kind == ActingKind::Sink) {
      asked.body.y += note.amount.x;
    } else if (note.kind == ActingKind::Shift) {
      asked.body += glm::vec3{note.amount.x, 0.0F, note.amount.z};
    }
  }
  return asked;
}

float Wishes::jump(const ActingNote& note, double now) {
  const double high = std::max(static_cast<double>(note.amount.x), 0.001);
  const double flight = 2.0 * std::sqrt(2.0 * high / Gravity);
  const double since = now - note.at;
  if (since <= -CrouchSeconds) {
    return 0.0F;
  }
  if (since <= 0.0) {
    const double part = std::pow((since + CrouchSeconds) / CrouchSeconds, 0.8);
    return static_cast<float>(-Dip * std::pow(std::sin(part * std::numbers::pi), 1.2));
  }
  if (since < flight) {
    inAir_ = true;
    const double fromTop = since - (flight / 2.0);
    return static_cast<float>(high - (0.5 * Gravity * fromTop * fromTop));
  }
  const double landed = since - flight;
  const double force = std::min(1.6, std::sqrt(2.0 * Gravity * high) / 6.0);
  return static_cast<float>(-Dip * 1.5 * force * std::exp(-landed / 0.13) *
                            std::sin(std::min(landed * 11.0, 50.0)));
}

void Wishes::follow(Pose& pose, std::span<const PlayedNote> notes, double now, double seconds,
                    std::mt19937& random) {
  const Asked asked = ask(notes, now);
  look_.follow(asked.look, seconds);
  lean_.follow(asked.lean, seconds);
  glm::vec3 body = body_.follow(asked.body, seconds);
  inAir_ = false;
  for (const PlayedNote& played : notes) {
    if (played.note.kind == ActingKind::Hop) {
      body.y += jump(played.note, now);
    }
  }
  pose[hips_].translation += body * height_;
  lived_ += seconds;
  std::array<float, 6> drift{};
  for (std::size_t i = 0; i < drift.size(); ++i) {
    drift[i] = wander_[i].next(seconds, random) * ease(lived_ / 1.2);
  }
  bend(pose, look_.value() + glm::vec3{drift[0] * 2.2F, drift[1] * 4.0F, drift[2] * 1.5F},
       lean_.value() + glm::vec3{drift[3] * 0.9F, drift[4] * 1.3F, drift[5] * 1.1F});
}

// The turns are counted in model space, over what the pose already does.
void Wishes::bend(Pose& pose, const glm::vec3& look, const glm::vec3& lean) const {
  std::vector<glm::vec3> degrees(pose.size(), glm::vec3{0.0F});
  for (const auto& [node, share] : spine_) {
    degrees[node] += lean * share;
  }
  for (const auto& [node, share] : head_) {
    degrees[node] += look * share;
  }
  std::vector<glm::quat> world(pose.size(), glm::quat{1.0F, 0.0F, 0.0F, 0.0F});
  for (const std::uint32_t node : skeleton_->order()) {
    const auto parent = skeleton_->parent(node);
    const glm::quat up = parent ? world[*parent] : glm::quat{1.0F, 0.0F, 0.0F, 0.0F};
    world[node] = up * pose[node].rotation;
    if (degrees[node] != glm::vec3{0.0F}) {
      world[node] = turned(degrees[node]) * world[node];
      pose[node].rotation = glm::normalize(glm::inverse(up) * world[node]);
    }
  }
}

} // namespace dwe::animation::acting
