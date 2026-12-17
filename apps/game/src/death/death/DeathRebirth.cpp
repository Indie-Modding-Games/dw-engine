#include <CoreLog.hpp>
#include <CoreMessage.hpp>
#include <FieldParts.hpp>
#include <GameSession.hpp>
#include <MapDocument.hpp>

#include <algorithm>
#include <optional>
#include <span>
#include <string_view>
#include <utility>
#include <vector>

#include "core/ui/Messages.hpp"
#include "death/death/DeathSteps.hpp"
#include "death/death/EggSkin.hpp"

namespace dwe::app {
namespace {

// fadeoutCLUT1's full level: the palettes are black.
constexpr float RebirthPaletteLevelMax = 255.0F;

void pickEgg(DeathParts& parts) {
  // The story's rebirth (partnerTickDying2) has already made the partner the new baby; with no
  // Reborn event seen, its egg is the first that hatches into it.
  DeathRun& run = parts.run;
  session::GameSession& session = *parts.stage.desc().session;
  run.baby = session.care().partnerView().species;
  const std::span<const game::partner::RebirthEgg> eggs = session.partner().lineage().eggs();
  const auto found = std::ranges::find(eggs, run.baby, &game::partner::RebirthEgg::baby);
  run.egg = found != eggs.end() ? static_cast<std::int32_t>(found - eggs.begin()) : 0;
  parts.skinnedEgg.clear();
}

// The pieces of the egg the rebirth shows and which egg of them: a base egg of TAMA.TMD, or the
// first one's painted by the egg's skin.
std::pair<const std::vector<std::vector<BodyFace>>*, std::int32_t> eggPieces(DeathParts& parts) {
  const std::span<const game::partner::RebirthEgg> eggs =
      parts.stage.desc().session->partner().lineage().eggs();
  SceneImages& images = parts.stage.desc().scene->parts().overlays.sceneImages;
  const std::vector<std::vector<BodyFace>>* pieces = images.sceneModelFaces(EggModel);
  const auto index = static_cast<std::size_t>(parts.run.egg);
  if (pieces == nullptr || index >= eggs.size()) {
    return {pieces, 0};
  }
  const game::partner::RebirthEgg& egg = eggs[index];
  if (egg.skin.empty()) {
    return {pieces, egg.shell};
  }
  if (parts.skinnedEgg.empty()) {
    const std::optional<rhi::TextureId> skin = images.sceneImage(egg.skin);
    if (!skin) {
      return {pieces, egg.shell};
    }
    parts.skinnedEgg = skinEggPieces(*pieces, *skin);
  }
  return {&parts.skinnedEgg, 0};
}

void swapInBaby(DeathParts& parts) {
  // reincarnatePartner: the new baby at the map's origin; the scenery and the player come back
  // from black.
  const DeathRun& run = parts.run;
  FieldFeature& scene = *parts.stage.desc().scene;
  core::logDebug("[port:death] reincarnatePartner (dooa.c:1103): draw {}", run.baby);
  if (!run.baby.empty()) {
    if (auto shown = scene.parts().actors.speciesModels.showPartnerSpecies(run.baby); !shown) {
      core::logWarning("{}", core::formatMessage(messages::PartnerModelNotShown, run.baby,
                                                 shown.error().message));
    }
  }
  game::field::Field& field = scene.field();
  const glm::vec3 toPlayer = field.actors().host().state().position;
  field.actors().spacing().placeAt(field.actors().partner().entity(), glm::vec3{0.0F},
                                   assets::yawOfDirection(toPlayer));
  // dooa.c:1108: DOOA_setOtherEntitiesVisible(1), ENTITY_TABLE[2] on, DOOA_showPlayerAndPartner
  // and then the partner off again (the egg stands for it until shownFrame): everyone who was on
  // the map before the death, the player included, is drawn again.
  parts.stage.stage() = {};
  parts.stage.stage().partnerHidden = true;
}

} // namespace

void beginRebirth(DeathParts& parts) {
  DeathRun& run = parts.run;
  DeathStage& stage = parts.stage;
  core::logDebug("[port:death] partnerTickDying2 (call_partner_routine 4): the rebirth");
  stage.desc().session->audio().useSceneSounds(run.rules.death.soundBank);
  stage.stage().sceneryHidden = true;
  stage.stage().partnerHidden = true;
  // The wake map's host, shown since the death's hostFrame, stays on black (nothing hides
  // ENTITY_TABLE[2] again before DOOA_tickRebirth brings everyone back at swapFrame).
  stage.stage().shownNpc = stage.wakeHost();
  stage.show();
  if (run.phase != DeathPhase::AwaitRebirth) {
    // The death's shards wait for the rebirth when the story played both.
    parts.effects.start(DeathFirstEffectSeed + run.effectSeed++);
  }
  run.frame = 0;
  run.setPhase(DeathPhase::Rebirth);
}

void stepRebirth(DeathParts& parts) {
  // The shards spiral up and close into the egg, which fills in, flashes and breaks around the new
  // baby (doo2.c).
  DeathRun& run = parts.run;
  DeathStage& stage = parts.stage;
  FieldFeature& scene = *stage.desc().scene;
  const game::partner::DeathScene& rules = run.rules.death;
  if (run.reached(1) && run.baby.empty()) {
    pickEgg(parts);
  }
  if (run.reached(rules.glow.frame)) {
    stage.stopSounds();
    stage.playSound(rules.glow.sound);
  }
  if (run.reached(rules.hatch.frame)) {
    stage.playSound(rules.hatch.sound);
  }
  if (run.reached(rules.swapFrame)) {
    swapInBaby(parts);
  }
  if (run.frame >= rules.swapFrame && run.frame < rules.shownFrame) {
    // fadeoutCLUT1 and the models' palettes from black (255) to their colours; the egg's light is
    // not faded.
    stage.stage().sceneryDarkness =
        static_cast<float>(deathLerpFrames(static_cast<std::int32_t>(RebirthPaletteLevelMax), 0,
                                           rules.swapFrame, rules.shownFrame, run.frame)) /
        RebirthPaletteLevelMax;
  }
  if (run.reached(rules.shownFrame)) {
    stage.stage() = {};
    scene.parts().actors.partnerSceneClip.playPartnerClip(rules.clips.reborn);
  }
  const auto [pieces, slot] = eggPieces(parts);
  parts.effects.rebirthStep(run.frame, slot, pieces);
  parts.effects.tickObjects();
  // Each egg piece that breaks plays the sparkle (DOOA_tickRebirth: playSound(8, 7)).
  for (std::int32_t piece = parts.effects.takePieceBreaks(); piece > 0; --piece) {
    stage.playSound(rules.sparkleSound);
  }
  stage.showEffects(parts.effects, parts.camera.focal());
  if (run.reached(rules.finishFrame)) {
    scene.parts().actors.partnerSceneClip.playPartnerClip(rules.clips.finish);
    run.waitFrames = 0;
    run.setPhase(DeathPhase::RebirthFinish);
  }
}

} // namespace dwe::app
