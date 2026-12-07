#include <CoreLog.hpp>
#include <EvolutionAdapter.hpp>
#include <GameSession.hpp>

#include <algorithm>
#include <utility>

#include "evolution/scene/EvolutionSteps.hpp"

namespace dwe::app {
namespace {

// Hold to cancel (CancelHold): the stop fades the screen to black over CancelFadeFrames
// (Horizon's evolution cancel, MIT).
constexpr std::int32_t CancelFadeFrames = 16;

} // namespace

bool cancelWindow(const EvolutionParts& parts) {
  const EvolutionRun& run = parts.run;
  return parts.cancel.heldScene && parts.desc.evolution->parts().hold.heldTarget() &&
         (run.phase == EvolutionPhase::Closing ||
          (run.phase == EvolutionPhase::Bursting && run.frame < run.rules.grow.from));
}

bool stepCancelHold(EvolutionParts& parts) {
  EvolutionRun& run = parts.run;
  EvolutionCancel& cancel = parts.cancel;
  if (!cancel.heldScene) {
    return false;
  }
  if (!cancelWindow(parts)) {
    if (run.phase == EvolutionPhase::Bursting || run.phase == EvolutionPhase::Restoring ||
        run.phase == EvolutionPhase::Finishing ||
        !parts.desc.evolution->parts().hold.heldTarget()) {
      commitHeld(parts);
    }
    return false;
  }
  if (!cancel.hold.step(cancel.down)) {
    return false;
  }
  core::logInfo("[evolution] hold to cancel: {} stops at {} frame {}", run.target,
                evolutionPhaseName(run.phase), run.frame);
  stopEvolutionSounds(parts);
  cancel.fade = 0;
  run.setPhase(EvolutionPhase::Cancelling);
  return true;
}

void commitHeld(EvolutionParts& parts) {
  if (!std::exchange(parts.cancel.heldScene, false)) {
    return;
  }
  parts.cancel.hold.reset();
  parts.cancel.committed = parts.desc.evolution->parts().actions.commitHeld(*parts.desc.session);
}

void stepCancelling(EvolutionParts& parts) {
  FieldFeature& scene = *parts.desc.scene;
  game::field::Field& field = scene.field();
  const game::field::TransitionRules& transition = field.rules().transition;
  EvolutionCancel& cancel = parts.cancel;
  cancel.fade += 1;
  field.transition().fade().hold(transition.shadeMax * std::min(cancel.fade, CancelFadeFrames) /
                                 CancelFadeFrames);
  if (cancel.fade < CancelFadeFrames) {
    return;
  }
  parts.desc.evolution->parts().hold.cancelHeld();
  cancel.heldScene = false;
  cancel.hold.reset();
  parts.run.target = parts.run.drawn;
  parts.stage = {};
  scene.setStage(parts.stage);
  parts.effects.clear();
  parts.desc.session->audio().useSceneSounds(std::nullopt);
  parts.run.burstClipPlaying = false;
  field.transition().releaseShade();
  finishEvolution(parts);
}

} // namespace dwe::app
