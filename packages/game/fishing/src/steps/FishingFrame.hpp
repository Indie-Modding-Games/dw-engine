#pragma once

#include <CoreMath.hpp>
#include <FishingScene.hpp>
#include <FishingTypes.hpp>
#include <RulesetRandom.hpp>

#include <cstdint>
#include <optional>

namespace dwe::game::fishing {

// One tick of the fishing: the setup, the player's input, the view and the dice of the frame, and
// what the frame tells the caller (its events, the player's turn and rotation).
struct FishingFrame {
  const FishingSetup& setup;
  const FishingInput& input;
  const FishingView& view;
  ruleset::Random& random;
  FishingOutput out;

  // customRandom(min, max), both ends included.
  std::int32_t roll(std::int32_t min, std::int32_t max);
  void emit(FishingEventKind kind, std::int32_t value = 0);
  void emitAt(FishingEventKind kind, std::int32_t value, glm::vec3 position);
  void sound(std::int32_t sound);
  void animate(std::int32_t animation);
  // FISH_showTextBox: the view turns to `at` (the bobber) while the message shows.
  void message(FishingMessage message, glm::vec3 at);

  // Screen tests on the water's plane.
  [[nodiscard]] std::optional<glm::vec2> visibleScreen(glm::vec3 world) const;
  [[nodiscard]] bool onWater(glm::vec3 world) const;
  [[nodiscard]] bool isWaterOnScreen(glm::vec2 screen) const;
  // FISH_isWithinCastRange: within the map's cast range (plus `extra`) of the player on the ground.
  [[nodiscard]] bool withinCastRange(glm::vec3 position, std::int32_t extra) const;
};

} // namespace dwe::game::fishing
