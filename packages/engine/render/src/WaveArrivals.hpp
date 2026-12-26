#pragma once

#include <CoreMath.hpp>
#include <MapWater.hpp>

#include <span>
#include <vector>

namespace dwe::render {

// A wave that has just reached the shore line.
struct WaveArrival {
  // How far up the land it runs, 1 for the greatest of a sea; a lake's are under a fifth.
  float strength = 0.0F;
  // The background pixel of the shore line nearest to the player.
  glm::vec2 at{0.0F};
};

// The waves of the shown map as they arrive, for what goes with them (their sound): the same waves,
// at the same time, as those that are drawn.
class WaveArrivals {
public:
  // `shoreline` is background pixels on the shore line.
  void load(const assets::MapWater& water, std::vector<glm::vec2> shoreline);
  void clear();
  // Takes the waves due after `before` and until `now`, in the map's seconds.
  void update(double before, double now, glm::vec2 player);

  // The map's seconds at the last update, and the waves due after one time and until another: a
  // sound that takes a while to reach the sand starts before its wave does.
  [[nodiscard]] double seconds() const { return seconds_; }
  [[nodiscard]] std::vector<WaveArrival> between(double after, double until) const;

  // Whether waves come in here at all.
  [[nodiscard]] bool shown() const { return !shoreline_.empty(); }
  // Those of the last frame, empty while the game is paused.
  [[nodiscard]] std::span<const WaveArrival> arrivals() const { return arrivals_; }

private:
  assets::MapWater water_;
  std::vector<glm::vec2> shoreline_;
  std::vector<WaveArrival> arrivals_;
  double seconds_ = 0.0;
  glm::vec2 nearest_{0.0F};
};

} // namespace dwe::render
