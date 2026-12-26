#include <map/WaterWaves.hpp>

#include <algorithm>
#include <cmath>

namespace dwe::render {

namespace {

// The numbers of a shore's waves, as the shader draws them (map_water.slang).
struct Shore {
  double period;
  float reachLeast;
  float reachMore;
  // Seconds up the land, at no reach and for each unit of it.
  float up;
  float upPerUnit;
  // Units a second out on the water, and how soon the wave takes the speed it breaks with.
  float speed;
  float brake;
  // Seconds a wave is seen coming, and leaves the land wet.
  float before;
  float after;
  // How far ahead of its front and behind it a wave is seen, and by how many seconds its line runs
  // before or after its time along the shore.
  float ahead;
  float behind;
  float uneven;
  // How much farther than its reach the most ragged part of its edge goes, for each unit of it.
  float ragged;
};
constexpr Shore SeaShore{.period = 4.6,
                         .reachLeast = 1.35F,
                         .reachMore = 1.9F,
                         .up = 0.95F,
                         .upPerUnit = 0.42F,
                         .speed = 1.15F,
                         .brake = 1.1F,
                         .before = 8.0F,
                         .after = 20.0F,
                         .ahead = 1.2F,
                         .behind = 4.0F,
                         .uneven = 2.4F,
                         .ragged = 0.83F};
constexpr Shore LakeShore{.period = 2.6,
                          .reachLeast = 0.20F,
                          .reachMore = 0.34F,
                          .up = 0.55F,
                          .upPerUnit = 0.7F,
                          .speed = 0.46F,
                          .brake = 1.6F,
                          .before = 5.0F,
                          .after = 12.0F,
                          .ahead = 0.5F,
                          .behind = 1.2F,
                          .uneven = 1.8F,
                          .ragged = 1.1F};
// How far a wave may be from its turn, in periods.
constexpr double Uneven = 0.16;
constexpr double RingPeriod = 2.4;

const Shore& shoreOf(assets::MapWaterKind kind) {
  return kind == assets::MapWaterKind::Sea ? SeaShore : LakeShore;
}

// 0 to 1, the same for the same three numbers.
float chance(std::uint32_t seed, std::int64_t number, std::uint32_t which) {
  std::uint64_t mixed = (std::uint64_t{seed} << 32U) ^ (std::uint64_t{which} << 56U) ^
                        static_cast<std::uint64_t>(number);
  mixed = (mixed ^ (mixed >> 30U)) * 0xBF58476D1CE4E5B9ULL;
  mixed = (mixed ^ (mixed >> 27U)) * 0x94D049BB133111EBULL;
  mixed ^= mixed >> 31U;
  return static_cast<float>(mixed >> 40U) / static_cast<float>(1U << 24U);
}

} // namespace

float packedFront(const WaterFront& front) {
  const auto part = [](float value, float most, std::uint32_t steps) {
    return static_cast<std::uint32_t>(
        std::lround(std::clamp(value / most, 0.0F, 1.0F) * static_cast<float>(steps)));
  };
  return static_cast<float>((part(front.reach, 4.0F, 255) << 16U) |
                            (part(front.seed, 40.0F, 1023) << 6U) | part(front.height, 1.0F, 63));
}

bool hasFronts(assets::MapWaterKind kind) {
  return kind == assets::MapWaterKind::Sea || kind == assets::MapWaterKind::Lake;
}

WaterFront frontOf(const assets::MapWater& water, std::int64_t number) {
  const Shore& shore = shoreOf(water.kind);
  const float big = chance(water.seed, number, 0);
  const double late = (static_cast<double>(chance(water.seed, number, 1)) * 2.0) - 1.0;
  return {.due = (static_cast<double>(number) + (late * Uneven)) * shore.period,
          .reach = shore.reachLeast + (shore.reachMore * std::pow(big, 1.25F)),
          .seed = 1.0F + (chance(water.seed, number, 2) * 39.0F),
          .height = 0.55F + (0.45F * big)};
}

std::vector<WaterFront> frontsAt(const assets::MapWater& water, double seconds) {
  if (!hasFronts(water.kind)) {
    return {};
  }
  const Shore& shore = shoreOf(water.kind);
  const auto first = static_cast<std::int64_t>(std::floor((seconds - shore.after) / shore.period));
  const auto last = static_cast<std::int64_t>(std::ceil((seconds + shore.before) / shore.period));
  std::vector<WaterFront> fronts;
  for (std::int64_t number = first; number <= last; ++number) {
    fronts.push_back(frontOf(water, number));
  }
  return fronts;
}

float frontPlace(assets::MapWaterKind kind, const WaterFront& front, float seconds) {
  const Shore& shore = shoreOf(kind);
  const float up = shore.up + (shore.upPerUnit * front.reach);
  if (seconds < 0.0F) {
    const float faster = (2.0F * front.reach / up) - shore.speed;
    return (seconds * shore.speed) +
           (faster * (std::exp(seconds * shore.brake) - 1.0F) / shore.brake);
  }
  const float left = 1.0F - std::min(seconds / up, 1.0F);
  return front.reach * (1.0F - (left * left));
}

float frontDistance(assets::MapWaterKind kind, const WaterFront& front, float seconds, float low,
                    float high) {
  const Shore& shore = shoreOf(kind);
  const float place = frontPlace(kind, front, seconds + shore.uneven);
  const float farthest = place + (std::max(place, 0.0F) * shore.ragged);
  const float nearest = frontPlace(kind, front, seconds - shore.uneven);
  const float out = std::max(low - farthest, 0.0F) / shore.ahead;
  if (seconds < 0.0F) {
    return std::max(out, (nearest - high) / shore.behind);
  }
  // What it leaves is on the land and by the shore, less and less of it.
  return std::max(out, std::max(std::min(nearest, 0.0F) - high, 0.0F) / shore.behind) +
         (seconds / shore.after);
}

std::vector<WaterRing> ringsAt(const assets::MapWater& water, double seconds) {
  std::vector<WaterRing> rings;
  const auto last = static_cast<std::int64_t>(std::floor(seconds / RingPeriod));
  for (std::int64_t number = last - 2; number <= last; ++number) {
    const double born =
        (static_cast<double>(number) + (0.8 * static_cast<double>(chance(water.seed, number, 3)))) *
        RingPeriod;
    if (born <= seconds && seconds - born < static_cast<double>(RingSeconds)) {
      rings.push_back({.place = chance(water.seed, number, 4),
                       .born = born,
                       .strength = 0.3F + (0.35F * chance(water.seed, number, 5))});
    }
  }
  return rings;
}

} // namespace dwe::render
