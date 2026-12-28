#include <CityAdapter.hpp>
#include <CoreLog.hpp>
#include <CoreYaml.hpp>
#include <SectionRules.hpp>
#include <SessionConstants.hpp>
#include <StoryAdapter.hpp>
#include <StoryPackState.hpp>
#include <YamlReader.hpp>

#include <algorithm>
#include <format>
#include <limits>
#include <string>
#include <utility>

#include "progress_messages.hpp"

namespace dwe::session {

namespace {

using assets::YamlReader;
using core::YamlNode;

constexpr std::string_view ProsperityKey = "prosperity";
constexpr std::string_view ClearedMapKey = "cleared_map";
constexpr std::string_view PointsVariableKey = "points_variable";
constexpr std::string_view RecruitTriggerKey = "recruit_trigger";
constexpr std::string_view FirstSpeciesKey = "first_species";
constexpr std::string_view EndSpeciesKey = "end_species";
constexpr std::string_view MinLevelKey = "min_level";
constexpr std::string_view LevelOffsetKey = "level_offset";
constexpr std::string_view OnePointKey = "one_point_species";
constexpr std::string_view CupVariableKey = "cup_variable";
constexpr std::string_view NoCupFromKey = "no_cup_from";
constexpr std::string_view RegistrationKey = "registration_triggers";
constexpr std::string_view TriggersKey = "triggers";
constexpr std::string_view ModeKey = "mode";
constexpr std::string_view RosterMode = "roster";
constexpr std::string_view ResidentsKey = "residents";
constexpr std::string_view PointsKey = "points";
constexpr std::int32_t BaseVariableMax = 255;

bool rosterMode(const YamlNode& node) {
  const YamlNode* mode = node.isMapping() ? node.find(ModeKey) : nullptr;
  return mode != nullptr && mode->isScalar() && mode->text() == RosterMode;
}

void readResidents(YamlReader& reader, const YamlNode& node,
                   std::vector<RosterResident>& residents) {
  for (const YamlNode& resident : reader.sequence(reader.field(node, ResidentsKey), ResidentsKey)) {
    if (!reader.expectKeys(resident, "a resident", {SpeciesKey, PointsKey})) {
      break;
    }
    residents.push_back(
        {.species = reader.text(reader.field(resident, SpeciesKey)),
         .points = reader.integer<std::int32_t>(reader.field(resident, PointsKey))});
  }
}

game::story::ProsperityRules readRosterProsperity(YamlReader& reader, const YamlNode& node,
                                                  std::vector<RosterResident>& roster) {
  if (!reader.expectKeys(node, progress_messages::ProsperityText,
                         {ModeKey, PointsVariableKey, ResidentsKey},
                         {CupVariableKey, NoCupFromKey, RegistrationKey})) {
    return {};
  }
  readResidents(reader, node, roster);
  game::story::ProsperityRules rules;
  rules.pointsVariable = reader.integer<std::int32_t>(reader.field(node, PointsVariableKey));
  rules.cupVariable = reader.optionalInteger<std::int32_t>(node, CupVariableKey).value_or(0);
  rules.noCupFrom = reader.optionalInteger<std::int32_t>(node, NoCupFromKey).value_or(0);
  if (node.find(RegistrationKey) != nullptr) {
    rules.registrationTriggers = assets::integers<std::int32_t>(reader, node, RegistrationKey);
  }
  return rules;
}

game::story::ProsperityRules readProsperity(YamlReader& reader, const YamlNode& node,
                                            std::vector<RosterResident>& packResidents) {
  if (!reader.expectKeys(node, progress_messages::ProsperityText,
                         {PointsVariableKey, RecruitTriggerKey, FirstSpeciesKey, EndSpeciesKey,
                          MinLevelKey, LevelOffsetKey, OnePointKey, CupVariableKey, NoCupFromKey,
                          RegistrationKey},
                         {ResidentsKey})) {
    return {};
  }
  if (node.find(ResidentsKey) != nullptr) {
    readResidents(reader, node, packResidents);
  }
  const auto integer = [&](std::string_view key) {
    return reader.integer<std::int32_t>(reader.field(node, key));
  };
  return {.pointsVariable = integer(PointsVariableKey),
          .recruitTrigger = integer(RecruitTriggerKey),
          .firstSpecies = integer(FirstSpeciesKey),
          .endSpecies = integer(EndSpeciesKey),
          .minLevel = integer(MinLevelKey),
          .levelOffset = integer(LevelOffsetKey),
          .onePointSpecies = assets::integers<std::int32_t>(reader, node, OnePointKey),
          .cupVariable = integer(CupVariableKey),
          .noCupFrom = integer(NoCupFromKey),
          .registrationTriggers = assets::integers<std::int32_t>(reader, node, RegistrationKey)};
}

std::int64_t pointsOf(const std::vector<game::story::CityResident>& residents) {
  std::int64_t points = 0;
  for (const game::story::CityResident& resident : residents) {
    if (resident.recruited) {
      points += resident.points;
    }
  }
  return points;
}

// A species in the rules' range of numbers joins by its recruit trigger; nothing without a range.
std::optional<std::int32_t> recruitTriggerOf(const std::optional<CityRules>& rules,
                                             const assets::DigimonTable* table,
                                             std::string_view species) {
  if (!rules || rules->roster) {
    return std::nullopt;
  }
  const assets::DigimonRow* row = table != nullptr ? table->find(species) : nullptr;
  const game::story::ProsperityRules& prosperity = rules->prosperity;
  if (row == nullptr || row->index < prosperity.firstSpecies ||
      row->index >= prosperity.endSpecies) {
    return std::nullopt;
  }
  return prosperity.recruitTrigger + row->index;
}

} // namespace

core::Result<CityRules> readCityRules(const ruleset::Section& section) {
  YamlReader reader;
  const YamlNode& root = section.node;
  if (!reader.expectKeys(root, progress_messages::CitySectionText,
                         {ProsperityKey, ClearedMapKey})) {
    return std::unexpected{reader.error(section.file)};
  }
  CityRules rules;
  const YamlNode& prosperity = reader.field(root, ProsperityKey);
  if (rosterMode(prosperity)) {
    rules.prosperity = readRosterProsperity(reader, prosperity, rules.roster.emplace());
  } else {
    rules.prosperity = readProsperity(reader, prosperity, rules.packResidents);
  }
  for (const YamlNode& choice : reader.sequence(reader.field(root, ClearedMapKey), ClearedMapKey)) {
    if (!reader.expectKeys(choice, progress_messages::ClearedMapText, {TriggersKey, MapKey})) {
      break;
    }
    rules.clearedMap.push_back(
        {.triggers = assets::integers<std::int32_t>(reader, choice, TriggersKey),
         .map = reader.integer<std::int32_t>(reader.field(choice, MapKey))});
  }
  return reader.finish(std::move(rules), section.file);
}

CityAdapter::CityAdapter(StoryAdapter& story) : story_{&story} {}

ruleset::SectionChecks CityAdapter::sectionChecks() const {
  return {{std::string{CitySection}, checkWith(readCityRules)}};
}

core::Result<void> CityAdapter::readRules(const ruleset::Ruleset& rules) {
  rules_.reset();
  levels_.clear();
  const ruleset::Section* section = rules.section(CitySection);
  if (section == nullptr) {
    core::logDebug("[port:city] the ruleset has no city section: the prosperity is the scripts'");
    return {};
  }
  auto read = readCityRules(*section);
  if (!read) {
    return std::unexpected{read.error()};
  }
  rules_ = std::move(*read);
  if (const assets::DigimonTable* table = story_->newGame().digimonTable()) {
    for (const assets::DigimonRow& row : table->digimon) {
      levels_.emplace(row.index, row.level);
    }
  }
  return {};
}

core::Result<void> CityAdapter::startNewGame(GameSession& /*session*/) {
  recalculate();
  return {};
}

void CityAdapter::beforeSave(GameSession& /*session*/) {
  recalculate();
}

void CityAdapter::afterLoad(GameSession& /*session*/) {
  recalculate();
}

void CityAdapter::recalculate() {
  if (!rules_) {
    return;
  }
  if (rules_->roster) {
    writePoints(pointsOf(listedResidents(*rules_->roster)));
    return;
  }
  auto points = game::story::recalculateProsperity(
      story_->state(), rules_->prosperity, [this](auto species) { return levelOf(species); });
  if (!points) {
    core::logWarning(
        "{}", core::formatMessage(progress_messages::ProsperityFailed, points.error().message));
    return;
  }
  if (!rules_->packResidents.empty()) {
    writePoints(*points + pointsOf(listedResidents(rules_->packResidents)));
  }
}

std::int32_t CityAdapter::levelOf(std::int32_t species) const {
  const auto found = levels_.find(species);
  return found == levels_.end() ? 0 : found->second;
}

std::vector<game::story::CityResident> CityAdapter::residents() const {
  if (!rules_) {
    return {};
  }
  if (rules_->roster) {
    return listedResidents(*rules_->roster);
  }
  auto residents = game::story::cityResidents(story_->state(), rules_->prosperity,
                                              [this](auto species) { return levelOf(species); });
  if (!residents) {
    core::logWarning(
        "{}", core::formatMessage(progress_messages::ResidentsFailed, residents.error().message));
    return {};
  }
  residents->append_range(listedResidents(rules_->packResidents));
  return std::move(*residents);
}

std::optional<std::int32_t> CityAdapter::prosperity() const {
  if (!rules_) {
    return std::nullopt;
  }
  auto points = story_->state().variable(rules_->prosperity.pointsVariable);
  if (!points) {
    return std::nullopt;
  }
  return *points;
}

std::optional<std::int32_t> CityAdapter::clearedMap() const {
  if (!rules_) {
    return std::nullopt;
  }
  auto map = game::story::clearedCityMap(story_->state(), rules_->clearedMap);
  if (!map) {
    core::logWarning("{}",
                     core::formatMessage(progress_messages::ClearedMapFailed, map.error().message));
    return std::nullopt;
  }
  core::logDebug("[port:city] getFileCityTopMap (map.c:5592): screen {}", *map);
  return *map;
}

bool CityAdapter::recruited(std::string_view species) const {
  if (const auto trigger = recruitTriggerOf(rules_, story_->newGame().digimonTable(), species)) {
    const auto set = story_->state().trigger(*trigger);
    return set && *set;
  }
  return packState_ != nullptr && packState_->recruited(species);
}

core::Result<void> CityAdapter::setRecruited(std::string_view species, bool recruited) {
  if (const auto trigger = recruitTriggerOf(rules_, story_->newGame().digimonTable(), species)) {
    return story_->state().setTrigger(*trigger, recruited);
  }
  if (packState_ == nullptr) {
    return core::fail(std::format("no state keeps the recruit of '{}'", species));
  }
  packState_->setRecruited(species, recruited);
  if (rules_ && rules_->roster) {
    writePoints(pointsOf(listedResidents(*rules_->roster)));
  }
  return {};
}

std::vector<game::story::CityResident>
CityAdapter::listedResidents(const std::vector<RosterResident>& listed) const {
  std::vector<game::story::CityResident> residents;
  const assets::DigimonTable* table = story_->newGame().digimonTable();
  for (const RosterResident& resident : listed) {
    const assets::DigimonRow* row = table != nullptr ? table->find(resident.species) : nullptr;
    residents.push_back({.species = row != nullptr ? row->index : 0,
                         .level = row != nullptr ? row->level : 0,
                         .points = resident.points,
                         .recruited = recruited(resident.species),
                         .id = resident.species});
  }
  return residents;
}

void CityAdapter::writePoints(std::int64_t points) {
  const game::story::ProsperityRules& rules = rules_->prosperity;
  const std::int64_t most = rules.pointsVariable < game::story::BaseVariableCount
                                ? BaseVariableMax
                                : std::numeric_limits<std::int32_t>::max();
  const auto value = static_cast<std::int32_t>(std::clamp<std::int64_t>(points, 0, most));
  game::story::StoryState& state = story_->state();
  auto written = state.setVariable(rules.pointsVariable, value);
  if (written) {
    written = game::story::clearUnenteredCup(state, rules);
  }
  if (!written) {
    core::logWarning(
        "{}", core::formatMessage(progress_messages::ProsperityFailed, written.error().message));
    return;
  }
  core::logDebug("[city] prosperity with the listed residents: {} points", value);
}

} // namespace dwe::session
