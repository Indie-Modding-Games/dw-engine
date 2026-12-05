#pragma once

#include <FieldItemsAdapter.hpp>
#include <StoryPorts.hpp>

#include <cstdint>
#include <optional>

namespace dwe::app {

class FieldFeature;

// The scoop's crouch: the player held on the ruleset's pickup clip for PoseSeconds, with its sound.
class CarePose {
public:
  explicit CarePose(game::story::SoundPort* sound) : sound_(sound) {}

  void setPickup(std::optional<std::uint32_t> clip, std::optional<session::SoundCue> sound) {
    pickupClip_ = clip;
    pickupSound_ = sound;
  }
  void start(FieldFeature& scene);
  // Counts the crouch down and ends it once it runs out; false when there was none.
  bool tick(FieldFeature& scene, double seconds);
  void playSound() const;

private:
  void end(FieldFeature& scene);

  game::story::SoundPort* sound_;
  std::optional<std::uint32_t> pickupClip_;
  std::optional<session::SoundCue> pickupSound_;
  double seconds_ = 0.0;
};

} // namespace dwe::app
