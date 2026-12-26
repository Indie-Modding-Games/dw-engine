#pragma once

#include <AmbienceMoment.hpp>
#include <AmbienceTypes.hpp>
#include <MapAmbience.hpp>

#include <cstdint>
#include <string>
#include <vector>

namespace dwe::game::ambience {

// The loops of the map's bed. Each sound's share follows the hour and the rain, and moves to a new
// map's in the map's fade: a bed two maps have in common never stops between them. The gain is the
// share's square root, so two beds that cross keep the loudness.
class BedMix {
public:
  explicit BedMix(const AmbienceCatalog& catalog) : catalog_{&catalog} {}

  void update(float seconds, const FieldAmbience& map, const HourShares& hours,
              const AmbienceMoment& moment, const ClipStates& clips);
  void silence() { beds_.clear(); }

  // Adds the loops playing or waited for.
  void addLoops(std::vector<AmbienceLoop>& loops, float wind) const;

private:
  struct Bed {
    std::string name;
    float share = 0.0F;
    float target = 0.0F;
    std::uint32_t id = 0;
  };

  void want(const std::string& name, float share);

  const AmbienceCatalog* catalog_;
  std::vector<Bed> beds_;
  std::uint32_t nextId_ = 0;
};

} // namespace dwe::game::ambience
