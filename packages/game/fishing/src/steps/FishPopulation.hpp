#pragma once

#include <CoreMath.hpp>
#include <FishingRules.hpp>
#include <FishingScene.hpp>
#include <FishingTypes.hpp>

#include <cstddef>
#include <cstdint>
#include <optional>

#include "steps/FishingFrame.hpp"

namespace dwe::game::fishing {

// The water of a frame (FISH_tickFishingWorld): the ripples and the marks, the fish that come and
// go (FISH_tickFishPopulation), how they swim and watch for the bait (FISH_tickFish), the sea
// serpent's path (FISH_tickSeadramon) and the bite roll.
class FishPopulation {
public:
  FishPopulation(FishingScene& scene, FishingFrame& frame)
      : scene_{scene}, pond_{scene.pond}, frame_{frame} {}

  // The ripples, the marks and the free fish; the hooked one is HookedFishFight's.
  void tick();
  // FISH_randomPointInSpot: a point on the water inside a kind's spot.
  [[nodiscard]] std::optional<glm::vec3> randomPointInSpot(std::int32_t kind);
  // FISH_spawnRipple: a ripple (and the scare it carries) at a spread around a point.
  void spawnRipple(std::int32_t kind, glm::vec3 position, float scareRadius, std::int32_t spread,
                   std::int32_t scale);
  // The fish near the bobber that bites this frame, with a mark over each that rolled.
  [[nodiscard]] std::optional<std::size_t> findFishToBite();

private:
  void tickPopulation();
  void tickFish(Fish& fish);
  void watchForBait(Fish& fish, const FishKind& info);
  void tickSeaSerpent(Fish& fish);
  void spawnFish(std::int32_t kind);
  void spawnSeaSerpent();

  FishingScene& scene_;
  PondState& pond_;
  FishingFrame& frame_;
};

} // namespace dwe::game::fishing
