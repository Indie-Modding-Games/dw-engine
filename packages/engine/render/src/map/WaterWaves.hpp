#pragma once

#include <CoreMath.hpp>
#include <MapWater.hpp>

#include <cstdint>
#include <vector>

namespace dwe::render {

// One wave of a shore: the same for the same seed and number, whoever asks and whenever.
struct WaterFront {
  // When it is due at the shore line, in the seconds of the map.
  double due = 0.0;
  // How far up the land it runs, in units.
  float reach = 0.0F;
  // 0 to 40: what makes it differ along the shore.
  float seed = 0.0F;
  // Of the water it raises, 0 to 1.
  float height = 0.0F;
};

// Whether waves come in at all: rivers and still water have none.
// A front's reach, seed and height in 8, 10 and 6 bits, whole in a float: map_water.slang reads it.
[[nodiscard]] float packedFront(const WaterFront& front);

[[nodiscard]] bool hasFronts(assets::MapWaterKind kind);
[[nodiscard]] WaterFront frontOf(const assets::MapWater& water, std::int64_t number);
// The waves that are out on the water or have left the land wet at this time, the earliest first.
[[nodiscard]] std::vector<WaterFront> frontsAt(const assets::MapWater& water, double seconds);
// Where the front of a wave is, in units up the land, `seconds` after it was due.
[[nodiscard]] float frontPlace(assets::MapWaterKind kind, const WaterFront& front, float seconds);
// How little a wave matters to water and land from `low` to `high` units up the land: 0 when it is
// there, over 1 when it leaves nothing to see.
[[nodiscard]] float frontDistance(assets::MapWaterKind kind, const WaterFront& front, float seconds,
                                  float low, float high);

// A ring on the water, where a fish or a fly touched it.
struct WaterRing {
  // Which of the places that may have one, 0 to 1, when, and how strong.
  float place = 0.0F;
  double born = 0.0;
  float strength = 0.0F;
};
inline constexpr float RingSeconds = 3.6F;
[[nodiscard]] std::vector<WaterRing> ringsAt(const assets::MapWater& water, double seconds);

} // namespace dwe::render
