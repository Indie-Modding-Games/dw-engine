#pragma once

#include <AmbienceMoment.hpp>
#include <AmbienceTypes.hpp>
#include <MapAmbience.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace dwe::game::ambience {

// The ambience's own random numbers (splitmix64): never the game's.
class AmbienceDice {
public:
  explicit AmbienceDice(std::uint64_t seed) : state_{seed} {}

  // From 0 to 1, 1 excluded.
  float unit();
  float between(float low, float high) { return low + ((high - low) * unit()); }
  // From 0 to count - 1; count is not 0.
  std::size_t below(std::size_t count);

private:
  std::uint64_t state_;
};

// The animals: one call at a time, from any side, with long silences between them, and those of a
// place from where they are. Each only calls in its hours and its weather, none in a storm, and
// none starts unless the player is just walking the field.
class AnimalCalls {
public:
  AnimalCalls(const AmbienceCatalog& catalog, std::uint64_t seed);

  void enter(const FieldAmbience& map);
  void update(float seconds, const FieldAmbience& map, const AmbienceMoment& moment,
              std::vector<AmbienceCall>& calls);

private:
  void callFromAnywhere(const FieldAmbience& map, const AmbienceMoment& moment,
                        std::vector<AmbienceCall>& calls);
  void callFrom(const HeardPlace& place, const AmbienceMoment& moment,
                std::vector<AmbienceCall>& calls);
  const std::string& nextCall(const AmbienceAnimal& animal);
  float silence(const std::array<float, 2>& seconds) {
    return dice_.between(seconds[0], seconds[1]);
  }

  const AmbienceCatalog* catalog_;
  AmbienceDice dice_;
  float wait_ = 0.0F;
  std::vector<float> placeWaits_;
  std::string last_;
};

// Whether an animal calls at an hour and in a weather; `hours` are its own or its place's.
[[nodiscard]] bool callsNow(const AmbienceAnimal& animal, const AmbienceHours& hours,
                            const AmbienceMoment& moment);

} // namespace dwe::game::ambience
