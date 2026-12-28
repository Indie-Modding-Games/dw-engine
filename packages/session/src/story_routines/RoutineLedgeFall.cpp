#include <CoreLog.hpp>
#include <ScriptMotion.hpp>
#include <SessionStoryProps.hpp>
#include <StoryAdapter.hpp>
#include <StoryScenes.hpp>

#include <array>
#include <cmath>
#include <cstdint>

#include "../story_scenes_context.hpp"
#include "routines.hpp"

namespace dwe::session {

namespace {

constexpr std::array Fallers{game::story::PlayerScriptId, game::story::PartnerScriptId};

void moveFallers(game::story::ScriptMotion& motion, LedgeMoment moment) {
  for (const std::int64_t faller : Fallers) {
    if (moment == LedgeMoment::Break) {
      motion.slides().fall(faller, LedgeDepth, LedgePull);
    } else if (moment == LedgeMoment::Land ||
               (moment == LedgeMoment::LandAlone && faller == game::story::PlayerScriptId)) {
      motion.slides().fallFrom(faller, LedgeLandingHeight, LedgeLandingPull);
    }
  }
}

float secondsOf(LedgeMoment moment) {
  const bool lands = moment == LedgeMoment::Land || moment == LedgeMoment::LandAlone;
  return lands ? std::sqrt(2.0F * LedgeLandingHeight / LedgeLandingPull) : 0.0F;
}

} // namespace

// Routine 270, the engine's own: a moment of the ledge's fall. The app moves the rocks, the dust
// and the camera; the two who stand on it fall here, by the story's own moves.
core::Result<void> registerLedgeFallRoutine(StoryScenesContext& scenes) {
  return scenes.routines.registerRoutine(
      LedgeFallRoutine,
      [&scenes](game::story::RoutineNumber /*routine*/) -> core::Result<game::story::RoutineStart> {
        const std::int64_t asked = scenes.operand();
        if (asked < static_cast<std::int64_t>(LedgeMoment::Tremble) ||
            asked > static_cast<std::int64_t>(LedgeMoment::LandAlone)) {
          core::logWarning("[mod:story] routine {}: no moment {} of the ledge", LedgeFallRoutine,
                           asked);
          return game::story::RoutineGoesOn{};
        }
        const auto moment = static_cast<LedgeMoment>(asked);
        core::logDebug("[mod:story] routine {}: moment {} of the ledge", LedgeFallRoutine, asked);
        if (scenes.desc.story != nullptr) {
          if (game::story::ScriptMotion* motion = scenes.desc.story->field().motion()) {
            moveFallers(*motion, moment);
          }
        }
        scenes.requests.propRequests.emplace_back(
            LedgeMoves{.moment = moment, .seconds = secondsOf(moment)});
        return game::story::RoutineGoesOn{};
      });
}

} // namespace dwe::session
