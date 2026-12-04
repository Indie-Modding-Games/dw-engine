#include <CommandId.hpp>
#include <RouteOutcome.hpp>
#include <dwe/core/error.hpp>
#include <dwe/core/log.hpp>
#include <dwe/session/field_facts.hpp>
#include <dwe/session/game_session.hpp>
#include <dwe/session/session_music.hpp>
#include <dwe/ui/ui.hpp>

#include <algorithm>
#include <cstddef>
#include <format>
#include <memory>
#include <string>
#include <string_view>

#include "battle/screen/BattleScreen.hpp"
#include "chart_requirements.hpp"
#include "core/ui/Messages.hpp"
#include "dev/tools/FreeExploration.hpp"
#include "mode_options.hpp"
#include "play/BattleStart.hpp"
#include "play/PlayRoutes.hpp"
#include "play/RulesetSpecies.hpp"
#include "play/session/PlayChoices.hpp"
#include "play/session/PlayContext.hpp"
#include "play/session/PlayHudMarks.hpp"
#include "play/session/PlayInputApi.hpp"
#include "play/session/PlayParts.hpp"
#include "play/session/PlayQueries.hpp"
#include "routes/RouteRun.hpp"
#include "rule_options.hpp"
#include "session_start.hpp"

namespace dwe::app {

namespace {

bool routeBattle(BattleScreen& screen, const ui::UiCommand& command) {
  const auto id = contract::commandIdOf(command.name);
  if (!id) {
    return false;
  }
  BattleScreenController battle = screen.controller();
  return routing::consumed(routeCommand(battle, *id, command.value));
}

} // namespace

bool PlayModes::handle(const ui::UiCommand& command) {
  return routeBattle(parts_.scenes.battleScreen, command) ||
         parts_.scenes.freeExploration.handle(command) || settingRoutes_.apply(command);
}

const std::string& PlayModes::modeId() const {
  return parts_.core.game.session->mode();
}

void PlayModes::followOwnVariant(const game::modes::GameMode* own) {
  parts_.core.modeOptions.follow(ChooseEggAfterLivesLostSetting, own);
  playing::applyPlayOptions(parts_);
}

bool PlayModes::refusesFixedOption(const ui::UiCommand& command) {
  return parts_.core.modeOptions.refuse(command.name);
}

void PlayModes::changeBattleSystem(std::string_view name) {
  const game::modes::GameMode* mode = modeOf(parts_.core.context, *parts_.core.game.session);
  if (playing::battleSystemSwitchable(parts_) && std::ranges::contains(mode->battles, name)) {
    if (const auto changed = parts_.core.game.session->setBattleSystem(name); !changed) {
      core::logWarning("options: battle system: {}", changed.error().message);
    } else {
      core::logInfo(messages::BattleSystemChanged, name);
    }
  }
  playing::publishBattleSystem(parts_);
}

void PlayModes::holdMusicForMovie(bool hold) {
  session::SessionMusic* music = parts_.core.game.session->music();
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
