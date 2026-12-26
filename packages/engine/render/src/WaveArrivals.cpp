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
  seconds_ = 0.0;
}

void WaveArrivals::update(double before, double now, glm::vec2 player) {
  arrivals_.clear();
  seconds_ = now;
  if (!shown()) {
    return;
  }
  const auto away = [player](glm::vec2 point) { return glm::distance(point, player); };
  nearest_ = std::ranges::min(shoreline_, {}, away);
  arrivals_ = between(before, now);
}

std::vector<WaveArrival> WaveArrivals::between(double after, double until) const {
  std::vector<WaveArrival> due;
  if (!shown() || until <= after) {
    return due;
  }
  for (const WaterFront& front : frontsAt(water_, until)) {
    if (front.due > after && front.due <= until) {
      due.push_back({.strength = std::min(front.reach / GreatestReach, 1.0F), .at = nearest_});
    }
  }
  return due;
}

} // namespace dwe::render
