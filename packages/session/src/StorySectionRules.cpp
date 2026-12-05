#include <CoreLog.hpp>
#include <SessionMessages.hpp>
#include <StoryLock.hpp>
#include <StorySectionRules.hpp>
#include <YamlReader.hpp>

#include <cstdint>
#include <limits>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace dwe::session {

using messages::formatMessage;

namespace {

constexpr std::string_view TicksPerFrameKey = "ticks_per_frame";
constexpr std::string_view VariableMaxKey = "variable_max";
constexpr std::string_view FrozenVariableKey = "frozen_variable";
constexpr std::string_view FrozenValueKey = "frozen_value";
constexpr std::string_view TalkFacingTriggerKey = "talk_facing_trigger";
constexpr std::string_view ShowNameVariableKey = "show_name_variable";
constexpr std::string_view ShowNameByEventKey = "show_name_by_event";
constexpr std::string_view ShowNameAlwaysKey = "show_name_always";
constexpr std::string_view ShowNameNeverKey = "show_name_never";
constexpr std::string_view CapacityKey = "capacity";
constexpr std::string_view ExtraTriggersKey = "extra_triggers";
constexpr std::string_view ExtraVariablesKey = "extra_variables";
constexpr std::string_view ExtraVariableMaxKey = "extra_variable_max";
constexpr std::string_view ExtraRaisedKey = "extra_raised";
constexpr std::string_view FirstTriggerKey = "first_trigger";
constexpr std::string_view SpeciesKey = "species";
constexpr std::string_view RoamingRaresKey = "roaming_rares";
constexpr std::string_view ScriptKey = "script";
constexpr std::string_view SectionKey = "section";
constexpr std::string_view VariableKey = "variable";
constexpr std::string_view HighestKey = "highest";
constexpr std::string_view HitsAtMostKey = "hits_at_most";
constexpr std::string_view PlayerOwnVariablesKey = "player_own_variables";
constexpr std::string_view PlayerOwnTriggersKey = "player_own_triggers";
constexpr std::string_view CoopGroupMapsKey = "coop_group_maps";
// An engine guard, not a rule: past a second per frame of the original the story would crawl.
constexpr std::int64_t MaxTicksPerFrame = 60;
// A story variable is one byte in the state and in saves (script.h:158: ScriptState.pstats).
constexpr std::int64_t MaxVariableMax = std::numeric_limits<std::uint8_t>::max();
// Engine guards on what a ruleset adds for mods: room for any story, small enough that a typo
// cannot make every save huge. An extra variable is a plain 32-bit integer from 0.
constexpr std::int64_t MaxExtraTriggers = 1 << 16;
constexpr std::int64_t MaxExtraVariables = 1 << 12;
constexpr std::int64_t MaxExtraVariableMax = std::numeric_limits<std::int32_t>::max();

// A number of the story state from the section: 0 to `count` - 1, or a value 0 to the byte's.
std::int64_t stateNumber(assets::YamlReader& reader, const core::YamlNode& root,
                         std::string_view key, std::int64_t count) {
  const core::YamlNode& node = reader.field(root, key);
  const auto value = reader.integer<std::int64_t>(node);
  if (reader.ok() && (value < 0 || value >= count)) {
    reader.fail(node, formatMessage(messages::StoryNumberOutside, key, value, count - 1));
  }
  return value;
}

// A whole number of the capacity from 0 to `highest`.
std::int64_t capacityNumber(assets::YamlReader& reader, const core::YamlNode& mapping,
                            std::string_view key, std::int64_t highest) {
  const core::YamlNode& node = reader.field(mapping, key);
  const auto value = reader.integer<std::int64_t>(node);
  if (reader.ok() && (value < 0 || value > highest)) {
    reader.fail(node, messages::formatMessage(messages::StoryNumberOutside, key, value, highest));
  }
  return value;
}

// The section's `capacity`, when it has one: extra triggers and variables, the extra variables'
// highest value and the extra raised range, which must lie in the extra triggers.
void readCapacity(assets::YamlReader& reader, const core::YamlNode& root,
                  StorySectionRules& rules) {
  const core::YamlNode* capacity = root.isMapping() ? root.find(CapacityKey) : nullptr;
  if (capacity == nullptr || !reader.ok()) {
    rules.rules.extraVariableMax = MaxExtraVariableMax;
    return;
  }
  if (!reader.expectKeys(
          *capacity, messages::StoryCapacityText,
          {ExtraTriggersKey, ExtraVariablesKey, ExtraVariableMaxKey, ExtraRaisedKey})) {
    return;
  }
  rules.capacity = {.extraTriggers = static_cast<std::int32_t>(
                        capacityNumber(reader, *capacity, ExtraTriggersKey, MaxExtraTriggers)),
                    .extraVariables = static_cast<std::int32_t>(
                        capacityNumber(reader, *capacity, ExtraVariablesKey, MaxExtraVariables))};
  rules.rules.extraVariableMax =
      capacityNumber(reader, *capacity, ExtraVariableMaxKey, MaxExtraVariableMax);
  const core::YamlNode& raised = reader.field(*capacity, ExtraRaisedKey);
  if (!reader.ok() ||
      !reader.expectKeys(raised, messages::StoryExtraRaisedText, {FirstTriggerKey, SpeciesKey})) {
    return;
  }
  const std::int64_t triggers = rules.capacity.triggers();
  const auto first = capacityNumber(reader, raised, FirstTriggerKey, triggers);
  const auto species = capacityNumber(reader, raised, SpeciesKey, MaxExtraTriggers);
  if (reader.ok() && species > 0 &&
      (first < game::story::BaseTriggerCount || first + species > triggers)) {
    reader.fail(raised, messages::formatMessage(messages::StoryExtraRaisedOutside, first,
                                                first + species - 1, game::story::BaseTriggerCount,
                                                triggers - 1));
  }
  rules.extraRaised = {.firstTrigger = static_cast<std::int32_t>(first),
                       .species = static_cast<std::int32_t>(species)};
}

std::vector<RoamingRareRoll> readRoamingRares(assets::YamlReader& reader,
                                              const core::YamlNode& root) {
  const core::YamlNode* list = root.isMapping() ? root.find(RoamingRaresKey) : nullptr;
  if (list == nullptr || !reader.ok()) {
    return {};
  }
  constexpr std::int64_t Sections = std::int64_t{std::numeric_limits<std::uint16_t>::max()} + 1;
  constexpr std::int64_t Values = MaxVariableMax + 1;
  std::vector<RoamingRareRoll> rolls;
  for (const core::YamlNode& item : reader.sequence(*list, messages::StoryRoamingRaresText)) {
    if (!reader.expectKeys(item, messages::StoryRoamingRareText,
                           {ScriptKey, SectionKey, VariableKey, HighestKey, HitsAtMostKey})) {
      break;
    }
    const auto script = static_cast<std::uint16_t>(stateNumber(reader, item, ScriptKey, Sections));
    const auto at = static_cast<std::uint16_t>(stateNumber(reader, item, SectionKey, Sections));
    const auto highest = stateNumber(reader, item, HighestKey, Values);
    rolls.push_back(
        {.section = {.script = script, .section = at},
         .variable = stateNumber(reader, item, VariableKey, game::story::BaseVariableCount),
         .highest = highest,
         .hitsAtMost = stateNumber(reader, item, HitsAtMostKey, highest + 1)});
  }
  return rolls;
}

std::vector<std::int32_t> readPlayerOwn(assets::YamlReader& reader, const core::YamlNode& root,
                                        std::string_view key, std::int32_t count) {
  const core::YamlNode* list = root.isMapping() ? root.find(key) : nullptr;
  if (list == nullptr || !reader.ok()) {
    return {};
  }
  std::vector<std::int32_t> numbers;
  for (const core::YamlNode& item : reader.sequence(*list, key)) {
    const auto value = reader.integer<std::int64_t>(item);
    if (reader.ok() && (value < 0 || value >= count)) {
      reader.fail(item, formatMessage(messages::StoryNumberOutside, key, value, count - 1));
    }
    numbers.push_back(static_cast<std::int32_t>(value));
  }
  return numbers;
}

std::vector<std::string> readGroupMaps(assets::YamlReader& reader, const core::YamlNode& root) {
  const core::YamlNode* list = root.isMapping() ? root.find(CoopGroupMapsKey) : nullptr;
  if (list == nullptr || !reader.ok()) {
    return {};
  }
  std::vector<std::string> patterns;
  for (const core::YamlNode& item : reader.sequence(*list, CoopGroupMapsKey)) {
    std::string pattern = reader.ok() ? reader.text(item) : std::string{};
    const auto wildcard = pattern.find(MapPatternWildcard);
    if (reader.ok() &&
        (pattern.empty() || (wildcard != std::string::npos && wildcard + 1 != pattern.size()))) {
      reader.fail(item, formatMessage(messages::StoryLockBadPattern, pattern));
    }
    patterns.push_back(std::move(pattern));
  }
  return patterns;
}

game::story::StoryFlowRules readFlow(assets::YamlReader& reader, const core::YamlNode& root) {
  constexpr std::int64_t Variables = game::story::BaseVariableCount;
  constexpr std::int64_t Values = MaxVariableMax + 1;
  return {.frozenVariable = stateNumber(reader, root, FrozenVariableKey, Variables),
          .frozenValue = stateNumber(reader, root, FrozenValueKey, Values),
          .talkFacingTrigger =
              stateNumber(reader, root, TalkFacingTriggerKey, game::story::BaseTriggerCount),
          .showNameVariable = stateNumber(reader, root, ShowNameVariableKey, Variables),
          .showNameByEvent = stateNumber(reader, root, ShowNameByEventKey, Values),
          .showNameAlways = stateNumber(reader, root, ShowNameAlwaysKey, Values),
          .showNameNever = stateNumber(reader, root, ShowNameNeverKey, Values)};
}

} // namespace

core::Result<StorySectionRules> readStoryRules(const ruleset::Section& section) {
  assets::YamlReader reader;
  const core::YamlNode& root = section.node;
  if (!reader.expectKeys(root, messages::StorySectionText,
                         {TicksPerFrameKey, VariableMaxKey, FrozenVariableKey, FrozenValueKey,
                          TalkFacingTriggerKey, ShowNameVariableKey, ShowNameByEventKey,
                          ShowNameAlwaysKey, ShowNameNeverKey},
                         {CapacityKey, RoamingRaresKey, PlayerOwnVariablesKey, PlayerOwnTriggersKey,
                          CoopGroupMapsKey})) {
    return std::unexpected{reader.error(section.file)};
  }
  const core::YamlNode& ticksNode = reader.field(root, TicksPerFrameKey);
  const auto ticks = reader.integer<std::int64_t>(ticksNode);
  if (reader.ok() && (ticks < 1 || ticks > MaxTicksPerFrame)) {
    reader.fail(ticksNode, formatMessage(messages::StoryTicksPerFrame, ticks, MaxTicksPerFrame));
  }
  const core::YamlNode& maxNode = reader.field(root, VariableMaxKey);
  const auto variableMax = reader.integer<std::int64_t>(maxNode);
  if (reader.ok() && (variableMax < 1 || variableMax > MaxVariableMax)) {
    reader.fail(maxNode, formatMessage(messages::StoryVariableMax, variableMax, MaxVariableMax));
  }
  const game::story::StoryFlowRules flow = readFlow(reader, root);
  StorySectionRules rules{.ticksPerFrame = static_cast<std::uint32_t>(ticks),
                          .rules = {.variableMax = variableMax},
                          .flow = flow,
                          .capacity = {},
                          .extraRaised = {},
                          .roamingRares = readRoamingRares(reader, root),
                          .playerOwnVariables = readPlayerOwn(reader, root, PlayerOwnVariablesKey,
                                                              game::story::BaseVariableCount),
                          .playerOwnTriggers = readPlayerOwn(reader, root, PlayerOwnTriggersKey,
                                                             game::story::BaseTriggerCount),
                          .coopGroupMaps = readGroupMaps(reader, root)};
  readCapacity(reader, root, rules);
  return reader.finish(rules, section.file);
}

} // namespace dwe::session
