#include <WeatherEffectsYaml.hpp>
#include <WeatherHarvest.hpp>

#include <algorithm>
#include <string>

namespace dwe::game::weather {

namespace {

constexpr std::string_view ScriptsKey = "scripts";
constexpr std::string_view ItemsKey = "items";
constexpr std::string_view LookBackKey = "look_back_hours";
constexpr std::string_view RainKey = "rain";
constexpr std::string_view WetKey = "wet";
constexpr std::string_view DryKey = "dry";
constexpr std::string_view RainyHoursKey = "rainy_hours";
constexpr std::string_view PercentKey = "percent";
constexpr std::int32_t LowestPercent = -100;
constexpr std::int32_t HighestPercent = 200;

HarvestSpell readSpell(assets::YamlReader& reader, const core::YamlNode& node,
                       std::string_view what) {
  if (!reader.expectKeys(node, what, {RainyHoursKey, PercentKey}, {})) {
    return {};
  }
  const HarvestSpell spell{.rainyHours =
                               reader.integer<std::int32_t>(reader.field(node, RainyHoursKey)),
                           .percent = reader.integer<std::int32_t>(reader.field(node, PercentKey))};
  if (spell.rainyHours < 0) {
    reader.fail(node, "a spell's rainy_hours must be 0 or more");
  }
  if (spell.percent < LowestPercent || spell.percent > HighestPercent) {
    reader.fail(node, "a spell's percent must be between -100 and 200");
  }
  return spell;
}

} // namespace

WeatherHarvestRules readWeatherHarvest(assets::YamlReader& reader, const core::YamlNode& node) {
  WeatherHarvestRules rules;
  if (!reader.expectKeys(node, "harvest",
                         {ScriptsKey, ItemsKey, LookBackKey, RainKey, WetKey, DryKey}, {})) {
    return rules;
  }
  for (const core::YamlNode& script : reader.sequence(reader.field(node, ScriptsKey), ScriptsKey)) {
    rules.scripts.push_back(reader.integer<std::int32_t>(script));
  }
  for (const core::YamlNode& item : reader.sequence(reader.field(node, ItemsKey), ItemsKey)) {
    rules.items.push_back(reader.text(item));
  }
  rules.lookBackHours = reader.integer<std::int32_t>(reader.field(node, LookBackKey));
  if (rules.lookBackHours < 1) {
    reader.fail(reader.field(node, LookBackKey), "look_back_hours must be 1 or more");
  }
  for (const core::YamlNode& kind : reader.sequence(reader.field(node, RainKey), RainKey)) {
    const std::string name = reader.text(kind);
    if (const auto named = effectKindNamed(reader, kind, name)) {
      rules.rain.push_back(*named);
    }
  }
  rules.wet = readSpell(reader, reader.field(node, WetKey), WetKey);
  rules.dry = readSpell(reader, reader.field(node, DryKey), DryKey);
  if (reader.ok() && rules.dry.rainyHours >= rules.wet.rainyHours) {
    reader.fail(node, "dry's rainy_hours must be under wet's");
  }
  return rules;
}

bool WeatherHarvestRules::covers(std::int32_t script, std::string_view item) const {
  return std::ranges::contains(scripts, script) && std::ranges::contains(items, item);
}

bool WeatherHarvestRules::rainy(WeatherKind kind) const {
  return std::ranges::contains(rain, kind);
}

std::int32_t WeatherHarvestRules::percentAfter(std::int32_t rainyHours) const {
  if (lookBackHours <= 0) {
    return 0;
  }
  if (rainyHours >= wet.rainyHours) {
    return wet.percent;
  }
  return rainyHours <= dry.rainyHours ? dry.percent : 0;
}

std::int64_t harvestAmount(std::int64_t amount, std::int32_t percent) {
  if (amount < 1 || percent == 0) {
    return amount;
  }
  return std::max<std::int64_t>(1, ((amount * (100 + percent)) + 50) / 100);
}

} // namespace dwe::game::weather
