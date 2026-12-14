#include <WeatherEffectsYaml.hpp>
#include <WeatherExposure.hpp>

#include <algorithm>

namespace dwe::game::weather {

namespace {

constexpr std::string_view AfterMinutesKey = "after_minutes";
constexpr std::string_view EveryMinutesKey = "every_minutes";
constexpr std::string_view WeathersKey = "weathers";
constexpr std::string_view TirednessKey = "tiredness";
constexpr std::string_view SicknessKey = "sickness";

std::vector<ExposureRow> readRows(assets::YamlReader& reader, const core::YamlNode& node) {
  std::vector<ExposureRow> rows;
  if (!node.isMapping()) {
    reader.fail(node, "weathers must be a mapping of weathers to {tiredness, sickness}");
    return rows;
  }
  for (const core::YamlEntry& entry : node.entries()) {
    const auto kind = effectKindNamed(reader, entry.value, entry.key);
    if (!kind ||
        !reader.expectKeys(entry.value, "a weather's exposure", {TirednessKey, SicknessKey}, {})) {
      continue;
    }
    rows.push_back(
        {.kind = *kind,
         .tiredness = reader.integer<std::int32_t>(reader.field(entry.value, TirednessKey)),
         .sickness = reader.integer<std::int32_t>(reader.field(entry.value, SicknessKey))});
  }
  return rows;
}

} // namespace

WeatherExposureRules readWeatherExposure(assets::YamlReader& reader, const core::YamlNode& node) {
  WeatherExposureRules rules;
  if (!reader.expectKeys(node, "exposure", {AfterMinutesKey, EveryMinutesKey, WeathersKey}, {})) {
    return rules;
  }
  rules.afterMinutes = reader.integer<std::int32_t>(reader.field(node, AfterMinutesKey));
  rules.everyMinutes = reader.integer<std::int32_t>(reader.field(node, EveryMinutesKey));
  rules.rows = readRows(reader, reader.field(node, WeathersKey));
  return rules;
}

const ExposureRow* WeatherExposureRules::row(WeatherKind kind) const {
  const auto found = std::ranges::find(rows, kind, &ExposureRow::kind);
  return found == rows.end() ? nullptr : &*found;
}

} // namespace dwe::game::weather
