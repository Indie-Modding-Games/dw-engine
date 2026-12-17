#include <CoreLog.hpp>
#include <FieldParts.hpp>
#include <FishingAdapter.hpp>
#include <GameSession.hpp>
#include <MapDocument.hpp>

#include <algorithm>
#include <array>
#include <cstddef>

#include "death/death/DeathSteps.hpp"
#include "play/PlayEvents.hpp"

namespace dwe::app {
namespace {

// dooa.c: DOOA_renderDissolve draws the iris until frame 36, closing by 0x21.
constexpr std::int32_t DissolveIrisEnd = 0x21;
// DOOA_tickDissolve: the camera comes round to the partner (phase 1, 0x23 to 0x55), is put almost
// all the way round it where it stands for the scene (0x56: frame 0x63 of 0 to 0x64) and goes back
// to the map's view along the same path (phase 3, frame 0x2C4 - f of 0x149 to 0x17B).
constexpr std::int32_t CameraInFrom = 0x23;
constexpr std::int32_t CameraInTo = 0x55;
constexpr std::int32_t CameraSetTo = 0x64;
constexpr std::int32_t CameraSetAt = 0x63;
constexpr std::int32_t CameraBackFrom = 0x149;
constexpr std::int32_t CameraBackTo = 0x17B;
constexpr std::int32_t CameraBackMirror = 0x2C4;
// The sound of the breaking body stops at 0x8C.
constexpr std::int32_t BreakSoundStop = 0x8C;
// Phase 0x64 (0xBF to 0xD0): DOOA_DISSOLVE_SCALE_CURVE squashes and stretches the partner, which
// leaps to 100 over its head once the curve passes 300.
constexpr std::array<std::int32_t, 32> ScaleCurve{
    100, 94,  89,  85,  82,  80,  79,  79,  100, 120, 139, 157, 174, 190, 205, 219,
    232, 244, 255, 265, 274, 282, 289, 295, 300, 350, 395, 435, 470, 500, 525, 545};
constexpr std::int32_t ScaleLast = 0x1F;
constexpr std::int32_t ScaleLeap = 0x12C;
constexpr std::int32_t LeapAbove = 100;
constexpr std::int32_t DissolveHundred = 100;
constexpr std::int32_t DissolveScaleOne = 4096;

void enterBlack(DeathParts& parts) {
  // Phase 0 ends: the wake map, and the partner alone on black, still where it stood and seen
  // from where the old map's camera stood.
  DeathRun& run = parts.run;
  FieldFeature& scene = *parts.stage.desc().scene;
  game::field::Field& field = scene.field();
  const game::partner::DeathScene& rules = run.rules.death;
  parts.camera.captureMap(scene);
  run.savedFeet = field.actors().partner().state().position;
  run.savedYaw = field.actors().partner().state().yaw;
  parts.stage.enterWakeMap(run.deathMap, run.rules.wakeMap.exit);
  field.actors().spacing().placeAt(field.actors().partner().entity(), run.savedFeet, run.savedYaw);
  scene.parts().actors.partnerSceneClip.playPartnerClip(run.lives > 0 ? rules.clips.alive
                                                                      : rules.clips.lastLife);
  // dooa.c:401: DOOA_setOtherEntitiesVisible(0), setMapLayerEnabled(0) and
  // DOOA_hideAllButPartner: the player and every NPC off the map (the partner goes at the vanish
  // frame), whoever was on it remembered for the rebirth.
  parts.stage.stage() = {};
  parts.stage.stage().sceneryHidden = true;
  parts.camera.lookFromStart(parts.stage);
  parts.stage.show();
}

void standForScene(DeathParts& parts) {
  // Phase 2: the partner stands at the wake map's origin facing the player, and the camera is put
  // round it, seen from the wake map's view.
  // The camera starts from the wake map's view, but the picture's centre is not the map's: the
  // original puts it at 0xA0, 0x78, or 0xBC, 0x78 on the story map (dooa.c: DOOA_tickDissolve
  // phase 0, MAIN_D_80135350 and MAIN_D_80135354).
  DeathRun& run = parts.run;
  FieldFeature& scene = *parts.stage.desc().scene;
  game::field::Field& field = scene.field();
  parts.camera.captureCentred(scene, run.rules.wakeMap.startOffsetX(run.deathMap));
  run.savedFeet = glm::vec3{0.0F};
  const glm::vec3 toPlayer = field.actors().host().state().position - run.savedFeet;
  run.sceneYaw = assets::yawOfDirection(toPlayer);
  field.actors().spacing().placeAt(field.actors().partner().entity(), run.savedFeet, run.sceneYaw);
  parts.camera.move(parts.stage, run.savedFeet, run.sceneYaw, 0, CameraSetTo, CameraSetAt);
  if (run.lives > 0) {
    scene.parts().actors.partnerSceneClip.playPartnerClip(run.rules.death.clips.burst);
  }
}

void squash(DeathParts& parts) {
  // Phase 0x64: the partner squashes, stretches up thin and, past 300 on the curve, leaps.
  const DeathRun& run = parts.run;
  const game::partner::DeathScene& rules = run.rules.death;
  const std::int32_t from = rules.sink.frame;
  const std::int32_t to = rules.vanish.frame - 1;
  const std::int32_t index = originalLerp(0, ScaleLast, from, to, run.frame);
  const std::int32_t curve =
      ScaleCurve.at(static_cast<std::size_t>(std::clamp(index, 0, ScaleLast)));
  const auto stretch = [](std::int32_t height) {
    return (((height - DissolveHundred) * 2 * DissolveHundred) / DissolveHundred) + DissolveHundred;
  };
  std::int32_t work = stretch(curve);
  std::int32_t tall = (work * DissolveScaleOne) / DissolveHundred;
  std::int32_t wide = ((10000 / work) * DissolveScaleOne) / DissolveHundred;
  wide = originalLerp(wide, wide * 50 / DissolveHundred, from, to, run.frame);
  if (curve > ScaleLeap) {
    work = stretch(ScaleLeap - (curve - ScaleLeap));
    tall = (work * DissolveScaleOne) / DissolveHundred;
    const float leap =
        static_cast<float>(static_cast<std::int32_t>(parts.stage.partnerHeight()) + LeapAbove);
    game::field::Field& field = parts.stage.desc().scene->field();
    field.actors().spacing().placeAt(field.actors().partner().entity(),
                                     glm::vec3{0.0F, leap, 0.0F} + run.savedFeet, run.sceneYaw);
  }
  parts.stage.stage().partnerScale =
      glm::vec3{static_cast<float>(wide), static_cast<float>(tall), static_cast<float>(wide)} /
      static_cast<float>(DissolveScaleOne);
}

void vanish(DeathParts& parts) {
  const DeathRun& run = parts.run;
  const game::partner::DeathScene& rules = run.rules.death;
  FieldFeature& scene = *parts.stage.desc().scene;
  scene.parts().actors.partnerSceneClip.playPartnerClip(rules.clips.vanish);
  parts.stage.stage().partnerHidden = true;
  parts.stage.stage().partnerScale = glm::vec3{1.0F};
  scene.field().actors().spacing().placeAt(scene.field().actors().partner().entity(), run.savedFeet,
                                           run.sceneYaw);
  parts.stage.show();
  parts.stage.playSound(rules.vanish.sound);
}

// The moments of the body breaking: its sounds, the squash, the vanish and the wake map's host.
void breakBody(DeathParts& parts) {
  const DeathRun& run = parts.run;
  const game::partner::DeathScene& rules = run.rules.death;
  DeathStage& stage = parts.stage;
  if (run.reached(rules.burst.frame)) {
    stage.playSound(rules.burst.sound);
  }
  if (run.reached(BreakSoundStop)) {
    stage.stopSounds();
  }
  if (run.reached(rules.sink.frame)) {
    stage.stopSounds();
    stage.playSound(rules.sink.sound);
  }
  if (run.frame > rules.sink.frame && run.frame < rules.vanish.frame) {
    squash(parts);
  }
  if (run.reached(rules.vanish.frame)) {
    vanish(parts);
  }
  if (run.reached(rules.rise.frame)) {
    stage.playSound(rules.rise.sound);
  }
  if (run.reached(rules.hostFrame)) {
    // dooa.c: DOOA_tickDissolve phase 0x66: ENTITY_TABLE[2]->isOnMap = 1, the wake map's first
    // character (the elder in his house) on black with the partner's remains.
    stage.stage().shownNpc = stage.wakeHost();
    stage.show();
  }
}

void endDissolve(DeathParts& parts) {
  DeathRun& run = parts.run;
  const DeathSceneDesc& desc = parts.stage.desc();
  parts.stage.stopSounds();
  // partnerTickDying (partner.c:673): DOOA_tick is over; the fishing comes back.
  if (desc.fishing != nullptr) {
    desc.fishing->setFishingEnabled();
  }
  if (run.storyScene) {
    // partnerTickDying ends: the story's death script runs on the wake map (the egg box) and asks
    // for the rebirth (partnerTickDying2); the partner stays gone on black until then.
    core::logDebug("[port:death] DOOA_tick (dooa.c:1699): the death is over, the story goes on");
    publishOn(desc.events, PartnerSceneEnded{.scene = PartnerSceneKind::Death});
    run.setPhase(DeathPhase::AwaitRebirth);
    return;
  }
  // Without the story's death script, which runs between the two in the original, the rebirth
  // follows at once.
  core::logDebug("[port:death] DOOA_getSequenceState (dooa.c:1745): rebirth as {}", run.baby);
  run.frame = 0;
  run.setPhase(DeathPhase::Rebirth);
}

} // namespace

void startDissolve(DeathParts& parts, bool livesLeft) {
  DeathRun& run = parts.run;
  const DeathSceneDesc& desc = parts.stage.desc();
  const game::partner::DeathScene& rules = run.rules.death;
  desc.session->audio().useSceneSounds(rules.soundBank);
  // partnerTickDying (partner.c:664): the fishing stops while DOOA_tick runs.
  if (desc.fishing != nullptr) {
    desc.fishing->setFishingDisabled();
  }
  run.deathMap = parts.stage.deathMap(run.rules.wakeMap);
  parts.effects.start(DeathFirstEffectSeed + run.effectSeed++);
  run.lives = livesLeft ? 1 : 0;
  if (livesLeft) {
    run.frame = 0;
    desc.scene->parts().actors.partnerSceneClip.playPartnerClip(rules.clips.alive);
  } else {
    run.frame = rules.mapFrame;
    parts.stage.stage().partnerHidden = true;
    parts.stage.show();
  }
  run.setPhase(DeathPhase::Dissolve);
}

void stepDissolve(DeathParts& parts) {
  DeathRun& run = parts.run;
  DeathStage& stage = parts.stage;
  const game::partner::DeathScene& rules = run.rules.death;
  // A partner with lives reaches the map frame from 0; one without starts on it and moves on first
  // (dooa.c:341: the check runs after the frame is counted).
  if (run.frame == (run.lives > 0 ? rules.mapFrame : rules.mapFrame + 1)) {
    enterBlack(parts);
  }
  // Phase 1: the camera comes round to the partner.
  parts.camera.move(stage, run.savedFeet, run.savedYaw, CameraInFrom, CameraInTo, run.frame);
  if (run.reached(rules.standFrame)) {
    standForScene(parts);
  }
  breakBody(parts);
  // Phase 3: the camera goes back to the wake map's view, which it then is.
  parts.camera.move(stage, run.savedFeet, run.sceneYaw, CameraBackFrom, CameraBackTo,
                    CameraBackMirror - run.frame);
  if (run.frame > CameraBackTo) {
    stage.stage().camera.reset();
  }
  FieldFeature& scene = *stage.desc().scene;
  parts.effects.dissolveStep(
      run.frame, scene.parts().overlays.sceneImages.partnerBody(),
      {.feet = scene.field().actors().partner().state().position, .height = stage.partnerHeight()});
  parts.effects.tickObjects();
  if (run.lives > 0) {
    stage.showIris(DissolveIrisEnd, run.frame);
  } else {
    stage.clearIris();
  }
  stage.showEffects(parts.effects, parts.camera.focal());
  if (run.frame >= rules.endFrame) {
    endDissolve(parts);
  }
}

} // namespace dwe::app
