#include <WeatherClimate.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <numeric>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace dwe::game::weather {

std::uint64_t splitmix(std::uint64_t value) {
  value += 0x9E3779B97F4A7C15ULL;
  value = (value ^ (value >> 30U)) * 0xBF58476D1CE4E5B9ULL;
  value = (value ^ (value >> 27U)) * 0x94D049BB133111EBULL;
  return value ^ (value >> 31U);
}

namespace {

constexpr std::array KindNames{std::string_view{"none"},       std::string_view{"clear"},
                               std::string_view{"cloudy"},     std::string_view{"light_rain"},
                               std::string_view{"heavy_rain"}, std::string_view{"light_snow"},
                               std::string_view{"heavy_snow"}, std::string_view{"fog"},
                               std::string_view{"storm"},      std::string_view{"wind"}};
static_assert(KindNames.size() == WeatherKindCount);

constexpr std::array SeasonNames{std::string_view{"spring"}, std::string_view{"summer"},
                                 std::string_view{"autumn"}, std::string_view{"winter"}};
static_assert(SeasonNames.size() == SeasonCount);

constexpr std::array DayPartNames{std::string_view{"dawn"}, std::string_view{"day"},
                                  std::string_view{"dusk"}, std::string_view{"night"}};
static_assert(DayPartNames.size() == DayPartCount);

// Seasonal weights are in hundredths of the area's.
constexpr float SeasonalScale = 100.0F;

// How many periods back a kept weather is looked for: a run never lasts longer than this.
constexpr std::int64_t LongestRun = 8;
// The salts of the two rolls of a period.
constexpr std::uint64_t KeepSalt = 1;
constexpr std::uint64_t KindSalt = 2;
// The salt of a new weather's roll to spread as a front.
constexpr std::uint64_t SpreadSalt = 3;

std::uint64_t fnv1a(std::string_view text) {
  std::uint64_t hash = 0xCBF29CE484222325ULL;
  for (const char c : text) {
    hash ^= static_cast<unsigned char>(c);
    hash *= 0x100000001B3ULL;
  }
  return hash;
}

// Floor division, so a time before year 0 still falls in a turn.
std::int64_t floorDiv(std::int64_t value, std::int64_t by) {
  return value >= 0 ? value / by : -((-value + by - 1) / by);
}

} // namespace

std::string_view seasonName(Season season) {
  return SeasonNames.at(static_cast<std::size_t>(season));
}

std::optional<Season> seasonNamed(std::string_view name) {
  if (name == "fall") {
    return Season::Autumn;
  }
  for (std::size_t i = 0; i < SeasonNames.size(); ++i) {
    if (SeasonNames.at(i) == name) {
      return static_cast<Season>(i);
    }
  }
  return std::nullopt;
}

std::string_view dayPartName(DayPart part) {
  return DayPartNames.at(static_cast<std::size_t>(part));
}

std::optional<DayPart> dayPartNamed(std::string_view name) {
  for (std::size_t i = 0; i < DayPartNames.size(); ++i) {
    if (DayPartNames.at(i) == name) {
      return static_cast<DayPart>(i);
    }
  }
  return std::nullopt;
}

std::string_view weatherKindName(WeatherKind kind) {
  return KindNames.at(static_cast<std::size_t>(kind));
}

std::optional<WeatherKind> weatherKindNamed(std::string_view name) {
  std::string key{name};
  std::ranges::replace(key, '-', '_');
  if (key == "rain") {
    return WeatherKind::LightRain;
  }
  if (key == "snow") {
    return WeatherKind::LightSnow;
  }
  if (key == "sunny") {
    return WeatherKind::Clear;
  }
  if (key == "thunderstorm") {
    return WeatherKind::Storm;
  }
  for (std::size_t i = 0; i < KindNames.size(); ++i) {
    if (KindNames.at(i) == key) {
      return static_cast<WeatherKind>(i);
    }
  }
  return std::nullopt;
}

bool mapMatches(std::string_view pattern, std::string_view mapId) {
  if (pattern.ends_with('*')) {
    return mapId.starts_with(pattern.substr(0, pattern.size() - 1));
  }
  return pattern == mapId;
}

const ClimateArea* ClimateRules::areaNamed(std::string_view id) const {
  const auto at = std::ranges::find(areas, id, &ClimateArea::id);
  return at == areas.end() ? nullptr : &*at;
}

const ClimateArea* ClimateRules::areaOf(std::string_view mapId, bool fixedTimeOfDay) const {
  if (fixedTimeOfDay || mapId.empty()) {
    return nullptr;
  }
  if (const auto own = mapAreas.find(mapId); own != mapAreas.end()) {
    return areaNamed(own->second);
  }
  if (std::ranges::any_of(noWeather,
                          [&](const std::string& pattern) { return mapMatches(pattern, mapId); })) {
    return nullptr;
  }
  for (const ClimateArea& area : areas) {
    if (std::ranges::any_of(
            area.maps, [&](const std::string& pattern) { return mapMatches(pattern, mapId); })) {
      return &area;
    }
  }
  return nullptr;
}

std::int64_t periodOf(const ClimateRules& rules, std::int64_t gameHour) {
  return floorDiv(gameHour, std::max(rules.periodHours, 1));
}

Season seasonOfDay(const ClimateRules& rules, std::int64_t day) {
  if (!rules.hasSeasons()) {
    return Season::Spring;
  }
  const std::int64_t turn = floorDiv(day, rules.seasonDays);
  const auto count = static_cast<std::int64_t>(SeasonCount);
  return static_cast<Season>(((turn % count) + count) % count);
}

Season seasonOfHour(const ClimateRules& rules, std::int64_t gameHour) {
  return seasonOfDay(rules, floorDiv(gameHour, HoursPerDay));
}

DayPart dayPartOfHour(const ClimateRules& rules, std::int64_t gameHour) {
  if (!rules.hasDayParts) {
    return DayPart::Day;
  }
  const std::int64_t hour = gameHour - (floorDiv(gameHour, HoursPerDay) * HoursPerDay);
  DayPart part = DayPart::Night;
  for (std::size_t i = 0; i < DayPartCount; ++i) {
    if (rules.dayParts.at(i).from <= hour) {
      part = static_cast<DayPart>(i);
    }
  }
  return part;
}

WeatherWeights seasonalWeights(const ClimateRules& rules, const ClimateArea& area, Season season) {
  return oddsWeights(rules, area, season, std::nullopt);
}

WeatherWeights oddsWeights(const ClimateRules& rules, const ClimateArea& area,
                           std::optional<Season> season, std::optional<DayPart> part) {
  if (!season && !part) {
    return area.weights;
  }
  const float strength = std::clamp(area.seasonStrength, 0.0F, 1.0F);
  WeatherOdds weights{};
  for (std::size_t i = 0; i < weights.size(); ++i) {
    float factor = 1.0F;
    if (season) {
      factor *= std::max(1.0F + (strength * (rules.season(*season).odds.at(i) - 1.0F)), 0.0F);
    }
    if (part) {
      factor *= std::max(rules.dayParts.at(static_cast<std::size_t>(*part)).odds.at(i), 0.0F);
    }
    weights.at(i) = static_cast<float>(area.weights.at(i)) * factor;
  }
  if (season && area.snowFromRain) {
    // Light rain falls as light snow and heavy as heavy: RolledKinds keeps them two apart.
    const float toSnow = std::clamp(rules.season(*season).rainToSnow * strength, 0.0F, 1.0F);
    for (const auto [rain, snow] : {std::pair{WeatherKind::LightRain, WeatherKind::LightSnow},
                                    std::pair{WeatherKind::HeavyRain, WeatherKind::HeavySnow}}) {
      const auto r =
          static_cast<std::size_t>(std::ranges::find(RolledKinds, rain) - RolledKinds.begin());
      const auto n =
          static_cast<std::size_t>(std::ranges::find(RolledKinds, snow) - RolledKinds.begin());
      const float moved = weights.at(r) * toSnow;
      weights.at(r) -= moved;
      weights.at(n) += moved;
    }
  }
  WeatherWeights out{};
  for (std::size_t i = 0; i < out.size(); ++i) {
    out.at(i) = static_cast<std::uint32_t>(std::lround(weights.at(i) * SeasonalScale));
  }
  if (std::reduce(out.begin(), out.end(), 0U) == 0U) {
    return area.weights;
  }
  return out;
}

SeasonGrade seasonalGrade(const ClimateRules& rules, const ClimateArea& area, Season season) {
  const SeasonGrade& of = rules.season(season).grade;
  const float strength = std::clamp(area.seasonStrength, 0.0F, 1.0F);
  const auto toward = [&](float neutral, float value) {
    return neutral + (strength * (value - neutral));
  };
  SeasonGrade grade{.foliageHue = of.foliageHue,
                    .foliage = toward(0.0F, of.foliage),
                    .saturation = toward(1.0F, of.saturation),
                    .lift = toward(0.0F, of.lift)};
  for (std::size_t i = 0; i < grade.gain.size(); ++i) {
    grade.gain.at(i) = toward(1.0F, of.gain.at(i));
  }
  return grade;
}

std::uint64_t weatherRoll(std::uint64_t seed, std::string_view area, std::int64_t period,
                          std::uint64_t salt) {
  std::uint64_t value = splitmix(seed);
  value = splitmix(value ^ fnv1a(area));
  value = splitmix(value ^ static_cast<std::uint64_t>(period));
  return splitmix(value ^ salt);
}

namespace {

// The weights a kind is rolled by at a game hour: the area's own, times the season's odds (with
// `seasonal`) and the part of the day's.
WeatherWeights rollWeights(const ClimateRules& rules, const ClimateArea& area,
                           std::int64_t gameHour, bool seasonal) {
  const std::optional<Season> season =
      seasonal && rules.hasSeasons() ? std::optional{seasonOfHour(rules, gameHour)} : std::nullopt;
  const std::optional<DayPart> part =
      rules.hasDayParts ? std::optional{dayPartOfHour(rules, gameHour)} : std::nullopt;
  return oddsWeights(rules, area, season, part);
}

// A roll as a fraction of 1: its top 24 bits.
float fraction(std::uint64_t roll) {
  return static_cast<float>(roll >> 40U) / static_cast<float>(1U << 24U);
}

// Whether a period rolls a weather anew instead of keeping the one before.
bool rollsAnew(const ClimateRules& rules, const ClimateArea& area, std::uint64_t seed,
               std::int64_t period) {
  return fraction(weatherRoll(seed, area.id, period, KeepSalt)) >= rules.keepChance;
}

std::int64_t periodHoursOf(const ClimateRules& rules) {
  return std::int64_t{std::max(rules.periodHours, 1)};
}

// The areas up to `reach` steps from an area (not itself), each with its steps, in the rules'
// order: one breadth-first walk, so a front costs the same however many areas the pack has.
std::vector<std::pair<const ClimateArea*, std::int32_t>>
areasAround(const ClimateRules& rules, const ClimateArea& area, std::int32_t reach) {
  const ClimateArea* start = rules.areaNamed(area.id);
  if (start == nullptr) {
    return {};
  }
  std::vector<std::pair<const ClimateArea*, std::int32_t>> found{{start, 0}};
  for (std::size_t next = 0; next < found.size(); ++next) {
    const auto [at, steps] = found.at(next);
    if (steps >= reach) {
      continue;
    }
    for (const std::string& id : at->neighbours) {
      const ClimateArea* neighbour = rules.areaNamed(id);
      if (neighbour != nullptr && std::ranges::none_of(found, [neighbour](const auto& seen) {
            return seen.first == neighbour;
          })) {
        found.emplace_back(neighbour, steps + 1);
      }
    }
  }
  found.erase(found.begin());
  std::ranges::sort(found, {},
                    [&rules](const auto& seen) { return seen.first - rules.areas.data(); });
  return found;
}

} // namespace

WeatherKind weatherAt(const ClimateRules& rules, const ClimateArea& area, std::uint64_t seed,
                      std::int64_t period, bool seasonal) {
  const std::uint32_t total = std::reduce(area.weights.begin(), area.weights.end(), 0U);
  if (total == 0U) {
    return WeatherKind::None;
  }
  // The period whose roll set the weather: the latest one, from this one back, that did not keep
  // the weather before it.
  std::int64_t from = period - LongestRun;
  for (std::int64_t at = period; at > period - LongestRun; --at) {
    if (rollsAnew(rules, area, seed, at)) {
      from = at;
      break;
    }
  }
  // With seasons, the kind comes from the weights of the season the rolling period starts in, so a
  // weather rolled late in one season may last into the next; the same for the part of the day.
  const WeatherWeights weights = rollWeights(rules, area, from * periodHoursOf(rules), seasonal);
  const std::uint32_t sum = std::reduce(weights.begin(), weights.end(), 0U);
  std::uint32_t pick = static_cast<std::uint32_t>(weatherRoll(seed, area.id, from, KindSalt) % sum);
  for (std::size_t i = 0; i < RolledKinds.size(); ++i) {
    if (pick < weights.at(i)) {
      return RolledKinds.at(i);
    }
    pick -= weights.at(i);
  }
  return RolledKinds.back();
}

namespace {

// Adds to `seen` and `next` the neighbours of `area` that are not in `seen` yet.
void addUnseenNeighbours(const ClimateRules& rules, const ClimateArea& area,
                         std::vector<const ClimateArea*>& seen,
                         std::vector<const ClimateArea*>& next) {
  for (const std::string& id : area.neighbours) {
    const ClimateArea* neighbour = rules.areaNamed(id);
    if (neighbour != nullptr && std::ranges::find(seen, neighbour) == seen.end()) {
      seen.push_back(neighbour);
      next.push_back(neighbour);
    }
  }
}

} // namespace

std::optional<std::int32_t> areaSteps(const ClimateRules& rules, const ClimateArea& from,
                                      const ClimateArea& to) {
  // Breadth first through the neighbours.
  std::vector<const ClimateArea*> seen{&from};
  std::vector<const ClimateArea*> ring{&from};
  for (std::int32_t steps = 0; !ring.empty(); ++steps) {
    std::vector<const ClimateArea*> next;
    for (const ClimateArea* area : ring) {
      if (area->id == to.id) {
        return steps;
      }
      addUnseenNeighbours(rules, *area, seen, next);
    }
    ring = std::move(next);
  }
  return std::nullopt;
}

std::optional<Front> frontAt(const ClimateRules& rules, const ClimateArea& area, std::uint64_t seed,
                             std::int64_t gameHour, bool seasonal) {
  if (!rules.hasFronts()) {
    return std::nullopt;
  }
  const std::int64_t periodHours = periodHoursOf(rules);
  std::optional<Front> latest;
  for (const auto& [from, steps] : areasAround(rules, area, rules.fronts.reach)) {
    const ClimateArea& origin = *from;
    // The one period whose new weather would be over this area now: it arrives steps * delay
    // after its period starts and stays a period.
    const std::int64_t travel = std::int64_t{steps} * rules.fronts.delayHours;
    const std::int64_t period = floorDiv(gameHour - travel, periodHours);
    const std::int64_t arrived = (period * periodHours) + travel;
    if (!rollsAnew(rules, origin, seed, period) ||
        fraction(weatherRoll(seed, origin.id, period, SpreadSalt)) >= rules.fronts.chance) {
      continue;
    }
    const WeatherKind kind = weatherAt(rules, origin, seed, period, seasonal);
    if (!rules.fronts.kinds.empty() &&
        std::ranges::find(rules.fronts.kinds, kind) == rules.fronts.kinds.end()) {
      continue;
    }
    const auto at = std::ranges::find(RolledKinds, kind);
    if (at == RolledKinds.end() ||
        rollWeights(rules, area, arrived, seasonal)
                .at(static_cast<std::size_t>(at - RolledKinds.begin())) == 0U) {
      continue;
    }
    if (!latest || arrived > latest->arrived ||
        (arrived == latest->arrived && steps < latest->steps)) {
      latest = Front{.kind = kind, .from = origin.id, .arrived = arrived, .steps = steps};
    }
  }
  return latest;
}

WeatherKind weatherAtHour(const ClimateRules& rules, const ClimateArea& area, std::uint64_t seed,
                          std::int64_t gameHour, bool seasonal) {
  if (const std::optional<Front> front = frontAt(rules, area, seed, gameHour, seasonal)) {
    return front->kind;
  }
  return weatherAt(rules, area, seed, periodOf(rules, gameHour), seasonal);
}

std::uint64_t weatherSeedOf(std::uint64_t gameSeed) {
  // A fixed salt, so the weather seed is not the game's seed itself.
  return splitmix(gameSeed ^ 0x5745415448455221ULL);
}

} // namespace dwe::game::weather
