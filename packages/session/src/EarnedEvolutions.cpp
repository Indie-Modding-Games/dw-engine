#include <CoreMessage.hpp>
#include <CoreYaml.hpp>
#include <EarnedEvolutions.hpp>
#include <YamlReader.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <utility>

namespace dwe::session {

namespace {

using assets::YamlReader;
using core::YamlNode;

constexpr std::string_view SectionText = "the earned evolutions";
constexpr std::string_view EvolutionsKey = "evolutions";
constexpr std::string_view OnKey = "on";
constexpr std::string_view FromKey = "from";
constexpr std::string_view ChancePercentKey = "chance_percent";
constexpr std::string_view ToKey = "to";
constexpr std::string_view MinStatsKey = "min_stats";
// In the order of game::partner::AllStats, as the new game's stats.
constexpr std::array<std::string_view, game::partner::StatCount> StatKeys{
    "hp", "mp", "offense", "defense", "speed", "brain"};
constexpr std::string_view NotStat = "{}: a stat of zero or more";
constexpr std::string_view LostLifeName = "lost_life";
constexpr std::string_view UnknownTrigger = "{}: unknown trigger (lost_life)";
constexpr std::string_view NotPercent = "{}: a percent from 0 to 100";
constexpr std::int32_t PercentScale = 100;

// The least stats an evolution asks for (min_stats); a stat left out asks for nothing.
void readMinStats(YamlReader& reader, const YamlNode& least, game::partner::StatBlock& stats) {
  if (!reader.expectKeys(
          least, MinStatsKey, {},
          {StatKeys[0], StatKeys[1], StatKeys[2], StatKeys[3], StatKeys[4], StatKeys[5]})) {
    return;
  }
  for (std::size_t index = 0; index < StatKeys.size(); ++index) {
    if (const YamlNode* value = least.find(StatKeys.at(index))) {
      const auto number = reader.integer<std::int32_t>(*value);
      if (number < 0) {
        reader.fail(*value, core::formatMessage(NotStat, StatKeys.at(index)));
      }
      stats[game::partner::AllStats.at(index)] = number;
    }
  }
}

} // namespace

core::Result<std::vector<EarnedEvolution>> readEarnedEvolutions(const ruleset::Section& section) {
  YamlReader reader;
  std::vector<EarnedEvolution> rules;
  if (!reader.expectKeys(section.node, SectionText, {EvolutionsKey})) {
    return std::unexpected{reader.error(section.file)};
  }
  for (const YamlNode& node :
       reader.sequence(reader.field(section.node, EvolutionsKey), EvolutionsKey)) {
    if (!reader.expectKeys(node, EvolutionsKey, {OnKey, ChancePercentKey, ToKey},
                           {FromKey, MinStatsKey})) {
      break;
    }
    EarnedEvolution rule;
    const YamlNode& on = reader.field(node, OnKey);
    if (reader.text(on) != LostLifeName) {
      reader.fail(on, core::formatMessage(UnknownTrigger, OnKey));
    }
    const YamlNode& chance = reader.field(node, ChancePercentKey);
    rule.chancePercent = reader.integer<std::int32_t>(chance);
    if (rule.chancePercent < 0 || rule.chancePercent > PercentScale) {
      reader.fail(chance, core::formatMessage(NotPercent, ChancePercentKey));
    }
    rule.to = reader.text(reader.field(node, ToKey));
    if (const YamlNode* from = node.find(FromKey)) {
      for (const YamlNode& form : reader.sequence(*from, FromKey)) {
        rule.from.push_back(reader.text(form));
      }
    }
    if (const YamlNode* least = node.find(MinStatsKey)) {
      readMinStats(reader, *least, rule.minStats);
    }
    rules.push_back(std::move(rule));
  }
  return reader.finish(std::move(rules), section.file);
}

std::optional<std::string> earnedTarget(std::span<const EarnedEvolution> rules,
                                        EarnedTrigger trigger, std::string_view species,
                                        const game::partner::StatBlock& stats,
                                        ruleset::Random& random) {
  for (const EarnedEvolution& rule : rules) {
    const bool matches =
        rule.on == trigger && rule.to != species &&
        (rule.from.empty() || std::ranges::find(rule.from, species) != rule.from.end()) &&
        std::ranges::all_of(game::partner::AllStats, [&](game::partner::Stat stat) {
          return stats[stat] >= rule.minStats[stat];
        });
    if (matches && random.chance(rule.chancePercent)) {
      return rule.to;
    }
  }
  return std::nullopt;
}

core::Result<void> EarnedEvolutions::read(const ruleset::Ruleset& rules) {
  rules_.clear();
  if (const ruleset::Section* section = rules.section(EarnedEvolutionsSection)) {
    auto read = readEarnedEvolutions(*section);
    if (!read) {
      return std::unexpected{read.error()};
    }
    rules_ = std::move(*read);
  }
  return {};
}

} // namespace dwe::session
