#include <WaveArrivals.hpp>

#include <map/WaterWaves.hpp>

#include <algorithm>
#include <utility>

namespace dwe::render {

namespace {

// How far a sea's greatest wave runs up the land, in units.
constexpr float GreatestReach = 3.25F;

} // namespace

void WaveArrivals::load(const assets::MapWater& water, std::vector<glm::vec2> shoreline) {
  clear();
  if (hasFronts(water.kind)) {
    water_ = water;
    shoreline_ = std::move(shoreline);
  }
}

void WaveArrivals::clear() {
  shoreline_.clear();
  arrivals_.clear();
}

void WaveArrivals::update(double before, double now, glm::vec2 player) {
  arrivals_.clear();
  if (!shown() || now <= before) {
    return;
  }
  const auto away = [player](glm::vec2 point) { return glm::distance(point, player); };
  const glm::vec2 nearest = std::ranges::min(shoreline_, {}, away);
  for (const WaterFront& front : frontsAt(water_, now)) {
    if (front.due > before && front.due <= now) {
      arrivals_.push_back({.strength = std::min(front.reach / GreatestReach, 1.0F), .at = nearest});
    }
  }
}

} // namespace dwe::render
