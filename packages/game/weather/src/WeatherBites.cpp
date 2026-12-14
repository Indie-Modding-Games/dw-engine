#include <WeatherBites.hpp>
#include <WeatherEffectsYaml.hpp>

#include <algorithm>

namespace dwe::game::weather {

namespace {

constexpr std::int32_t LowestPercent = -100;
constexpr std::int32_t HighestPercent = 200;

} // namespace

WeatherBiteRules readWeatherBites(assets::YamlReader& reader, const core::YamlNode& node) {
  WeatherBiteRules rules;
  if (!node.isMapping()) {
    reader.fail(node, "fishing must be a mapping of weathers to percents");
    return rules;
  }
  for (const core::YamlEntry& entry : node.entries()) {
    const auto kind = effectKindNamed(reader, entry.value, entry.key);
    const auto percent = reader.integer<std::int32_t>(entry.value);
    if (!kind) {
      continue;
    }
    if (percent < LowestPercent || percent > HighestPercent) {
      reader.fail(entry.value, "a weather's fishing percent must be between -100 and 200");
      continue;
    }
    rules.rows.push_back({.kind = *kind, .percent = percent});
  }
  return rules;
}

std::int32_t WeatherBiteRules::percentUnder(WeatherKind kind) const {
  const auto found = std::ranges::find(rows, kind, &BiteWeatherRow::kind);
  return found == rows.end() ? 0 : found->percent;
}

} // namespace dwe::game::weather
