#include <CoreMessage.hpp>
#include <CoreYaml.hpp>
#include <TamerPerks.hpp>
#include <YamlReader.hpp>

#include <algorithm>
#include <cstddef>
#include <string>
#include <utility>

namespace dwe::ruleset {

namespace {

using assets::YamlReader;
using core::YamlNode;

constexpr std::string_view LevelsKey = "levels";
constexpr std::string_view PerkLevelKey = "level";

PerkLevel readLevel(YamlReader& reader, const YamlNode& node) {
  PerkLevel level;
  if (!node.isMapping()) {
    reader.fail(node, "a perk level must be a mapping");
    return level;
  }
  for (const core::YamlEntry& entry : node.entries()) {
    if (entry.key != PerkLevelKey &&
        !std::ranges::contains(PerkKnobList, std::string_view{entry.key}, &PerkKnob::key)) {
      reader.fail(entry.value, core::formatMessage("unknown perk '{}'", entry.key));
    }
  }
  level.level = reader.integer<std::int32_t>(reader.field(node, PerkLevelKey));
  if (reader.ok() && (level.level < 1 || level.level > HighestPerkLevel)) {
    reader.fail(*node.find(PerkLevelKey),
                core::formatMessage("level must be from 1 to {}", HighestPerkLevel));
  }
  for (std::size_t index = 0; index < PerkKnobList.size(); ++index) {
    level.knobs[index] = reader.optionalInteger<std::int32_t>(node, PerkKnobList[index].key);
  }
  return level;
}

} // namespace

PerkKnobs TamerPerkRules::at(std::int32_t tamerLevel) const {
  PerkKnobs knobs;
  for (const PerkLevel& level : levels) {
    if (level.level > tamerLevel) {
      break;
    }
    for (std::size_t index = 0; index < PerkKnobList.size(); ++index) {
      if (level.knobs[index]) {
        knobs.*(PerkKnobList[index].field) = *level.knobs[index];
      }
    }
  }
  return knobs;
}

core::Result<TamerPerkRules> readTamerPerkRules(const Section& section) {
  YamlReader reader;
  TamerPerkRules rules;
  if (!reader.expectKeys(section.node, TamerPerksSection, {LevelsKey})) {
    return std::unexpected{reader.error(section.file)};
  }
  for (const YamlNode& item : reader.sequence(reader.field(section.node, LevelsKey), LevelsKey)) {
    PerkLevel level = readLevel(reader, item);
    if (reader.ok() && std::ranges::contains(rules.levels, level.level, &PerkLevel::level)) {
      reader.fail(item, core::formatMessage("level {} is listed twice", level.level));
    }
    rules.levels.push_back(level);
  }
  std::ranges::sort(rules.levels, {}, &PerkLevel::level);
  return reader.finish(std::move(rules), section.file);
}

core::Result<TamerPerkRules> readTamerPerkRules(const Ruleset& ruleset) {
  const Section* section = ruleset.section(TamerPerksSection);
  if (section == nullptr) {
    return TamerPerkRules{};
  }
  return readTamerPerkRules(*section);
}

core::Result<void> checkTamerPerksSection(const Section& section) {
  return readTamerPerkRules(section).transform([](const TamerPerkRules&) {});
}

} // namespace dwe::ruleset
