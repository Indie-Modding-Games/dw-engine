#include <OriginalIndex.hpp>
#include <dwe/assets/virtual_file_system.hpp>
#include <dwe/assets/yaml_reader.hpp>
#include <dwe/core/assert.hpp>
#include <dwe/core/log.hpp>
#include <dwe/game/evolution/tables.hpp>
#include <dwe/game/field/rules.hpp>
#include <dwe/game/field/script_warps.hpp>
#include <dwe/game/story/story_state_yaml.hpp>
#include <dwe/ruleset/random.hpp>
#include <dwe/script/script_vm.hpp>
#include <dwe/session/game_session.hpp>
#include <dwe/session/messages.hpp>
#include <dwe/session/session_music.hpp>
#include <dwe/session/story_adapter.hpp>
#include <dwe/session/story_lock.hpp>
#include <dwe/session/story_music_api.hpp>

#include <algorithm>
#include <cstdint>
#include <limits>
#include <set>
#include <utility>
#include <vector>

#include "StoryOriginalSpecies.hpp"

namespace dwe::session {

using messages::formatMessage;

namespace {

bool isRaisedTrigger(std::int32_t trigger) {
  return trigger >= FirstRaisedTrigger && trigger < FirstRaisedTrigger + RaisedSpeciesLimit;
}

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

// loadSavegame copies back only the saved variables (main_menu.c:5058) and leaves the others as
// they were in memory. The engine starts them at 0, as a freshly started original holds them
// (script_interp.c:2208: initializeScripts), so a load is the same whatever was played before: an
// optional improvement. false keeps the original's carry-over.
constexpr bool ResetUnsavedVariablesOnLoad = true;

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

bool sameFlow(const game::story::StoryFlowRules& a, const game::story::StoryFlowRules& b) {
  return a.frozenVariable == b.frozenVariable && a.frozenValue == b.frozenValue &&
         a.talkFacingTrigger == b.talkFacingTrigger && a.showNameVariable == b.showNameVariable &&
         a.showNameByEvent == b.showNameByEvent && a.showNameAlways == b.showNameAlways &&
         a.showNameNever == b.showNameNever;
}

// A trigger or variable number the state can hold; any other becomes -1, which it refuses.
std::int32_t stateIndex(std::int64_t index) {
  return std::in_range<std::int32_t>(index) ? static_cast<std::int32_t>(index) : -1;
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
  constexpr std::int64_t Variables = game::story::BaseVariableCount;
  constexpr std::int64_t Values = MaxVariableMax + 1;
  const game::story::StoryFlowRules flow{
      .frozenVariable = stateNumber(reader, root, FrozenVariableKey, Variables),
      .frozenValue = stateNumber(reader, root, FrozenValueKey, Values),
      .talkFacingTrigger =
          stateNumber(reader, root, TalkFacingTriggerKey, game::story::BaseTriggerCount),
      .showNameVariable = stateNumber(reader, root, ShowNameVariableKey, Variables),
      .showNameByEvent = stateNumber(reader, root, ShowNameByEventKey, Values),
      .showNameAlways = stateNumber(reader, root, ShowNameAlwaysKey, Values),
      .showNameNever = stateNumber(reader, root, ShowNameNeverKey, Values)};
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

// The story orders' view of the adapter's state (script_interp.c: isTriggerSet, setTrigger,
// unsetTrigger, readPStat and writePStat).
class StoryAdapter::StatePort final : public game::story::StoryStatePort {
public:
  explicit StatePort(game::story::StoryState& state) : state_(&state) {}

  [[nodiscard]] std::int64_t triggerCount() const override { return state_->triggerCount(); }
  [[nodiscard]] std::int64_t variableCount() const override { return state_->variableCount(); }

  [[nodiscard]] core::Result<bool> trigger(std::int64_t trigger) const override {
    return state_->trigger(stateIndex(trigger));
  }

  core::Result<void> setTrigger(std::int64_t trigger, bool set) override {
    core::logDebug("[port:story] {} (script_interp.c:{}): trigger {}",
                   set ? "setTrigger" : "unsetTrigger", set ? 2430 : 2441, trigger);
    return state_->setTrigger(stateIndex(trigger), set);
  }

  [[nodiscard]] core::Result<std::int64_t> variable(std::int64_t variable) const override {
    const auto value = state_->variable(stateIndex(variable));
    if (!value) {
      return std::unexpected{value.error()};
    }
    return std::int64_t{*value};
  }

  core::Result<void> setVariable(std::int64_t variable, std::int64_t value) override {
    // StoryOrders keeps a value within its variable's range: a byte for the base set, at most a
    // 32-bit integer for the extra variables.
    DWE_ASSERT(std::in_range<std::int32_t>(value));
    core::logDebug("[port:story] writePStat (script_interp.c:2775): variable {} = {}", variable,
                   value);
    return state_->setVariable(stateIndex(variable), static_cast<std::int32_t>(value));
  }

private:
  game::story::StoryState* state_;
};

// The session's random numbers as the original's rand() gave them, 0 to 0x7FFF (math.c:5:
// randomLimit draws from it). Bound to the session at each tick, the only time scripts run.
class StoryAdapter::RandomPort final : public game::story::StoryRandomPort {
public:
  void bind(ruleset::Random& source) { source_ = &source; }

  std::int64_t next() override {
    DWE_ASSERT(source_ != nullptr);
    // The high bits of the session's generator are its best ones.
    constexpr std::uint32_t DroppedBits = 17;
    const auto drawn = std::int64_t{source_->next() >> DroppedBits};
    core::logDebug("[port:story] rand (math.c:5): {}", drawn);
    return drawn;
  }

private:
  ruleset::Random* source_ = nullptr;
};

class StoryAdapter::RollPort final : public game::story::StoryRollPort {
public:
  explicit RollPort(const StoryAdapter& adapter) : adapter_{&adapter} {}

  [[nodiscard]] std::optional<game::story::TunedRoll> tuned(std::int64_t variable,
                                                            std::int64_t highest) const override {
    const std::optional<std::int32_t> percent = adapter_->roamingRareChance_;
    if (!percent || !adapter_->runner_) {
      return std::nullopt;
    }
    const std::vector<game::story::SectionRef> running = adapter_->runner_->runningSections();
    if (running.empty()) {
      return std::nullopt;
    }
    const auto roll =
        std::ranges::find_if(adapter_->roamingRares_, [&](const RoamingRareRoll& candidate) {
          return candidate.section == running.back() && candidate.variable == variable &&
                 candidate.highest == highest;
        });
    if (roll == adapter_->roamingRares_.end()) {
      return std::nullopt;
    }
    core::logDebug("{}", formatMessage(messages::RoamingRareRollTuned, roll->section.script,
                                       roll->section.section, *percent));
    return game::story::TunedRoll{.hitsAtMost = roll->hitsAtMost, .percent = *percent};
  }

private:
  const StoryAdapter* adapter_;
};

// The VM is built before any session, so its sound orders go through here to the session's sound
// slots of the tick (GameSession::sound()); none bound, or a silent session, plays nothing.
class StoryAdapter::SoundRelay final : public game::story::SoundPort {
public:
  void bind(game::story::SoundPort* target) { target_ = target; }

  void playSound(std::int64_t slot, std::int64_t sound) override {
    if (target_ != nullptr) {
      target_->playSound(slot, sound);
    }
  }

private:
  game::story::SoundPort* target_ = nullptr;
};

// The same for the music orders and the session's music (GameSession::music()).
class StoryAdapter::MusicRelay final : public game::story::MusicPort {
public:
  void bind(game::story::MusicPort* target) { target_ = target; }

  void playBgm(std::int64_t font) override {
    if (target_ != nullptr) {
      target_->playBgm(font);
    }
  }

  void resetBgm() override {
    if (target_ != nullptr) {
      target_->resetBgm();
    }
  }

  void enterMap() override {
    if (target_ != nullptr) {
      target_->enterMap();
    }
  }

  void mapHeadDone() override {
    if (target_ != nullptr) {
      target_->mapHeadDone();
    }
  }

private:
  game::story::MusicPort* target_ = nullptr;
};

void StoryAdapter::runMapHead(std::int32_t map) {
  if (music_) {
    music_->enterMap();
  }
  runner_->enterMap(map);
  if (music_) {
    music_->mapHeadDone();
  }
}

class StoryAdapter::Serializer final : public game::save::SectionSerializer {
public:
  explicit Serializer(StoryAdapter& adapter) : adapter_(&adapter) {}

  [[nodiscard]] core::Result<core::YamlNode> write() const override {
    // writeSavegame saves the frozen variable (0) as 0 while a script holds the player still (3),
    // and puts the value back for play (main_menu.c:5080; script_interp.c:2735 sets it).
    game::story::StoryState saved = adapter_->state_;
    const game::story::StoryFlowRules& flow = adapter_->flow_;
    const auto frozen = static_cast<std::int32_t>(flow.frozenVariable);
    if (std::cmp_equal(saved.variable(frozen).value_or(0), flow.frozenValue)) {
      core::logDebug("[port:story] writeSavegame (main_menu.c:5080): variable {} is {}, saved as 0",
                     frozen, flow.frozenValue);
      if (auto written = saved.setVariable(frozen, 0); !written) {
        return std::unexpected{written.error()};
      }
    }
    if (auto cleared = adapter_->clearFixedFight(saved); !cleared) {
      return std::unexpected{cleared.error()};
    }
    return game::story::toYaml(saved);
  }

  core::Result<void> read(const core::YamlNode& state) override {
    auto read = game::story::fromYaml(state, adapter_->capacity_);
    if (!read) {
      return std::unexpected{read.error()};
    }
    if constexpr (!ResetUnsavedVariablesOnLoad) {
      for (std::int32_t variable = game::story::SavedVariableCount;
           variable < game::story::BaseVariableCount; ++variable) {
        if (auto kept =
                read->setVariable(variable, adapter_->state_.variable(variable).value_or(0));
            !kept) {
          return std::unexpected{kept.error()};
        }
      }
    }
    core::logDebug(
        "[port:story] loadSavegame (main_menu.c:5058): variables 0 to {} read, the rest {}",
        game::story::SavedVariableCount - 1, ResetUnsavedVariablesOnLoad ? "start at 0" : "kept");
    if (auto cleared = adapter_->clearFixedFight(*read); !cleared) {
      return std::unexpected{cleared.error()};
    }
    adapter_->state_ = *read;
    // The species past the triggers' numbers (the hidden content's) are kept only as the evolution
    // section's raised list, read before this section.
    adapter_->extraRaised_.clear();
    if (adapter_->savedRaised_) {
      for (const std::int32_t species : adapter_->savedRaised_()) {
        if (species >= RaisedSpeciesLimit && !adapter_->raisedTrigger(species)) {
          adapter_->extraRaised_.insert(species);
        }
      }
    }
    return {};
  }

  // A save from before the story was kept: the story starts as a new game's, without inventing what
  // the player did since, and the species the evolution section kept as raised (read before this
  // section) raise their triggers, which is what the original keeps them as.
  core::Result<void> readMissing() override {
    core::logWarning("{}", std::string{messages::StoryMissingInSave});
    adapter_->state_ = adapter_->newGameState({});
    adapter_->extraRaised_.clear();
    if (adapter_->savedRaised_) {
      const std::set<std::int32_t> raised = adapter_->savedRaised_();
      for (const std::int32_t species : raised) {
        adapter_->markRaised(species);
      }
      core::logInfo("{}", formatMessage(messages::StoryRaisedFromSave, raised.size()));
    }
    return {};
  }

private:
  StoryAdapter* adapter_;
};

StoryAdapter::StoryAdapter(StoryAdapterDesc desc)
    : desc_(desc), originals_(std::make_unique<species::OriginalIndex>()),
      serializer_(std::make_unique<Serializer>(*this)) {}

StoryAdapter::~StoryAdapter() = default;

ruleset::SectionChecks StoryAdapter::sectionChecks() const {
  ruleset::SectionChecks checks{
      {std::string{StorySection},
       [](const ruleset::Section& section) -> core::Result<void> {
         if (auto read = readStoryRules(section); !read) {
           return std::unexpected{read.error()};
         }
         return {};
       }},
      {std::string{DialogueSection}, [](const ruleset::Section& section) -> core::Result<void> {
         if (auto read = readDialogueRules(section); !read) {
           return std::unexpected{read.error()};
         }
         return {};
       }}};
  checks.merge(storyLockSectionChecks());
  return checks;
}

core::Result<void> StoryAdapter::readRules(const ruleset::Ruleset& rules) {
  if (desc_.files == nullptr) {
    return core::fail(std::string{messages::NoFiles});
  }
  auto section = rules.requireSection(StorySection);
  if (!section) {
    return std::unexpected{section.error()};
  }
  const auto storyRules = readStoryRules(**section);
  if (!storyRules) {
    return std::unexpected{storyRules.error()};
  }
  auto dialogueSection = rules.requireSection(DialogueSection);
  if (!dialogueSection) {
    return std::unexpected{dialogueSection.error()};
  }
  const auto dialogueRules = readDialogueRules(**dialogueSection);
  if (!dialogueRules) {
    return std::unexpected{dialogueRules.error()};
  }
  auto lock = storyLockOf(rules, storyStage_);
  if (!lock) {
    return std::unexpected{lock.error()};
  }
  lock_ = std::move(*lock);
  followCapacity(*storyRules);
  if (vm_ == nullptr) {
    if (auto wired = wire(*storyRules, *dialogueRules); !wired) {
      return wired;
    }
  } else {
    followRules(*storyRules, *dialogueRules);
  }
  auto story = assets::loadNewGameStory(*desc_.files);
  if (!story) {
    return core::fail(formatMessage(messages::StoryDocumentFailed, story.error().message));
  }
  newGame_ = std::move(*story);
  if (auto warps = game::field::loadFieldWarps(*desc_.files)) {
    fieldStartMap_ = warps->startMap;
    fieldStartExit_ = warps->startExit;
  }
  digimon_.reset();
  if (const assets::AssetId* table = rules.table(game::evolution::DigimonTableRole)) {
    if (auto digimon = assets::loadDigimonTable(*desc_.files, *table)) {
      digimon_ = std::move(*digimon);
    }
  }
  *originals_ = digimon_ ? storyOriginalIndex(*digimon_) : species::OriginalIndex{};
  return {};
}

std::optional<std::int32_t> StoryAdapter::raisedTrigger(std::int32_t species) const {
  if (species < 0) {
    return std::nullopt;
  }
  if (species < RaisedSpeciesLimit) {
    return FirstRaisedTrigger + species;
  }
  const std::int32_t past = species - RaisedSpeciesLimit;
  if (past < extraRaisedRange_.species) {
    return extraRaisedRange_.firstTrigger + past;
  }
  return std::nullopt;
}

bool StoryAdapter::raised(std::int32_t species) const {
  if (const auto trigger = raisedTrigger(species)) {
    return state_.trigger(*trigger).value_or(false);
  }
  return species >= 0 && extraRaised_.contains(species);
}

void StoryAdapter::markRaised(std::int32_t species) {
  if (species < 0) {
    core::logWarning("{}",
                     formatMessage(messages::StoryRaisedUnnumbered, species, RaisedSpeciesLimit));
    return;
  }
  const auto trigger = raisedTrigger(species);
  if (!trigger) {
    extraRaised_.insert(species);
    return;
  }
  if (auto written = state_.setTrigger(*trigger, true); !written) {
    core::logWarning("{}", written.error().message);
  }
}

std::set<std::int32_t> StoryAdapter::raisedSpecies() const {
  std::set<std::int32_t> species;
  for (std::int32_t number = 0; number < RaisedSpeciesLimit + extraRaisedRange_.species; ++number) {
    if (raised(number)) {
      species.insert(number);
    }
  }
  species.insert(extraRaised_.begin(), extraRaised_.end());
  return species;
}

bool StoryAdapter::hasMedal(std::int32_t medal) const {
  return medal >= 0 && medal < MedalCount &&
         state_.trigger(FirstMedalTrigger + medal).value_or(false);
}

std::int32_t StoryAdapter::medalCount() const {
  std::int32_t count = 0;
  for (std::int32_t medal = 0; medal < MedalCount; ++medal) {
    if (hasMedal(medal)) {
      ++count;
    }
  }
  return count;
}

bool StoryAdapter::hasPlayerItem(std::int32_t slot) const {
  return slot >= 0 && slot < PlayerItemCount &&
         state_.trigger(FirstPlayerItemTrigger + slot).value_or(false);
}

bool StoryAdapter::playerOwnTrigger(std::int32_t trigger) const {
  const auto within = [trigger](std::int32_t first, std::int32_t count) {
    return trigger >= first && trigger < first + count;
  };
  return within(FirstRaisedTrigger, RaisedSpeciesLimit) ||
         within(extraRaisedRange_.firstTrigger, extraRaisedRange_.species) ||
         within(FirstMedalTrigger, MedalCount) || within(FirstPlayerItemTrigger, PlayerItemCount) ||
         std::cmp_equal(trigger, flow_.talkFacingTrigger) ||
         std::ranges::contains(playerOwnTriggers_, trigger);
}

bool StoryAdapter::coopGroupMap(std::string_view mapId) const {
  return std::ranges::any_of(coopGroupMaps_, [&](const std::string& pattern) {
    return mapPatternMatches(pattern, mapId);
  });
}

bool StoryAdapter::playerOwnVariable(std::int32_t variable) const {
  return std::cmp_equal(variable, flow_.frozenVariable) ||
         std::cmp_equal(variable, flow_.showNameVariable) ||
         std::ranges::contains(playerOwnVariables_, variable);
}

core::Result<void> StoryAdapter::clearFixedFight(game::story::StoryState& state) const {
  if (!fixedFightTrigger_) {
    return {};
  }
  const auto trigger = static_cast<std::int32_t>(*fixedFightTrigger_);
  if (!state.trigger(trigger).value_or(false)) {
    return {};
  }
  core::logDebug("{}", formatMessage(messages::FixedFightTriggerDropped, trigger));
  return state.setTrigger(trigger, false);
}

core::Result<void> StoryAdapter::addSaveSections(game::save::SaveSections& sections) {
  game::save::MigrationChain chain;
  chain.add(game::story::storyStateFromVersion1);
  return sections.add(std::string{StorySaveName}, *serializer_, chain);
}

core::Result<void> StoryAdapter::wire(const StorySectionRules& story,
                                      const game::story::DialogueRules& dialogue) {
  core::logDebug("[port:story] initializeScripts (script_interp.c:2190): the game's script VM, "
                 "ticks_per_frame {}, variable_max {}",
                 story.ticksPerFrame, story.rules.variableMax);
  auto vm = script::ScriptVm::create();
  if (!vm) {
    return std::unexpected{vm.error()};
  }
  vm_ = std::move(*vm);
  statePort_ = std::make_unique<StatePort>(state_);
  randomPort_ = std::make_unique<RandomPort>();
  rollPort_ = std::make_unique<RollPort>(*this);
  roamingRares_ = story.roamingRares;
  playerOwnVariables_ = story.playerOwnVariables;
  playerOwnTriggers_ = story.playerOwnTriggers;
  coopGroupMaps_ = story.coopGroupMaps;
  sound_ = std::make_unique<SoundRelay>();
  music_ = std::make_unique<MusicRelay>();
  orders_ = std::make_unique<game::story::StoryOrders>(*statePort_, *randomPort_, story.rules,
                                                       rollPort_.get());
  host_ = std::make_unique<StoryLuaHost>(*vm_, *desc_.files);
  if (auto published = host_->publishApi(*statePort_, *orders_, *sound_); !published) {
    return core::fail(formatMessage(messages::StoryApiFailed, published.error().message));
  }
  dialogue_ = std::make_unique<StoryDialogue>(*statePort_, dialogue);
  if (auto published = host_->publishDialogue(dialogue_->dialogue()); !published) {
    return published;
  }
  if (auto npcs = wireNpcs(); !npcs) {
    return npcs;
  }
  dialogue_->setSpeakerHold([this](std::int64_t speaker) {
    if (npcOrders_ != nullptr) {
      npcOrders_->holdOwner(speaker);
    }
  });
  if (auto flow = wireFlow(); !flow) {
    return flow;
  }
  if (auto music = publishStoryMusic(*vm_, *music_); !music) {
    return music;
  }
  if (auto checked = host_->checkModules(); !checked) {
    return checked;
  }
  if (auto started = startRunner(story); !started) {
    return started;
  }
  return publishMotion();
}

core::Result<void> StoryAdapter::startRunner(const StorySectionRules& story) {
  game::story::StoryFlowPorts ports = flowPorts();
  ports.state = statePort_.get();
  auto runner =
      game::story::StoryRunner::create(*host_, story.ticksPerFrame, std::move(ports), story.flow);
  if (!runner) {
    return std::unexpected{runner.error()};
  }
  runner_.emplace(std::move(*runner));
  dialogue_->attach(*runner_);
  ticksPerFrame_ = story.ticksPerFrame;
  flow_ = story.flow;
  return {};
}

void StoryAdapter::followCapacity(const StorySectionRules& story) {
  if (story.capacity != capacity_) {
    core::logInfo("{}", formatMessage(messages::StoryCapacity, story.capacity.triggers(),
                                      story.capacity.variables(), story.extraRaised.species));
  }
  capacity_ = story.capacity;
  extraRaisedRange_ = story.extraRaised;
  state_.setCapacity(capacity_);
}

void StoryAdapter::followRules(const StorySectionRules& story,
                               const game::story::DialogueRules& dialogue) {
  *orders_ = game::story::StoryOrders{*statePort_, *randomPort_, story.rules, rollPort_.get()};
  roamingRares_ = story.roamingRares;
  playerOwnVariables_ = story.playerOwnVariables;
  playerOwnTriggers_ = story.playerOwnTriggers;
  coopGroupMaps_ = story.coopGroupMaps;
  dialogue_->dialogue().setRules(dialogue);
  if (story.ticksPerFrame == ticksPerFrame_ && sameFlow(story.flow, flow_)) {
    return;
  }
  if (runner_.has_value() && runner_->busy()) {
    core::logWarning("{}", messages::StoryRunnerKept);
    return;
  }
  if (auto started = startRunner(story); !started) {
    core::logWarning("{}", started.error().message);
  }
}

game::story::Dialogue& StoryAdapter::dialogue() {
  DWE_ASSERT(dialogue_ != nullptr);
  return dialogue_->dialogue();
}

void StoryAdapter::tick(GameSession& session, const ruleset::ClockAdvance& /*advance*/) {
  if (!runner_) {
    return;
  }
  randomPort_->bind(session.random());
  dialogue_->dialogue().bindSound(session.sound());
  sound_->bind(session.sound());
  music_->bind(session.music());
  playUnplayedChange();
  if (runner_) {
    runner_->tick();
  }
  followNpcHolds();
  session.setScriptRunning(runner_ && runner_->busy());
}

game::story::RequestOutcome StoryAdapter::request(game::story::SectionRef section,
                                                  game::story::StartTiming timing) {
  DWE_ASSERT(runner_.has_value());
  return runner_->request(section, timing);
}

core::Result<void> StoryAdapter::reloadScripts() {
  // Only a running section holds the loaded modules: a section that is about to start (a step
  // cell requests its section every frame) starts from the reloaded ones.
  if (host_ == nullptr) {
    return {};
  }
  return host_->reloadScripts();
}

core::Result<void> StoryAdapter::startNewGame(GameSession& session) {
  randomPort_->bind(session.random());
  const std::string& partner = session.partner().state().species;
  state_ = newGameState(partner);
  extraRaised_.clear();
  // A randomized starter numbered past the raised triggers is raised all the same.
  if (const assets::DigimonRow* row = digimon_ ? digimon_->find(partner) : nullptr;
      row != nullptr && !raisedTrigger(row->index)) {
    extraRaised_.insert(row->index);
  }
  shopTally_ = 0;
  core::logInfo("{}", formatMessage(messages::StoryNewGame, state_.triggersSet()));
  return {};
}

game::story::StoryStatePort* StoryAdapter::statePort() {
  return statePort_.get();
}

game::story::StoryState StoryAdapter::newGameState(std::string_view firstPartner) const {
  game::story::StoryState state{capacity_};
  std::optional<std::int32_t> raised;
  if (!firstPartner.empty()) {
    const assets::DigimonRow* row = digimon_ ? digimon_->find(firstPartner) : nullptr;
    raised = row != nullptr ? raisedTrigger(row->index) : std::nullopt;
    if (row == nullptr) {
      core::logWarning("{}", formatMessage(messages::StoryPartnerUnnumbered, firstPartner));
    }
  }
  if (newGame_ && seedNewGame_) {
    const game::field::TriggerState start =
        game::field::newGameTriggers(*newGame_, fieldStartMap_, fieldStartExit_);
    for (std::int32_t trigger = 0; trigger < game::story::BaseTriggerCount; ++trigger) {
      const std::optional<bool> set = start(trigger);
      if (set) {
        if (auto written = state.setTrigger(trigger, *set); !written) {
          core::logWarning("{}", written.error().message);
        }
      } else if (!isRaisedTrigger(trigger)) {
        // The raised triggers are game code's (main.c: main), set below; any other is the
        // document's doubt.
        core::logInfo("{}", formatMessage(messages::StoryUnknownAtStart, trigger));
      }
    }
  }
  if (raised) {
    if (auto written = state.setTrigger(*raised, true); !written) {
      core::logWarning("{}", written.error().message);
    }
  }
  return state;
}

} // namespace dwe::session
