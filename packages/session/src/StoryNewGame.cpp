#include <CoreLog.hpp>
#include <EvolutionTables.hpp>
#include <FieldRules.hpp>
#include <FieldScriptWarps.hpp>
#include <SessionMessages.hpp>
#include <StoryNewGame.hpp>
#include <VirtualFileSystem.hpp>

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

namespace dwe::session {
namespace {

using messages::formatMessage;

bool isRaisedTrigger(std::int32_t trigger) {
  return trigger >= FirstRaisedTrigger && trigger < FirstRaisedTrigger + RaisedSpeciesLimit;
}

// Sets a trigger, warning when the state refuses it.
void setTriggerOrWarn(game::story::StoryState& state, std::int32_t trigger, bool on) {
  if (auto written = state.setTrigger(trigger, on); !written) {
    core::logWarning("{}", written.error().message);
  }
}

} // namespace

core::Result<void> StoryNewGame::read(const assets::VirtualFileSystem& files,
                                      const ruleset::Ruleset& rules) {
  auto story = assets::loadNewGameStory(files);
  if (!story) {
    return core::fail(formatMessage(messages::StoryDocumentFailed, story.error().message));
  }
  story_ = std::move(*story);
  if (auto warps = game::field::loadFieldWarps(files)) {
    fieldStartMap_ = warps->startMap;
    fieldStartExit_ = warps->startExit;
  }
  digimon_.reset();
  if (const assets::AssetId* table = rules.table(game::evolution::DigimonTableRole)) {
    if (auto digimon = assets::loadDigimonTable(files, *table)) {
      digimon_ = std::move(*digimon);
    }
  }
  originals_ = digimon_ ? species::OriginalIndex{*digimon_} : species::OriginalIndex{};
  return {};
}

std::optional<std::int32_t> StoryNewGame::numberOf(std::string_view species) const {
  const assets::DigimonRow* row = digimon_ ? digimon_->find(species) : nullptr;
  return row != nullptr ? std::optional<std::int32_t>{row->index} : std::nullopt;
}

game::story::StoryState StoryNewGame::state(std::string_view firstPartner,
                                            game::story::StoryCapacity capacity,
                                            const StoryPlayerRecord& record) const {
  game::story::StoryState state{capacity};
  std::optional<std::int32_t> raised;
  if (!firstPartner.empty()) {
    const std::optional<std::int32_t> number = numberOf(firstPartner);
    raised = number ? record.raisedTrigger(*number) : std::nullopt;
    if (!number) {
      core::logWarning("{}", formatMessage(messages::StoryPartnerUnnumbered, firstPartner));
    }
  }
  if (story_ && seeded_) {
    const game::field::TriggerState start =
        game::field::newGameTriggers(*story_, fieldStartMap_, fieldStartExit_);
    for (std::int32_t trigger = 0; trigger < game::story::BaseTriggerCount; ++trigger) {
      const std::optional<bool> set = start(trigger);
      if (set) {
        setTriggerOrWarn(state, trigger, *set);
      } else if (!isRaisedTrigger(trigger)) {
        // The raised triggers are game code's (main.c: main), set below; any other is the
        // document's doubt.
        core::logInfo("{}", formatMessage(messages::StoryUnknownAtStart, trigger));
      }
    }
  }
  if (raised) {
    setTriggerOrWarn(state, *raised, true);
  }
  return state;
}

} // namespace dwe::session
