#pragma once

#include <PartnerFollow.hpp>
#include <SceneComponents.hpp>

#include <optional>
#include <utility>

namespace dwe::game::field {

// The partner following the player in the original's integers, and what it last gave the
// partner's transform: the pose, and the clip and speed for the ticks between frames.
class FollowBody {
public:
  explicit FollowBody(PartnerFollow follow) : follow_(std::move(follow)) {}

  // The follow takes the partner where its transform is when something else moved it.
  void sync(const scene::Transform& transform);
  // The transform takes the follow's position and rotation after its frame.
  void show(scene::Transform& transform);
  [[nodiscard]] auto& follow(this auto& self) { return self.follow_; }
  [[nodiscard]] auto& intent(this auto& self) { return self.intent_; }

private:
  PartnerFollow follow_;
  std::optional<scene::Pose> pose_;
  scene::AnimationIntent intent_;
};

} // namespace dwe::game::field
