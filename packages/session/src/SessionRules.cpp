#include <SectionRules.hpp>
#include <SessionMessages.hpp>
#include <SessionRules.hpp>
#include <SessionYamlFields.hpp>
#include <YamlReader.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <utility>

namespace dwe::session {

namespace {

using assets::YamlReader;
using core::YamlNode;
using game::partner::Stat;
using messages::formatMessage;

constexpr std::string_view PartnerKey = "partner";
constexpr std::string_view StatsKey = "stats";
constexpr std::string_view TamerLevelKey = "tamer_level";
constexpr std::string_view PlusKeepsKey = "plus_keeps";
constexpr std::string_view LevelMinKey = "level_min";
constexpr std::string_view LevelMaxKey = "level_max";
constexpr std::string_view EvolutionLevelGainKey = "evolution_level_gain";

// The keys of the stats, in the order of game::partner::AllStats.
constexpr std::array<std::string_view, game::partner::StatCount> StatKeys{
    "hp", "mp", "offense", "defense", "speed", "brain"};

game::partner::StatBlock readStats(YamlReader& reader, const YamlNode& node) {
  game::partner::StatBlock stats;
  if (!reader.expectKeys(
          node, messages::StatsText,
          {StatKeys[0], StatKeys[1], StatKeys[2], StatKeys[3], StatKeys[4], StatKeys[5]})) {
    return stats;
  }
  for (std::size_t index = 0; index < StatKeys.size(); ++index) {
    stats[game::partner::AllStats[index]] = nonNegativeField(reader, node, StatKeys[index]);
  }
  return stats;
}

struct PlusKeep {
  std::string_view key;
  bool NewGamePlusKeeps::* kept;
};

constexpr std::array PlusKeepKeys{
    PlusKeep{.key = "chart", .kept = &NewGamePlusKeeps::chart},
    PlusKeep{.key = "medals", .kept = &NewGamePlusKeeps::medals},
    PlusKeep{.key = "cards", .kept = &NewGamePlusKeeps::cards},
    PlusKeep{.key = "techniques", .kept = &NewGamePlusKeeps::techniques},
    PlusKeep{.key = "tamer_level", .kept = &NewGamePlusKeeps::tamerLevel},
    PlusKeep{.key = "look", .kept = &NewGamePlusKeeps::look}};

NewGamePlusKeeps readPlusKeeps(YamlReader& reader, const YamlNode* node) {
  NewGamePlusKeeps keeps;
  if (node == nullptr) {
    return keeps;
  }
  for (const PlusKeep& keep : PlusKeepKeys) {
    keeps.*keep.kept = false;
  }
  for (const YamlNode& entry : reader.sequence(*node, PlusKeepsKey)) {
    const std::string name = reader.text(entry);
    const auto found = std::ranges::find(PlusKeepKeys, name, &PlusKeep::key);
    if (found == PlusKeepKeys.end()) {
      reader.fail(entry, "plus_keeps names chart, medals, cards, techniques, tamer_level or look");
      continue;
    }
    keeps.*found->kept = true;
  }
  return keeps;
}

core::Result<void> checkStartLevel(const SessionRules& rules) {
  if (rules.newGame.tamerLevel < rules.tamer.levelMin ||
      rules.newGame.tamerLevel > rules.tamer.levelMax) {
    return core::fail(formatMessage(messages::StartLevelOutside, rules.newGame.tamerLevel,
                                    rules.tamer.levelMin, rules.tamer.levelMax));
  }
  return {};
}

} // namespace

core::Result<NewGameRules> readNewGameRules(const ruleset::Section& section) {
  YamlReader reader;
  const YamlNode& root = section.node;
  if (!reader.expectKeys(root, messages::NewGameSectionText, {PartnerKey, StatsKey, TamerLevelKey},
                         {PlusKeepsKey})) {
    return std::unexpected{reader.error(section.file)};
  }
  NewGameRules rules;
  const YamlNode& partner = reader.field(root, PartnerKey);
  rules.partner = reader.ok() ? reader.text(partner) : std::string{};
  rules.stats = readStats(reader, reader.field(root, StatsKey));
  rules.tamerLevel = nonNegativeField(reader, root, TamerLevelKey);
  rules.plusKeeps = readPlusKeeps(reader, root.find(PlusKeepsKey));
  return reader.finish(std::move(rules), section.file);
}

core::Result<TamerRules> readTamerRules(const ruleset::Section& section) {
  YamlReader reader;
  const YamlNode& root = section.node;
  if (!reader.expectKeys(root, messages::TamerSectionText,
                         {LevelMinKey, LevelMaxKey, EvolutionLevelGainKey})) {
    return std::unexpected{reader.error(section.file)};
  }
  const TamerRules rules{.levelMin = nonNegativeField(reader, root, LevelMinKey),
                         .levelMax = nonNegativeField(reader, root, LevelMaxKey),
                         .evolutionLevelGain =
                             nonNegativeField(reader, root, EvolutionLevelGainKey)};
  if (reader.ok() && rules.levelMin > rules.levelMax) {
    reader.fail(root, formatMessage(messages::LevelLimitsReversed, rules.levelMin, rules.levelMax));
  }
  return reader.finish(rules, section.file);
}

core::Result<SessionRules> readSessionRules(const ruleset::Ruleset& ruleset) {
  auto newGameSection = ruleset.requireSection(NewGameSection);
  if (!newGameSection) {
    return std::unexpected{newGameSection.error()};
  }
  auto tamerSection = ruleset.requireSection(TamerSection);
  if (!tamerSection) {
    return std::unexpected{tamerSection.error()};
  }
  auto newGame = readNewGameRules(**newGameSection);
  if (!newGame) {
    return std::unexpected{newGame.error()};
  }
  auto tamer = readTamerRules(**tamerSection);
  if (!tamer) {
    return std::unexpected{tamer.error()};
  }
  auto perks = ruleset::readTamerPerkRules(ruleset);
  if (!perks) {
    return std::unexpected{perks.error()};
  }
  SessionRules rules{.newGame = std::move(*newGame), .tamer = *tamer, .perks = std::move(*perks)};
  if (auto checked = checkStartLevel(rules); !checked) {
    return core::fail(
        formatMessage(messages::InFile, (*newGameSection)->file, checked.error().message));
  }
  return rules;
}

ruleset::SectionChecks sessionSectionChecks() {
  return {
      {std::string{NewGameSection}, checkWith(readNewGameRules)},
      {std::string{TamerSection}, checkWith(readTamerRules)},
      {std::string{ruleset::TamerPerksSection}, ruleset::checkTamerPerksSection},
  };
}

} // namespace dwe::session
