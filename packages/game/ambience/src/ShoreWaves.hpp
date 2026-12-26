#pragma once

#include <AmbienceMoment.hpp>
#include <AmbienceTypes.hpp>
#include <AnimalCalls.hpp>
#include <MapAmbience.hpp>

#include <cstddef>
#include <cstdint>
#include <vector>

namespace dwe::game::ambience {

// The waves a map draws, each with a sound of its size that starts as long before the shore as the
// sound takes to reach the sand. Only a map with a file of its own has them: its picture says
// where they are.
class ShoreWaves {
public:
  ShoreWaves(const AmbienceCatalog& catalog, std::uint64_t seed);

  // A wave whose sound is not loaded yet goes by in silence rather than late.
  void update(const FieldAmbience& map, const AmbienceMoment& moment, const ClipStates& clips,
              std::vector<AmbienceCall>& calls);

private:
  // The size of a wave, as an index of the catalog's.
  [[nodiscard]] std::size_t sizeOf(float strength) const;

  const AmbienceCatalog* catalog_;
  AmbienceDice dice_;
  // The call each size plays next.
  std::vector<std::size_t> next_;
  // Until when, on the waves' clock, they have been asked for: no wave sounds twice.
  double heardUntil_ = 0.0;
};

} // namespace dwe::game::ambience
