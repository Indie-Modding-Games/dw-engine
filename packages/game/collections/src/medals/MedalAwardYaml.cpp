#include <CollectionsMedalAward.hpp>
#include <YamlReader.hpp>

#include <algorithm>
#include <array>
#include <span>
#include <utility>

#include "../CollectionsMessages.hpp"

namespace dwe::game::collections {

namespace {

using assets::YamlReader;
using core::YamlNode;

constexpr std::string_view KindKey = "kind";
constexpr std::string_view FirstKey = "first";
constexpr std::string_view EndKey = "end";
constexpr std::string_view AtLeastKey = "at_least";
constexpr std::string_view ExactlyKey = "exactly";
constexpr std::string_view TriggerKey = "trigger";
constexpr std::string_view VariableKey = "variable";
constexpr std::string_view CupsKey = "cups";
constexpr std::string_view IsKey = "is";

enum class Shape : std::uint8_t { Range, Number, Stats, Variable, Trigger, Cups, Flag, Text };

struct KindName {
  std::string_view name;
  AwardKind kind;
  Shape shape;
};

constexpr std::array<KindName, 17> KindNames{{
    {.name = "moves_learned", .kind = AwardKind::MovesLearned, .shape = Shape::Range},
    {.name = "species_raised", .kind = AwardKind::SpeciesRaised, .shape = Shape::Range},
    {.name = "cards_held", .kind = AwardKind::CardsHeld, .shape = Shape::Range},
    {.name = "stats", .kind = AwardKind::Stats, .shape = Shape::Stats},
    {.name = "money", .kind = AwardKind::Money, .shape = Shape::Number},
    {.name = "year", .kind = AwardKind::Year, .shape = Shape::Number},
    {.name = "fish_caught", .kind = AwardKind::FishCaught, .shape = Shape::Number},
    {.name = "cups_won_count", .kind = AwardKind::CupsWonCount, .shape = Shape::Number},
    {.name = "tamer_level", .kind = AwardKind::TamerLevel, .shape = Shape::Number},
    {.name = "medals_held", .kind = AwardKind::MedalsHeld, .shape = Shape::Number},
    {.name = "story_variable", .kind = AwardKind::StoryVariable, .shape = Shape::Variable},
    {.name = "story_trigger", .kind = AwardKind::StoryTrigger, .shape = Shape::Trigger},
    {.name = "cups_won", .kind = AwardKind::CupsWon, .shape = Shape::Cups},
    {.name = "game_cleared", .kind = AwardKind::GameCleared, .shape = Shape::Flag},
    {.name = "difficulty", .kind = AwardKind::Difficulty, .shape = Shape::Text},
    {.name = "carer_level", .kind = AwardKind::CarerLevel, .shape = Shape::Number},
    {.name = "duel_cards", .kind = AwardKind::DuelCards, .shape = Shape::Number},
}};

constexpr std::array<std::string_view, AwardStatCount> StatKeys{"hp",      "mp",    "offense",
                                                                "defense", "speed", "brain"};

void readTest(YamlReader& reader, const YamlNode& node, NumberTest& test) {
  const bool exactly = node.find(ExactlyKey) != nullptr;
  if (exactly == (node.find(AtLeastKey) != nullptr)) {
    reader.fail(node, messages::AwardNeedsOneTest);
    return;
  }
  test.comparison = exactly ? Comparison::Exactly : Comparison::AtLeast;
  test.value = reader.integer<std::int64_t>(reader.field(node, exactly ? ExactlyKey : AtLeastKey));
}

void readStats(YamlReader& reader, const YamlNode& node, AwardCondition& condition) {
  NumberTest kind;
  const bool exactly = node.find(ExactlyKey) != nullptr;
  kind.comparison = exactly ? Comparison::Exactly : Comparison::AtLeast;
  const YamlNode* values = node.find(exactly ? ExactlyKey : AtLeastKey);
  if (values == nullptr || !reader.expectKeys(*values, messages::AwardStatsText, {},
                                              {StatKeys[0], StatKeys[1], StatKeys[2], StatKeys[3],
                                               StatKeys[4], StatKeys[5]})) {
    reader.fail(node, messages::AwardNeedsOneTest);
    return;
  }
  condition.statsComparison = kind.comparison;
  for (std::size_t at = 0; at < AwardStatCount; ++at) {
    condition.stats.at(at) = reader.optionalInteger<std::int64_t>(*values, StatKeys.at(at));
  }
}

void readShape(YamlReader& reader, const YamlNode& node, Shape shape, AwardCondition& condition) {
  switch (shape) {
  case Shape::Range:
    condition.first = reader.optionalInteger<std::int32_t>(node, FirstKey);
    condition.end = reader.optionalInteger<std::int32_t>(node, EndKey);
    condition.atLeast = reader.optionalInteger<std::int32_t>(node, AtLeastKey);
    return;
  case Shape::Number:
    readTest(reader, node, condition.test);
    return;
  case Shape::Stats:
    readStats(reader, node, condition);
    return;
  case Shape::Variable:
    condition.number = reader.integer<std::int32_t>(reader.field(node, VariableKey));
    readTest(reader, node, condition.test);
    return;
  case Shape::Trigger:
    condition.number = reader.integer<std::int32_t>(reader.field(node, TriggerKey));
    return;
  case Shape::Cups:
    for (const YamlNode& cup : reader.sequence(reader.field(node, CupsKey), CupsKey)) {
      condition.cups.push_back(reader.text(cup));
    }
    return;
  case Shape::Text:
    condition.difficulty = reader.text(reader.field(node, IsKey));
    return;
  case Shape::Flag:
    return;
  }
}

constexpr std::array<std::string_view, 4> RangeKeys{KindKey, FirstKey, EndKey, AtLeastKey};
constexpr std::array<std::string_view, 3> NumberKeys{KindKey, AtLeastKey, ExactlyKey};
constexpr std::array<std::string_view, 4> VariableKeys{KindKey, VariableKey, AtLeastKey,
                                                       ExactlyKey};
constexpr std::array<std::string_view, 2> TriggerKeys{KindKey, TriggerKey};
constexpr std::array<std::string_view, 2> CupsKeys{KindKey, CupsKey};
constexpr std::array<std::string_view, 2> TextKeys{KindKey, IsKey};
constexpr std::array<std::string_view, 1> FlagKeys{KindKey};

std::span<const std::string_view> keysOf(Shape shape) {
  switch (shape) {
  case Shape::Range:
    return RangeKeys;
  case Shape::Number:
  case Shape::Stats:
    return NumberKeys;
  case Shape::Variable:
    return VariableKeys;
  case Shape::Trigger:
    return TriggerKeys;
  case Shape::Cups:
    return CupsKeys;
  case Shape::Text:
    return TextKeys;
  case Shape::Flag:
    return FlagKeys;
  }
  return FlagKeys;
}

bool onlyKeys(YamlReader& reader, const YamlNode& node, std::span<const std::string_view> keys) {
  for (const core::YamlEntry& entry : node.entries()) {
    if (std::ranges::find(keys, std::string_view{entry.key}) == keys.end()) {
      reader.fail(entry.value, core::formatMessage(messages::AwardKeyUnknown, entry.key));
      return false;
    }
  }
  return true;
}

AwardCondition readCondition(YamlReader& reader, const YamlNode& node) {
  AwardCondition condition;
  const YamlNode* kindNode = node.isMapping() ? node.find(KindKey) : nullptr;
  const std::string name = kindNode != nullptr ? reader.text(*kindNode) : std::string{};
  const auto found = std::ranges::find(KindNames, name, &KindName::name);
  if (found == KindNames.end()) {
    reader.fail(node, core::formatMessage(messages::AwardKindUnknown, name));
    return condition;
  }
  condition.kind = found->kind;
  if (onlyKeys(reader, node, keysOf(found->shape))) {
    readShape(reader, node, found->shape, condition);
  }
  return condition;
}

} // namespace

std::string_view awardKindName(AwardKind kind) {
  const auto found = std::ranges::find(KindNames, kind, &KindName::kind);
  return found != KindNames.end() ? found->name : std::string_view{};
}

core::Result<AwardConditions> parseAwardConditions(const YamlNode& node, std::string_view context) {
  YamlReader reader;
  AwardConditions conditions;
  for (const YamlNode& item : reader.sequence(node, messages::AwardListText)) {
    conditions.push_back(readCondition(reader, item));
  }
  if (reader.ok() && conditions.empty()) {
    reader.fail(node, messages::AwardListEmpty);
  }
  return reader.finish(std::move(conditions), context);
}

} // namespace dwe::game::collections
