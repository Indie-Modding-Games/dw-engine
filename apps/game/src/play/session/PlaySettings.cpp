#include "play/session/PlaySettings.hpp"

#include <dwe/core/log.hpp>
#include <dwe/game/coop/protocol.hpp>
#include <dwe/game/modes/mode_catalog.hpp>
#include <dwe/screens/battle_view.hpp>
#include <dwe/session/field_facts.hpp>
#include <dwe/session/game_session.hpp>

#include <cstddef>
#include <format>
#include <optional>
#include <string>
#include <string_view>

#include "chart_requirements.hpp"
#include "core/ui/Messages.hpp"
#include "play/RulesetSpecies.hpp"
#include "play/session/PlayContext.hpp"

namespace dwe::app {

game::battle::CoopLevel coopLevelOf(const std::optional<std::string>& saved) {
  if (saved == CoopDifficultyOff) {
    return game::battle::CoopLevel::Off;
  }
  if (saved == CoopDifficultyHard) {
    return game::battle::CoopLevel::Hard;
  }
  return game::battle::CoopLevel::Standard;
}

std::string_view coopLevelName(game::battle::CoopLevel level) {
  switch (level) {
  case game::battle::CoopLevel::Off:
    return CoopDifficultyOff;
  case game::battle::CoopLevel::Hard:
    return CoopDifficultyHard;
  case game::battle::CoopLevel::Standard:
    break;
  }
  return CoopDifficultyStandard;
}

game::battle::CoopLevel coopLevelOf(game::coop::CoopDifficulty difficulty) {
  switch (difficulty) {
  case game::coop::CoopDifficulty::Off:
    return game::battle::CoopLevel::Off;
  case game::coop::CoopDifficulty::Hard:
    return game::battle::CoopLevel::Hard;
  case game::coop::CoopDifficulty::Standard:
    break;
  }
  return game::battle::CoopLevel::Standard;
}

game::coop::CoopDifficulty coopDifficultyOf(game::battle::CoopLevel level) {
  switch (level) {
  case game::battle::CoopLevel::Off:
    return game::coop::CoopDifficulty::Off;
  case game::battle::CoopLevel::Hard:
    return game::coop::CoopDifficulty::Hard;
  case game::battle::CoopLevel::Standard:
    break;
  }
  return game::coop::CoopDifficulty::Standard;
}

game::battle::Stance startStanceOf(const std::optional<std::string>& saved) {
  using game::battle::Stance;
  for (const Stance stance : {Stance::Hold, Stance::Distance, Stance::Guard}) {
    if (saved == screens::stanceName(stance)) {
      return stance;
    }
  }
  return Stance::Aggressive;
}

const game::modes::GameMode* modeOf(const PlayContext& context,
                                    const session::GameSession& session) {
  if (context.modes == nullptr) {
    return nullptr;
  }
  const game::modes::GameMode* mode = context.modes->find(session.mode());
  if (mode == nullptr) {
    core::logWarning(messages::ModeNotMounted, session.mode());
  }
  return mode;
}

} // namespace dwe::app
