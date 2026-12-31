#pragma once

#include <ActingNotes.hpp>

#include <random>
#include <span>
#include <utility>
#include <vector>

#include "acting/Motion.hpp"
#include "acting/Skeleton.hpp"

namespace dwe::animation::acting {

// A note a figure plays, and when it was told: a late one still comes in softly.
struct PlayedNote {
  ActingNote note;
  double told = 0.0;
  // For a Clip of some joints: which nodes it moves.
  std::vector<bool> only;
};

// Where head, back and body want to be: the notes' looks, leans, sinks, shifts and jumps, followed
// with weight, and a small wander so that nothing is ever quite still.
class Wishes {
public:
  Wishes(const Skeleton& skeleton, const ActingBody& body, float height, std::uint32_t hips);

  void follow(Pose& pose, std::span<const PlayedNote> notes, double now, double seconds,
              std::mt19937& random);
  [[nodiscard]] bool inAir() const { return inAir_; }

private:
  using Shares = std::vector<std::pair<std::uint32_t, float>>;
  struct Asked {
    glm::vec3 look{0.0F};
    glm::vec3 lean{0.0F};
    glm::vec3 body{0.0F};
  };
  [[nodiscard]] static Asked ask(std::span<const PlayedNote> notes, double now);
  // How far off the ground a jump has the body, in parts of its height; the crouch is below 0.
  float jump(const ActingNote& note, double now);
  void bend(Pose& pose, const glm::vec3& look, const glm::vec3& lean) const;

  const Skeleton* skeleton_;
  Shares head_;
  Shares spine_;
  float height_;
  std::uint32_t hips_;
  bool inAir_ = false;
  double lived_ = 0.0;
  Follower<glm::vec3> look_;
  Follower<glm::vec3> lean_;
  Follower<glm::vec3> body_;
  std::vector<Wander> wander_{Wander{1.7}, Wander{2.6}, Wander{3.3},
                              Wander{2.9}, Wander{4.1}, Wander{3.7}};
};

} // namespace dwe::animation::acting
