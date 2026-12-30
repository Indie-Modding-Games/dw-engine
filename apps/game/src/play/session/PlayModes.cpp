#include <CommandId.hpp>
#include <CoreError.hpp>
#include <CoreLog.hpp>
#include <GameSession.hpp>
#include <RouteOutcome.hpp>
#include <SessionFieldFacts.hpp>
#include <SessionMusic.hpp>
#include <Ui.hpp>

#include <algorithm>
#include <cstddef>
#include <format>
#include <memory>
#include <string>
#include <string_view>

#include "battle/screen/BattleScreen.hpp"
#include "chart_requirements.hpp"
#include "core/ui/Messages.hpp"
#include "mode_options.hpp"
#include "play/BattleStart.hpp"
#include "play/PlayRoutes.hpp"
#include "play/RulesetSpecies.hpp"
#include "play/session/PlayChoices.hpp"
#include "play/session/PlayHudMarks.hpp"
#include "play/session/PlayInputApi.hpp"
#include "play/session/PlayParts.hpp"
#include "play/session/PlayQueries.hpp"
#include "play/session/PlaySettings.hpp"
#include "routes/RouteRun.hpp"
#include "rule_options.hpp"
#include "session_start.hpp"

namespace dwe::app {

const std::string& PlayModes::modeId() const {
  return parts_.core.game.session->rules().mode();
}

void PlayModes::followOwnVariant(const game::modes::GameMode* own) {
  parts_.core.modeOptions.follow(ChooseEggAfterLivesLostSetting, own);
  playing::applyPlayOptions(parts_);
}

void PlayModes::followHostOptions(std::span<const game::modes::OptionPin> host) {
  parts_.core.modeOptions.followHost(host);
  playing::applyPlayOptions(parts_);
}

void PlayModes::setAutosaveEnabled(bool on) {
  parts_.core.game.session->autosave().setAutosaveEnabled(on);
}

bool PlayModes::takesModeOption(const ui::UiCommand& command) {
  if (parts_.core.modeOptions.refuse(command.name)) {
    return true;
  }
  OwnOptions& own = parts_.core.ownOptions;
  if (!own.keep(command)) {
    return false;
  }
  parts_.core.game.session->rules().setOwnOptions(own.pins());
  playing::applyPlayOptions(parts_);
  return true;
}

void PlayModes::changeBattleSystem(std::string_view name) {
  const game::modes::GameMode* mode = modeOf(parts_.core.modes, *parts_.core.game.session);
  if (playing::battleSystemSwitchable(parts_) && std::ranges::contains(mode->battles, name)) {
    if (const auto changed = parts_.core.game.session->rules().setBattleSystem(name); !changed) {
      core::logWarning("options: battle system: {}", changed.error().message);
    } else {
      core::logInfo(messages::BattleSystemChanged, name);
    }
  }
  playing::publishBattleSystem(parts_);
}

void PlayModes::holdMusicForMovie(bool hold) {
  session::SessionMusic* music = parts_.core.game.session->audio().music();
  if (music == nullptr) {
    return;
  }
  if (hold) {
    music->holdForMovie();
  } else {
    music->releaseAfterMovie();
  }
}

} // namespace dwe::app
