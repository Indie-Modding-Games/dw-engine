#include <dwe/core/log.hpp>
#include <dwe/game/field/rules.hpp>
#include <dwe/session/game_session.hpp>

#include "death/death/DeathSteps.hpp"

namespace dwe::app {
namespace {

// MURD_renderIris closes by 0x23.
constexpr std::int32_t LostLifeIrisEnd = 0x23;

void setShade(DeathParts& parts, std::int32_t shade) {
  parts.run.fade = game::field::shadeDarkness(parts.stage.desc().transition, shade);
}

void stepAlone(DeathParts& parts) {
  DeathRun& run = parts.run;
  if (run.frame < run.rules.lostLife.aloneUntil) {
    return;
  }
  if (run.lives != 0) {
    run.setPhase(DeathPhase::LostLifeFadeOut);
    return;
  }
  // Phase 2 with no life left: the box shrinks back to the partner (MURD_animateLivesBoxOut),
  // phase 0x64 waits for it to go, and in phase 0x65 the dissolve goes on from the lost life's
  // scene, the partner already gone.
  if (!parts.livesBox.shown()) {
    startDissolve(parts, false);
    return;
  }
  if (!parts.livesBox.closing()) {
    core::logDebug("[port:death] MURD_animateLivesBoxOut (murd.c:438)");
    parts.livesBox.close(parts.stage.partnerPoint());
  }
}

void stepFadeOut(DeathParts& parts) {
  DeathRun& run = parts.run;
  const game::partner::LostLifeScene& rules = run.rules.lostLife;
  setShade(parts,
           deathLerpFrames(0, rules.shadeMax, rules.aloneUntil, rules.fadeOutEnd, run.frame));
  if (run.frame >= rules.fadeOutEnd) {
    // Phase 3 ends taking the box away (MURD_removeLivesBox).
    parts.livesBox.remove();
    // Phases 4 and 5: black, and the tamer wakes up on the wake map.
    setShade(parts, rules.shadeHold);
    parts.stage.enterWakeMap(run.deathMap, run.rules.wakeMap.exit);
    run.setPhase(DeathPhase::LostLifeFadeIn);
  }
}

void stepFadeIn(DeathParts& parts) {
  DeathRun& run = parts.run;
  const game::partner::LostLifeScene& rules = run.rules.lostLife;
  if (run.frame < rules.mapBack) {
    setShade(parts, rules.shadeHold);
    return;
  }
  if (run.reached(rules.mapBack)) {
    parts.stage.stage() = {};
    parts.stage.show();
  }
  setShade(parts, deathLerpFrames(rules.shadeMax, 0, rules.mapBack, rules.fadeInEnd, run.frame));
  if (run.frame >= rules.fadeInEnd) {
    finishDeath(parts);
  }
}

} // namespace

void stepLostLife(DeathParts& parts) {
  DeathRun& run = parts.run;
  DeathStage& stage = parts.stage;
  stage.showIris(LostLifeIrisEnd, run.frame);
  stage.stage().prims = stage.iris();
  stage.show();
  if (run.reached(run.rules.lostLife.irisFrames)) {
    // Phase 1: the partner alone on black (MURD_setOtherEntitiesVisible), and the lives box over it
    // (MURD_createLivesBox) with a slot per life the partner starts with.
    stage.stage().sceneryHidden = true;
    stage.show();
    core::logDebug("[port:death] MURD_createLivesBox (murd.c:416): lives={}", run.lives);
    parts.livesBox.open(stage.partnerPoint(), run.lives,
                        stage.desc().session->partnerRules().life.lives);
  }
  switch (run.phase) {
  case DeathPhase::LostLifeAlone:
    stepAlone(parts);
    break;
  case DeathPhase::LostLifeFadeOut:
    stepFadeOut(parts);
    break;
  case DeathPhase::LostLifeFadeIn:
    stepFadeIn(parts);
    break;
  default:
    break;
  }
}

} // namespace dwe::app
