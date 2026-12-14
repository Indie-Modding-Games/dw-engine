#include <CoreMessage.hpp>
#include <CoreYaml.hpp>
#include <WeatherEffects.hpp>
#include <WeatherEffectsYaml.hpp>
#include <YamlReader.hpp>

#include <algorithm>
#include <cstddef>
#include <utility>

namespace dwe::game::weather {

namespace {

using assets::YamlReader;
using core::YamlNode;

constexpr std::string_view BattleKey = "battle";
constexpr std::string_view SpawnsKey = "spawns";
constexpr std::string_view ChanceKey = "chance";
constexpr std::string_view SpeciesKey = "species";
constexpr std::string_view MoodKey = "mood";
constexpr std::string_view ExposureKey = "exposure";
constexpr std::string_view FishingKey = "fishing";
constexpr std::string_view HarvestKey = "harvest";

std::vector<BattleWeatherRow> readBattle(YamlReader& reader, const YamlNode& node) {
  std::vector<BattleWeatherRow> rows;
  if (!node.isMapping()) {
    reader.fail(node, "battle must be a mapping of weathers");
    return rows;
  }
  for (const core::YamlEntry& entry : node.entries()) {
    const std::optional<WeatherKind> kind = effectKindNamed(reader, entry.value, entry.key);
    if (!kind) {
      continue;
    }
    if (!entry.value.isMapping()) {
      reader.fail(entry.value, "a weather's changes must be a mapping of specialties");
      continue;
    }
    BattleWeatherRow row{.kind = *kind, .changes = {}};
    for (const core::YamlEntry& change : entry.value.entries()) {
      row.changes.push_back(
          {.specialty = change.key, .percent = reader.integer<std::int32_t>(change.value)});
    }
    rows.push_back(std::move(row));
  }
  return rows;
}

SpawnWeatherRow readSpawnRow(YamlReader& reader, const YamlNode& node, WeatherKind kind) {
  SpawnWeatherRow row{.kind = kind, .chance = 0, .species = {}};
  if (!reader.expectKeys(node, "a weather's spawns", {ChanceKey, SpeciesKey}, {})) {
    return row;
  }
  row.chance = reader.integer<std::int32_t>(reader.field(node, ChanceKey));
  const YamlNode& species = reader.field(node, SpeciesKey);
  if (!species.isMapping()) {
    reader.fail(species, "species must be a mapping of species ids to weights");
    return row;
  }
  for (const core::YamlEntry& entry : species.entries()) {
    row.species.push_back(
        {.species = entry.key, .weight = reader.integer<std::int32_t>(entry.value)});
  }
  return row;
}

std::vector<SpawnWeatherRow> readSpawns(YamlReader& reader, const YamlNode& node) {
  std::vector<SpawnWeatherRow> rows;
  if (!node.isMapping()) {
    reader.fail(node, "spawns must be a mapping of weathers");
    return rows;
  }
  for (const core::YamlEntry& entry : node.entries()) {
    if (const std::optional<WeatherKind> kind = effectKindNamed(reader, entry.value, entry.key)) {
      rows.push_back(readSpawnRow(reader, entry.value, *kind));
    }
  }
  return rows;
}

} // namespace

std::optional<WeatherKind> effectKindNamed(YamlReader& reader, const YamlNode& node,
                                           std::string_view name) {
  const std::optional<WeatherKind> kind = weatherKindNamed(name);
  if (!kind || *kind == WeatherKind::None || weatherKindName(*kind) != name) {
    reader.fail(node, core::formatMessage("unknown weather '{}'", name));
    return std::nullopt;
  }
  return kind;
}

const SpawnWeatherRow* WeatherEffectRules::spawnRow(WeatherKind kind) const {
  const auto found = std::ranges::find(spawns, kind, &SpawnWeatherRow::kind);
  return found == spawns.end() ? nullptr : &*found;
}

const BattleWeatherRow* WeatherEffectRules::battleRow(WeatherKind kind) const {
  const auto found = std::ranges::find(battle, kind, &BattleWeatherRow::kind);
  return found == battle.end() ? nullptr : &*found;
}

core::Result<WeatherEffectRules> readWeatherEffectRules(const ruleset::Section& section) {
  YamlReader reader;
  WeatherEffectRules rules;
  if (!reader.expectKeys(section.node, WeatherEffectsSection, {},
                         {BattleKey, SpawnsKey, MoodKey, ExposureKey, FishingKey, HarvestKey})) {
    return std::unexpected{reader.error(section.file)};
  }
  if (const YamlNode* battle = section.node.find(BattleKey)) {
    rules.battle = readBattle(reader, *battle);
  }
  if (const YamlNode* spawns = section.node.find(SpawnsKey)) {
    rules.spawns = readSpawns(reader, *spawns);
  }
  if (const YamlNode* mood = section.node.find(MoodKey)) {
    rules.mood = readWeatherMood(reader, *mood);
  }
  if (const YamlNode* exposure = section.node.find(ExposureKey)) {
    rules.exposure = readWeatherExposure(reader, *exposure);
  }
  if (const YamlNode* fishing = section.node.find(FishingKey)) {
    rules.fishing = readWeatherBites(reader, *fishing);
  }
  if (const YamlNode* harvest = section.node.find(HarvestKey)) {
    rules.harvest = readWeatherHarvest(reader, *harvest);
  }
  return reader.finish(std::move(rules), section.file);
}

core::Result<WeatherEffectRules> readWeatherEffectRules(const ruleset::Ruleset& ruleset) {
  const ruleset::Section* section = ruleset.section(WeatherEffectsSection);
  if (section == nullptr) {
    return WeatherEffectRules{};
  }
  return readWeatherEffectRules(*section);
}

core::Result<void> checkWeatherEffectsSection(const ruleset::Section& section) {
  return readWeatherEffectRules(section).transform([](const WeatherEffectRules&) {});
}

std::vector<std::int32_t> specialtyPercents(const WeatherEffectRules& rules, WeatherKind kind,
                                            std::span<const std::string> specialties) {
  const BattleWeatherRow* row = rules.battleRow(kind);
  if (row == nullptr || row->changes.empty()) {
    return {};
  }
  std::vector<std::int32_t> percents(specialties.size(), 0);
  for (const SpecialtyChange& change : row->changes) {
    const auto found = std::ranges::find(specialties, change.specialty);
    if (found != specialties.end()) {
      percents[static_cast<std::size_t>(found - specialties.begin())] += change.percent;
    }
  }
  return percents;
}

} // namespace dwe::game::weather
