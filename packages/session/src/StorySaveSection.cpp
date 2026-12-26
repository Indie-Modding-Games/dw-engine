#include <CoreLog.hpp>
#include <SessionMessages.hpp>
#include <StoryParts.hpp>
#include <StorySaveSection.hpp>
#include <StoryStateYaml.hpp>

#include <cstdint>
#include <string>
#include <utility>

namespace dwe::session {
namespace {

using messages::formatMessage;

// loadSavegame copies back only the saved variables (main_menu.c:5058) and leaves the others as
// they were in memory. The engine starts them at 0, as a freshly started original holds them
// (script_interp.c:2208: initializeScripts), so a load is the same whatever was played before: an
// optional improvement. false keeps the original's carry-over.
constexpr bool ResetUnsavedVariablesOnLoad = true;

} // namespace

core::Result<core::YamlNode> StorySaveSection::write() const {
  // writeSavegame saves the frozen variable (0) as 0 while a script holds the player still (3),
  // and puts the value back for play (main_menu.c:5080; script_interp.c:2735 sets it).
  game::story::StoryState saved = parts_->state;
  const game::story::StoryFlowRules& flow = parts_->scripts.flow();
  const auto frozen = static_cast<std::int32_t>(flow.frozenVariable);
  if (std::cmp_equal(saved.variable(frozen).value_or(0), flow.frozenValue)) {
    core::logDebug("[port:story] writeSavegame (main_menu.c:5080): variable {} is {}, saved as 0",
                   frozen, flow.frozenValue);
    if (auto written = saved.setVariable(frozen, 0); !written) {
      return std::unexpected{written.error()};
    }
  }
  if (auto cleared = clearBattleTriggers(saved); !cleared) {
    return std::unexpected{cleared.error()};
  }
  return game::story::toYaml(saved);
}

core::Result<void> StorySaveSection::read(const core::YamlNode& state) {
  auto read = game::story::fromYaml(state, parts_->capacity);
  if (!read) {
    return std::unexpected{read.error()};
  }
  if constexpr (!ResetUnsavedVariablesOnLoad) {
    for (std::int32_t variable = game::story::SavedVariableCount;
         variable < game::story::BaseVariableCount; ++variable) {
      if (auto kept = read->setVariable(variable, parts_->state.variable(variable).value_or(0));
          !kept) {
        return std::unexpected{kept.error()};
      }
    }
  }
  core::logDebug(
      "[port:story] loadSavegame (main_menu.c:5058): variables 0 to {} read, the rest {}",
      game::story::SavedVariableCount - 1, ResetUnsavedVariablesOnLoad ? "start at 0" : "kept");
  if (auto cleared = clearBattleTriggers(*read); !cleared) {
    return std::unexpected{cleared.error()};
  }
  parts_->state = *read;
  parts_->record.keepSavedUnnumbered();
  return {};
}

core::Result<void> StorySaveSection::readMissing() {
  core::logWarning("{}", std::string{messages::StoryMissingInSave});
  parts_->state = parts_->newGame.state({}, parts_->capacity, parts_->record);
  parts_->record.raiseSaved();
  return {};
}

core::Result<void> StorySaveSection::clearBattleTriggers(game::story::StoryState& state) const {
  for (const std::int64_t number : battleTriggers_) {
    const auto trigger = static_cast<std::int32_t>(number);
    if (!state.trigger(trigger).value_or(false)) {
      continue;
    }
    core::logDebug("{}", formatMessage(messages::BattleTriggerDropped, trigger));
    if (auto cleared = state.setTrigger(trigger, false); !cleared) {
      return cleared;
    }
  }
  return {};
}

} // namespace dwe::session
