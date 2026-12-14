#include <CollectionsCup.hpp>
#include <YamlReader.hpp>

#include <array>
#include <utility>

#include "../CollectionsMessages.hpp"

namespace dwe::game::collections {

namespace {

using assets::YamlReader;
using core::YamlNode;

constexpr std::string_view TableText = "data/tournaments";
constexpr std::string_view TournamentsKey = "tournaments";
constexpr std::string_view IdKey = "id";
constexpr std::string_view IndexKey = "index";
constexpr std::string_view NameKey = "name";
constexpr std::string_view GradeKey = "grade";
constexpr std::string_view EntryKey = "entry";
constexpr std::string_view DaysKey = "days";
constexpr std::string_view BannerKey = "banner";
constexpr std::string_view ArenaKey = "arena";
constexpr std::string_view RivalsKey = "rivals";
constexpr std::string_view GameKey = "game";
constexpr std::string_view CurlingKey = "curling";
constexpr std::string_view StagesKey = "stages";
constexpr std::string_view AttributesKey = "attributes";
constexpr std::string_view SpecialtiesKey = "specialties";
constexpr std::string_view SpeciesKey = "species";
constexpr std::string_view ModeKey = "mode";
constexpr std::string_view TeamsKey = "teams";
constexpr std::string_view EveryDay = "every";
constexpr std::string_view CurlingGame = "curling";
constexpr std::string_view BattleGame = "battle";
constexpr std::string_view StageWhat = "stage";
constexpr std::string_view AttributeWhat = "attribute";
constexpr std::string_view SpecialtyWhat = "specialty";
constexpr std::string_view ModeWhat = "curling mode";
constexpr std::int32_t MinTeams = 2;
constexpr std::int32_t MaxTeams = 4;

using NameLookup = std::optional<std::int32_t> (*)(std::string_view);

std::vector<std::string> texts(YamlReader& reader, const YamlNode& node, std::string_view key) {
  std::vector<std::string> values;
  if (const YamlNode* list = node.find(key)) {
    for (const YamlNode& item : reader.sequence(*list, key)) {
      values.push_back(reader.text(item));
    }
  }
  return values;
}

std::string optionalText(YamlReader& reader, const YamlNode& node, std::string_view key,
                         std::string_view fallback = {}) {
  const YamlNode* value = node.find(key);
  return value != nullptr ? reader.text(*value) : std::string{fallback};
}

std::vector<std::int32_t> named(YamlReader& reader, const YamlNode& node, std::string_view key,
                                std::string_view what, NameLookup lookup) {
  std::vector<std::int32_t> numbers;
  for (const std::string& name : texts(reader, node, key)) {
    if (const auto number = lookup(name)) {
      numbers.push_back(*number);
    } else {
      reader.fail(node, core::formatMessage(messages::CupEntryNameUnknown, what, name));
    }
  }
  return numbers;
}

CupEntryRules readEntry(YamlReader& reader, const YamlNode& node) {
  CupEntryRules rules;
  if (!reader.expectKeys(node, messages::CupEntryText, {},
                         {StagesKey, AttributesKey, SpecialtiesKey, SpeciesKey})) {
    return rules;
  }
  rules.stages = named(reader, node, StagesKey, StageWhat, stageNumber);
  rules.attributes = named(reader, node, AttributesKey, AttributeWhat, attributeNumber);
  rules.specialties = named(reader, node, SpecialtiesKey, SpecialtyWhat, specialtyNumber);
  rules.species = texts(reader, node, SpeciesKey);
  return rules;
}

std::vector<std::int32_t> readDays(YamlReader& reader, const YamlNode& node, std::int32_t cycle) {
  std::vector<std::int32_t> days;
  if (node.isScalar() && node.text() == EveryDay) {
    for (std::int32_t day = 0; day < cycle; ++day) {
      days.push_back(day);
    }
    return days;
  }
  for (const YamlNode& item : reader.sequence(node, messages::CupDaysText)) {
    const auto day = reader.integer<std::int32_t>(item);
    if (day < 0 || day >= cycle) {
      reader.fail(item, core::formatMessage(messages::CupDayOutOfCycle, day));
    }
    days.push_back(day);
  }
  return days;
}

CurlingMode modeOf(YamlReader& reader, const YamlNode& node) {
  constexpr std::array<std::pair<std::string_view, CurlingMode>, 3> Modes{{
      {"singles", CurlingMode::Singles},
      {"doubles", CurlingMode::Doubles},
      {"free_for_all", CurlingMode::FreeForAll},
  }};
  const std::string name = reader.text(node);
  for (const auto& [modeName, mode] : Modes) {
    if (modeName == name) {
      return mode;
    }
  }
  reader.fail(node, core::formatMessage(messages::CupEntryNameUnknown, ModeWhat, name));
  return CurlingMode::Singles;
}

CurlingCupRules readCurling(YamlReader& reader, const YamlNode& node) {
  CurlingCupRules rules;
  if (!reader.expectKeys(node, CurlingKey, {ModeKey}, {TeamsKey, RivalsKey})) {
    return rules;
  }
  rules.mode = modeOf(reader, reader.field(node, ModeKey));
  rules.teams = reader.optionalInteger<std::int32_t>(node, TeamsKey).value_or(MinTeams);
  if (rules.teams < MinTeams || rules.teams > MaxTeams) {
    reader.fail(node, core::formatMessage(messages::CurlingTeamsOutOfRange, MinTeams, MaxTeams));
  }
  rules.rivals = texts(reader, node, RivalsKey);
  return rules;
}

void readExtras(YamlReader& reader, const YamlNode& node, std::int32_t cycle, CupDefinition& cup) {
  if (const YamlNode* entry = node.find(EntryKey)) {
    cup.entry = readEntry(reader, *entry);
  }
  if (const YamlNode* days = node.find(DaysKey)) {
    cup.days = readDays(reader, *days, cycle);
  }
  cup.banner = optionalText(reader, node, BannerKey);
  cup.arena = optionalText(reader, node, ArenaKey);
  cup.rivals = texts(reader, node, RivalsKey);
  const std::string game = optionalText(reader, node, GameKey, BattleGame);
  cup.game = game == CurlingGame ? CupGame::Curling : CupGame::Battle;
  if (game != CurlingGame && game != BattleGame) {
    reader.fail(node, core::formatMessage(messages::CupEntryNameUnknown, GameKey, game));
  }
  if (const YamlNode* curling = node.find(CurlingKey)) {
    cup.curling = readCurling(reader, *curling);
  }
}

} // namespace

core::Result<std::vector<CupDefinition>>
parseCupDefinitions(const YamlNode& document,
                    const std::set<std::string, std::less<>>& engineNumbered,
                    std::int32_t cycleDays) {
  YamlReader reader;
  std::vector<CupDefinition> cups;
  for (const YamlNode& node :
       reader.sequence(reader.field(document, TournamentsKey), TournamentsKey)) {
    CupDefinition cup;
    cup.id = optionalText(reader, node, IdKey);
    cup.name = optionalText(reader, node, NameKey);
    cup.grade = optionalText(reader, node, GradeKey);
    cup.index = reader.integer<std::int32_t>(reader.field(node, IndexKey));
    cup.added = engineNumbered.contains(cup.id);
    readExtras(reader, node, cycleDays, cup);
    cups.push_back(std::move(cup));
  }
  return reader.finish(std::move(cups), TableText);
}

} // namespace dwe::game::collections
