#include "evolution/scene/EvolutionScene.hpp"

#include <CoreLog.hpp>
#include <FieldParts.hpp>

#include <array>
#include <optional>
#include <utility>

namespace dwe::app {
namespace {

using EvolutionEventKind = game::partner::EventKind;
using game::partner::PartnerEvent;

// Not in the original: a scene clip that never ends (a model whose last clip repeats) gives the
// field back after this many frames instead of holding it forever.
constexpr std::int32_t EvolutionClipWaitGuardFrames = 200;
// The first seed of the effects' rolls (libc rand's increment); each scene takes the next.
constexpr std::uint32_t FirstEffectSeed = 0x3039;
// The partner's sound slots: its voices (sound/vlall) and its own bank (sound/vball).
constexpr std::int64_t EvolutionPartnerVoiceSlot = 3;
constexpr std::int64_t PartnerBankSlot = 4;

// The field's map change and fade in go on under the scene, as the original draws its fades on
// every frame: the screen never stays black for the whole scene.
void runFieldFade(FieldFeature& scene, float seconds) {
  if (scene.field().transition().mapChangePending()) {
    scene.tick({}, seconds);
    scene.finishTick();
    return;
  }
  scene.field().transition().fade().tick(seconds);
}

// tickEvoSequenceLoading state 0 (main/evl.c:41): the ready clip and the evolving bubble
// (addConditionBubble(7), main/evl.c:47), which bubbleFrame counts from this frame on.
void stepGlowing(EvolutionParts& parts) {
  EvolutionRun& run = parts.run;
  if (run.frame >= run.rules.waitFrames) {
    parts.desc.scene->parts().actors.partnerSceneClip.playPartnerClip(run.rules.clips.ready);
    core::logDebug("[port:evolution] tickEvoSequenceLoading (main/evl.c:47): evolving bubble "
                   "over {}",
                   run.drawn);
    run.setPhase(EvolutionPhase::Gathering);
  }
}

} // namespace

const char* evolutionPhaseName(EvolutionPhase phase) {
  constexpr std::array<const char*, 10> Names{"idle",      "approaching", "glowing",  "gathering",
                                              "dimming",   "closing",     "bursting", "restoring",
                                              "finishing", "cancelling"};
  const auto index = static_cast<std::uint8_t>(phase);
  return index < Names.size() ? Names.at(index) : "?";
}

void EvolutionRun::setPhase(EvolutionPhase next) {
  core::logDebug("[port:evolution] EVL_tickEvoSequence (evl.c:345): {} -> {} at frame {}",
                 evolutionPhaseName(phase), evolutionPhaseName(next), frame);
  phase = next;
  if (next == EvolutionPhase::Glowing || next == EvolutionPhase::Gathering ||
      next == EvolutionPhase::Dimming) {
    frame = 0;
  }
}

EvolutionParts::EvolutionParts(const EvolutionSceneDesc& sceneDesc) : desc(sceneDesc) {
  run.drawn = sceneDesc.session->care().partnerView().species;
}

EvolutionScene::EvolutionScene(const EvolutionSceneDesc& desc) : parts_(desc) {}

bool EvolutionScene::takeEvent(const PartnerEvent& event) {
  const EvolutionSceneDesc& desc = parts_.desc;
  const std::string species = desc.session->care().partnerView().species;
  if (event.kind == EvolutionEventKind::Reborn) {
    parts_.run.drawn = species;
    return false;
  }
  if (event.kind != EvolutionEventKind::Evolved) {
    return false;
  }
  if (std::exchange(parts_.cancel.committed, false)) {
    return true;
  }
  if (desc.evolution == nullptr || desc.evolution->parts().catalog.sceneRules() == nullptr ||
      desc.frameSeconds <= 0.0) {
    return false;
  }
  start(species);
  return true;
}

std::vector<PartnerEvent> EvolutionScene::take(std::span<const PartnerEvent> events) {
  const EvolutionSceneDesc& desc = parts_.desc;
  std::vector<PartnerEvent> rest;
  for (const PartnerEvent& event : events) {
    if (!takeEvent(event)) {
      rest.push_back(event);
    }
  }
  if (active() || desc.evolution == nullptr) {
    return rest;
  }
  if (const auto held = desc.evolution->parts().hold.heldTarget()) {
    if (desc.evolution->parts().catalog.sceneRules() != nullptr && desc.frameSeconds > 0.0) {
      start(*held);
      parts_.cancel.heldScene = true;
    } else {
      desc.evolution->parts().actions.commitHeld(*desc.session);
    }
  }
  return rest;
}

void EvolutionScene::start(const std::string& target) {
  EvolutionRun& run = parts_.run;
  const EvolutionSceneDesc& desc = parts_.desc;
  if (active()) {
    // A second evolution during the scene only changes the form it ends on.
    core::logDebug("[port:evolution] getEvoSequenceState (main/evl.c:77): retarget {} -> {}",
                   run.target, target);
    run.target = target;
    return;
  }
  run.target = target;
  parts_.cancel = {};
  run.rules = *desc.evolution->parts().catalog.sceneRules();
  core::logDebug("[port:evolution] partnerTickEvolving (partner.c:741): scene {} -> {}", run.drawn,
                 run.target);
  parts_.stage = {};
  run.pendingSeconds = 0.0;
  run.burstClipPlaying = false;
  // The partner is the new form already, but until getEvoSequenceState its sound slots still hold
  // the old form's banks.
  desc.session->audio().keepPartnerSounds(EvolutionPartnerVoiceSlot, run.drawn);
  desc.session->audio().keepPartnerSounds(PartnerBankSlot, run.drawn);
  // partnerTickEvolving (partner.c:751): the fishing stops for the scene.
  if (desc.fishing != nullptr) {
    desc.fishing->setFishingDisabled();
  }
  run.approachPending = true;
  run.setPhase(EvolutionPhase::Approaching);
}

void EvolutionScene::approach(float seconds) {
  FieldFeature& scene = *parts_.desc.scene;
  game::field::Field& field = scene.field();
  if (std::exchange(parts_.run.approachPending, false)) {
    if (field.stage().holds().heldByScript()) {
      // The script holds the two and moves them itself (its routines 2 and 10 evolve the partner):
      // the scene starts where the partner stands, once a warp the script queued has landed.
      if (field.transition().mapChangePending()) {
        parts_.run.approachPending = true;
        runFieldFade(scene, seconds);
        return;
      }
      core::logDebug("[port:evolution] partnerTickEvolving (partner.c:758): a script holds the "
                     "partner, no walk");
      glow();
      return;
    }
    // partner.c:746-756: sub state 0 stops the game time, closes the menus and holds the player,
    // who turns to the partner; the partner walks (clip 2) toward the player.
    field.stage().holds().holdForCare(true, game::field::CareClock::Stops);
    parts_.run.heldField = true;
    field.actors().playerFacePartner();
    field.actors().care().walkUp();
  }
  scene.tick({}, seconds);
  scene.finishTick();
  if (field.actors().care().walking()) {
    return;
  }
  // partner.c:758-768: sub state 1, the partner turns to the player every frame until
  // getPartnerTamerCloseness > 0, then getEvoSequenceState.
  field.actors().faceEachOther();
  core::logDebug("[port:evolution] partnerTickEvolving (partner.c:761): the partner is near the "
                 "player");
  glow();
}

void EvolutionScene::glow() {
  EvolutionRun& run = parts_.run;
  const EvolutionSceneDesc& desc = parts_.desc;
  // EVL_initEvoSequence: the order the bones break in, the squares on the partner's feet.
  run.effectSeed = run.effectSeed == 0 ? FirstEffectSeed : run.effectSeed + 1;
  const FieldFeature& field = *desc.scene;
  parts_.effects.start(field.parts().overlays.sceneImages.partnerBody().boneCount(),
                       field.field().actors().partner().state().position, run.effectSeed);
  // getEvoSequenceState: the idle clip, the scene's sound bank in slot 8.
  desc.scene->parts().actors.partnerSceneClip.playPartnerClip(run.rules.clips.idle);
  desc.session->audio().useSceneSounds(run.rules.soundBank);
  // getEvoSequenceState (main/evl.c:107): loadVLALL loads the new form's vball into slot 4 now,
  // but only reads its vlall: slot 3 keeps the old form's voices until the swap.
  // A held evolution has not changed the partner yet: the slot takes the new form's bank by name.
  desc.session->audio().keepPartnerSounds(
      PartnerBankSlot,
      parts_.cancel.heldScene ? std::optional<std::string>{run.target} : std::nullopt);
  run.pendingSeconds = 0.0;
  run.setPhase(EvolutionPhase::Glowing);
}

void EvolutionScene::tick(double seconds) {
  if (!active()) {
    return;
  }
  EvolutionRun& run = parts_.run;
  if (run.phase == EvolutionPhase::Approaching) {
    approach(static_cast<float>(seconds));
    return;
  }
  runFieldFade(*parts_.desc.scene, static_cast<float>(seconds));
  run.pendingSeconds += seconds;
  const double frameSeconds = parts_.desc.frameSeconds;
  while (active() && run.pendingSeconds >= frameSeconds) {
    run.pendingSeconds -= frameSeconds;
    step();
  }
}

void EvolutionScene::step() {
  EvolutionRun& run = parts_.run;
  FieldFeature& scene = *parts_.desc.scene;
  if (run.phase == EvolutionPhase::Cancelling) {
    stepCancelling(parts_);
    return;
  }
  if (stepCancelHold(parts_)) {
    return;
  }
  // evl.c:376: the burst clip goes on with the ready one once it ends.
  if (run.burstClipPlaying && scene.parts().actors.partnerSceneClip.partnerClipFinished()) {
    run.burstClipPlaying = false;
    scene.parts().actors.partnerSceneClip.playPartnerClip(run.rules.clips.ready);
  }
  switch (run.phase) {
  case EvolutionPhase::Glowing:
    stepGlowing(parts_);
    break;
  case EvolutionPhase::Gathering:
    if (run.frame >= run.rules.waitFrames) {
      run.setPhase(EvolutionPhase::Dimming);
    }
    break;
  case EvolutionPhase::Dimming:
    stepDimming(parts_);
    break;
  case EvolutionPhase::Closing:
    stepClosing(parts_);
    showEvolutionEffects(parts_);
    break;
  case EvolutionPhase::Bursting:
    // evl.c:420: the effects of state 2 run before the camera and the growth.
    parts_.effects.step(run.frame, scene.parts().overlays.sceneImages.partnerBody());
    playEffectSounds(parts_);
    stepBursting(parts_);
    if (run.phase == EvolutionPhase::Bursting) {
      showEvolutionEffects(parts_);
    }
    break;
  case EvolutionPhase::Restoring:
    restoreScenery(parts_);
    break;
  case EvolutionPhase::Finishing:
    run.waitFrames += 1;
    if (scene.parts().actors.partnerSceneClip.partnerClipFinished() ||
        run.waitFrames >= EvolutionClipWaitGuardFrames) {
      finishEvolution(parts_);
      return;
    }
    break;
  case EvolutionPhase::Idle:
  case EvolutionPhase::Approaching:
  case EvolutionPhase::Cancelling:
    return;
  }
  run.frame += 1;
}

std::optional<float> EvolutionScene::cancelPrompt() const {
  if (!active() || !cancelWindow(parts_)) {
    return std::nullopt;
  }
  return parts_.cancel.hold.fill();
}

void EvolutionScene::skip() {
  EvolutionRun& run = parts_.run;
  if (!active() || run.phase == EvolutionPhase::Cancelling) {
    return;
  }
  commitHeld(parts_);
  core::logDebug("[port:evolution] skip: the scene ends at {} frame {} as {}",
                 evolutionPhaseName(run.phase), run.frame, run.target);
  // restore's state 3 to 4 (evl.c:569) without its last clip, then the end (partner.c:774). A
  // skip before the roar would leave the burst's sounds looping: they stop with the scene.
  stopEvolutionSounds(parts_);
  parts_.stage = {};
  parts_.desc.scene->setStage(parts_.stage);
  parts_.effects.clear();
  parts_.desc.session->audio().useSceneSounds(std::nullopt);
  run.burstClipPlaying = false;
  finishEvolution(parts_);
}

void finishEvolution(EvolutionParts& parts) {
  EvolutionRun& run = parts.run;
  const EvolutionSceneDesc& desc = parts.desc;
  // partnerTickEvolving (partner.c:774): the game time and the player go on.
  core::logDebug("[port:evolution] partnerTickEvolving (partner.c:774): scene ends as {}",
                 run.drawn);
  commitHeld(parts);
  // Nothing the scene played outlives it.
  stopEvolutionSounds(parts);
  if (run.drawn != run.target) {
    drawNewForm(parts);
  }
  desc.session->audio().keepPartnerSounds(EvolutionPartnerVoiceSlot, std::nullopt);
  desc.session->audio().keepPartnerSounds(PartnerBankSlot, std::nullopt);
  desc.scene->parts().actors.partnerSceneClip.playPartnerClip(std::nullopt);
  desc.scene->setStage({});
  // partnerTickEvolving (partner.c:780): and comes back.
  if (desc.fishing != nullptr) {
    desc.fishing->setFishingEnabled();
  }
  // partner.c:782-788: the player goes on (tamerSetState(0)), unless a script holds it.
  if (std::exchange(run.heldField, false)) {
    desc.scene->field().stage().holds().holdForCare(false);
  }
  run.approachPending = false;
  run.setPhase(EvolutionPhase::Idle);
}

} // namespace dwe::app
