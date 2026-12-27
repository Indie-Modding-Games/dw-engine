#include <AssetsReadById.hpp>
#include <CoreLog.hpp>
#include <CoreYaml.hpp>
#include <MapTable.hpp>
#include <WeatherClimate.hpp>
#include <WeatherYaml.hpp>
#include <YamlReader.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <format>
#include <numeric>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace dwe::game::weather {

namespace {

using assets::YamlReader;
using core::YamlNode;

// The most areas a front can cross, and the longest it can take to cross one.
constexpr std::int32_t LongestReach = 16;
constexpr std::int32_t LongestDelay = 240;

std::vector<std::string> readMaps(YamlReader& reader, const YamlNode& node, std::string_view what) {
  std::vector<std::string> maps;
  for (const YamlNode& map : reader.sequence(node, what)) {
    std::string text = reader.text(map);
    if (reader.ok() && (text.empty() || text == "*")) {
      reader.fail(map, "a map pattern needs an id or a prefix before *");
    }
    maps.push_back(std::move(text));
  }
  return maps;
}

// The place in RolledKinds of the weather an entry names; nothing, and the reader fails, when it is
// not one an area can have.
std::optional<std::size_t> rolledSlot(YamlReader& reader, const core::YamlEntry& entry) {
  const auto kind = weatherKindNamed(entry.key);
  const auto at = std::ranges::find(RolledKinds, kind.value_or(WeatherKind::None));
  if (!kind || at == RolledKinds.end()) {
    reader.fail(entry.value, std::format("{} is not a weather an area can have", entry.key));
    return std::nullopt;
  }
  return static_cast<std::size_t>(at - RolledKinds.begin());
}

WeatherWeights readWeights(YamlReader& reader, const YamlNode& node) {
  WeatherWeights weights{};
  if (!node.isMapping()) {
    reader.fail(node, "the weights are a mapping of weather to weight");
    return weights;
  }
  for (const core::YamlEntry& entry : node.entries()) {
    const std::optional<std::size_t> slot = rolledSlot(reader, entry);
    if (!slot) {
      continue;
    }
    weights.at(*slot) = reader.integer<std::uint32_t>(entry.value);
  }
  return weights;
}

WeatherKind readRolledKind(YamlReader& reader, const YamlNode& node) {
  const std::string name = reader.text(node);
  const auto kind = weatherKindNamed(name);
  if (reader.ok() && (!kind || std::ranges::find(RolledKinds, *kind) == RolledKinds.end())) {
    reader.fail(node, std::format("{} is not a weather an area can have", name));
    return WeatherKind::None;
  }
  return kind.value_or(WeatherKind::None);
}

SeasonGrade readGrade(YamlReader& reader, const YamlNode& node) {
  SeasonGrade grade;
  if (!reader.expectKeys(node, "a season's grade", {},
                         {"foliage_hue", "foliage", "saturation", "gain", "lift"})) {
    return grade;
  }
  if (const YamlNode* hue = node.find("foliage_hue")) {
    grade.foliageHue = reader.number(*hue);
    if (reader.ok() && (grade.foliageHue < 0.0F || grade.foliageHue >= 360.0F)) {
      reader.fail(*hue, "a hue is from 0 to less than 360 degrees");
    }
  }
  if (const YamlNode* foliage = node.find("foliage")) {
    grade.foliage = readUnit(reader, *foliage, "the foliage's turn");
  }
  if (const YamlNode* saturation = node.find("saturation")) {
    grade.saturation = reader.number(*saturation);
    if (reader.ok() && (grade.saturation < 0.0F || grade.saturation > 2.0F)) {
      reader.fail(*saturation, "the saturation is from 0 to 2");
    }
  }
  if (const YamlNode* gain = node.find("gain")) {
    const auto channels = reader.sequence(*gain, "gain");
    if (reader.ok() && channels.size() != grade.gain.size()) {
      reader.fail(*gain, "the gain is red, green and blue");
    }
    for (std::size_t i = 0; reader.ok() && i < channels.size(); ++i) {
      grade.gain.at(i) = reader.number(channels[i]);
      if (reader.ok() && (grade.gain.at(i) < 0.0F || grade.gain.at(i) > 2.0F)) {
        reader.fail(channels[i], "a gain is from 0 to 2");
      }
    }
  }
  if (const YamlNode* lift = node.find("lift")) {
    grade.lift = reader.number(*lift);
    if (reader.ok() && (grade.lift < -0.5F || grade.lift > 0.5F)) {
      reader.fail(*lift, "the lift is from -0.5 to 0.5");
    }
  }
  return grade;
}

WeatherOdds readOdds(YamlReader& reader, const YamlNode& node) {
  WeatherOdds odds = EvenOdds;
  if (!node.isMapping()) {
    reader.fail(node, "the odds are a mapping of weather to a factor");
    return odds;
  }
  for (const core::YamlEntry& entry : node.entries()) {
    const std::optional<std::size_t> slot = rolledSlot(reader, entry);
    if (!slot) {
      continue;
    }
    const float factor = reader.number(entry.value);
    if (reader.ok() && (factor < 0.0F || factor > 10.0F)) {
      reader.fail(entry.value, "an odds factor is from 0 to 10");
    }
    odds.at(*slot) = factor;
  }
  return odds;
}

SeasonRules readSeason(YamlReader& reader, const YamlNode& node) {
  SeasonRules season;
  if (!reader.expectKeys(node, "a season", {},
                         {"odds", "rain_to_snow", "grade", "petals", "leaves"})) {
    return season;
  }
  if (const YamlNode* odds = node.find("odds")) {
    season.odds = readOdds(reader, *odds);
  }
  if (const YamlNode* toSnow = node.find("rain_to_snow")) {
    season.rainToSnow = readUnit(reader, *toSnow, "the rain that falls as snow");
  }
  if (const YamlNode* grade = node.find("grade")) {
    season.grade = readGrade(reader, *grade);
  }
  if (const YamlNode* petals = node.find("petals")) {
    season.petals = readUnit(reader, *petals, "the petals");
  }
  if (const YamlNode* leaves = node.find("leaves")) {
    season.leaves = readUnit(reader, *leaves, "the leaves");
  }
  return season;
}

void readSeasons(YamlReader& reader, const YamlNode& node, ClimateRules& rules) {
  if (!reader.expectKeys(node, "the seasons", {"days", "spring", "summer", "autumn", "winter"})) {
    return;
  }
  rules.seasonDays = reader.integer<std::int32_t>(reader.field(node, "days"));
  if (reader.ok() && rules.seasonDays <= 0) {
    reader.fail(reader.field(node, "days"), "a season lasts at least one day");
  }
  for (std::size_t i = 0; i < SeasonCount; ++i) {
    rules.seasons.at(i) =
        readSeason(reader, reader.field(node, seasonName(static_cast<Season>(i))));
  }
}

void readDayParts(YamlReader& reader, const YamlNode& node, ClimateRules& rules) {
  if (!reader.expectKeys(node, "the parts of the day", {"dawn", "day", "dusk", "night"})) {
    return;
  }
  rules.hasDayParts = true;
  for (std::size_t i = 0; reader.ok() && i < DayPartCount; ++i) {
    const YamlNode& part = reader.field(node, dayPartName(static_cast<DayPart>(i)));
    if (!reader.expectKeys(part, "a part of the day", {"from"}, {"odds"})) {
      return;
    }
    DayPartRules& rule = rules.dayParts.at(i);
    rule.from = reader.integer<std::int32_t>(reader.field(part, "from"));
    if (reader.ok() && (rule.from < 0 || rule.from >= HoursPerDay)) {
      reader.fail(reader.field(part, "from"), "a part of the day starts at an hour from 0 to 23");
    }
    if (reader.ok() && i > 0 && rule.from <= rules.dayParts.at(i - 1).from) {
      reader.fail(reader.field(part, "from"),
                  "dawn, day, dusk and night start in that order within the day");
    }
    if (const YamlNode* odds = part.find("odds")) {
      rule.odds = readOdds(reader, *odds);
    }
  }
}

void readFronts(YamlReader& reader, const YamlNode& node, FrontRules& fronts) {
  if (!reader.expectKeys(node, "the fronts", {"chance", "delay_hours", "reach"}, {"kinds"})) {
    return;
  }
  fronts.chance = readUnit(reader, reader.field(node, "chance"), "a front's chance");
  fronts.delayHours = reader.integer<std::int32_t>(reader.field(node, "delay_hours"));
  if (reader.ok() && (fronts.delayHours < 1 || fronts.delayHours > LongestDelay)) {
    reader.fail(reader.field(node, "delay_hours"),
                std::format("a front takes from 1 to {} hours to the next area", LongestDelay));
  }
  fronts.reach = reader.integer<std::int32_t>(reader.field(node, "reach"));
  if (reader.ok() && (fronts.reach < 1 || fronts.reach > LongestReach)) {
    reader.fail(reader.field(node, "reach"),
                std::format("a front reaches from 1 to {} areas away", LongestReach));
  }
  if (const YamlNode* kinds = node.find("kinds")) {
    for (const YamlNode& kind : reader.sequence(*kinds, "kinds")) {
      fronts.kinds.push_back(readRolledKind(reader, kind));
    }
  }
}

// Makes every neighbour both ways and checks that each one is an area other than itself.
void joinNeighbours(YamlReader& reader, const YamlNode& node, ClimateRules& rules) {
  for (const ClimateArea& area : rules.areas) {
    for (const std::string& id : area.neighbours) {
      if (id == area.id) {
        reader.fail(node, std::format("area {} is its own neighbour", area.id));
        return;
      }
      if (rules.areaNamed(id) == nullptr) {
        reader.fail(node, std::format("area {} has an unknown neighbour {}", area.id, id));
        return;
      }
    }
  }
  for (std::size_t i = 0; i < rules.areas.size(); ++i) {
    for (std::size_t n = 0; n < rules.areas[i].neighbours.size(); ++n) {
      const std::string id = rules.areas[i].neighbours[n];
      ClimateArea& other = *std::ranges::find(rules.areas, id, &ClimateArea::id);
      if (std::ranges::find(other.neighbours, rules.areas[i].id) == other.neighbours.end()) {
        other.neighbours.push_back(rules.areas[i].id);
      }
    }
  }
}

ClimateArea readArea(YamlReader& reader, const YamlNode& node) {
  ClimateArea area;
  area.id = reader.text(reader.field(node, "id"));
  area.maps = readMaps(reader, reader.field(node, "maps"), "maps");
  area.weights = readWeights(reader, reader.field(node, "weights"));
  if (const YamlNode* strength = node.find("season_strength")) {
    area.seasonStrength = readUnit(reader, *strength, "the season's strength");
  }
  if (const YamlNode* falls = node.find("foliage_falls")) {
    area.foliageFalls = reader.boolean(*falls);
  }
  if (const YamlNode* snow = node.find("snow_from_rain")) {
    area.snowFromRain = reader.boolean(*snow);
  }
  if (const YamlNode* wind = node.find("wind")) {
    const std::string carries = reader.text(*wind);
    if (carries == "dust") {
      area.wind = WindDebris::Dust;
    } else if (reader.ok() && carries != "leaves") {
      reader.fail(*wind, "the wind carries leaves or dust");
    }
  }
  if (const YamlNode* neighbours = node.find("neighbours")) {
    for (const YamlNode& id : reader.sequence(*neighbours, "neighbours")) {
      area.neighbours.push_back(reader.text(id));
    }
  }
  return area;
}

} // namespace

core::Result<ClimateRules> parseClimateRules(std::string_view yaml) {
  auto tree = core::parseYaml(yaml);
  if (!tree) {
    return std::unexpected{core::Error{std::format("field weather: {}", tree.error().message)}};
  }
  YamlReader reader;
  ClimateRules rules;
  if (!reader.expectKeys(*tree, "the field weather",
                         {"period_hours", "keep_chance", "fade_seconds", "areas"},
                         {"no_weather", "seasons", "day_parts", "fronts"})) {
    return std::unexpected{reader.error("field weather")};
  }
  rules.periodHours = reader.integer<std::int32_t>(reader.field(*tree, "period_hours"));
  if (reader.ok() && rules.periodHours <= 0) {
    reader.fail(reader.field(*tree, "period_hours"), "the period is at least one hour");
  }
  rules.keepChance = reader.number(reader.field(*tree, "keep_chance"));
  if (reader.ok() && (rules.keepChance < 0.0F || rules.keepChance >= 1.0F)) {
    reader.fail(reader.field(*tree, "keep_chance"), "the chance is from 0 to less than 1");
  }
  rules.fadeSeconds = reader.number(reader.field(*tree, "fade_seconds"));
  if (reader.ok() && rules.fadeSeconds < 0.0F) {
    reader.fail(reader.field(*tree, "fade_seconds"), "the fade is not negative");
  }
  if (const YamlNode* none = tree->find("no_weather")) {
    rules.noWeather = readMaps(reader, *none, "no_weather");
  }
  for (const YamlNode& node : reader.sequence(reader.field(*tree, "areas"), "areas")) {
    if (!reader.expectKeys(
            node, "an area", {"id", "maps", "weights"},
            {"season_strength", "foliage_falls", "snow_from_rain", "neighbours", "wind"})) {
      break;
    }
    ClimateArea area = readArea(reader, node);
    if (reader.ok() && std::ranges::any_of(rules.areas, [&](const ClimateArea& other) {
          return other.id == area.id;
        })) {
      reader.fail(node, std::format("area {} is listed twice", area.id));
    }
    if (reader.ok() && std::reduce(area.weights.begin(), area.weights.end(), 0U) == 0U) {
      reader.fail(node, std::format("area {} has no weather with a weight", area.id));
    }
    rules.areas.push_back(std::move(area));
  }
  if (reader.ok()) {
    joinNeighbours(reader, reader.field(*tree, "areas"), rules);
  }
  if (const YamlNode* seasons = tree->find("seasons")) {
    readSeasons(reader, *seasons, rules);
  }
  if (const YamlNode* parts = tree->find("day_parts")) {
    readDayParts(reader, *parts, rules);
  }
  if (const YamlNode* fronts = tree->find("fronts")) {
    readFronts(reader, *fronts, rules.fronts);
  }
  return reader.finish(std::move(rules), "field weather");
}

core::Result<ClimateRules> loadClimateRules(const assets::VirtualFileSystem& files) {
  const auto text = assets::readDocumentText(files, "field/weather");
  if (!text) {
    return std::unexpected{text.error()};
  }
  auto rules = parseClimateRules(*text);
  const auto maps = assets::loadMapTable(files);
  if (!rules || !maps) {
    return rules;
  }
  for (const assets::MapEntry& map : maps->maps) {
    if (map.climate.empty()) {
      continue;
    }
    if (rules->areaNamed(map.climate) == nullptr) {
      core::logWarning("field weather: map '{}' names the area '{}', which no area has", map.id,
                       map.climate);
      continue;
    }
    rules->mapAreas.emplace(map.id, map.climate);
  }
  return rules;
}

} // namespace dwe::game::weather
