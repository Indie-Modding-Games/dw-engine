#include "evolution/scene/EvolutionScene.hpp"

#include <dwe/core/log.hpp>
#include <dwe/core/message.hpp>
#include <dwe/render/camera.hpp>
#include <dwe/render/map_camera.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>
#include <optional>
#include <utility>

#include "core/ui/Messages.hpp"

namespace dwe::app {
namespace {

using game::partner::EventKind;
using game::partner::PartnerEvent;

// The original's fixed point: 4096 is 1.
constexpr std::int32_t FixedOne = 4096;
constexpr float FixedOneF = 4096.0F;
// Not in the original: a scene clip that never ends (a model whose last clip repeats) gives the
// field back after this many frames instead of holding it forever.
constexpr std::int32_t ClipWaitGuardFrames = 200;
// State 0 (evl.c:384): the map's and the other characters' palettes go to black, 0 to 255 over
// the dimming's frames.
constexpr std::int32_t PaletteLevelMax = 0xFF;
// The scene's images: the glow of the flashes and the rays' streak (DEFEFF's palette 1).
constexpr std::string_view GlowImage = "texture/etcdat/spot256";
constexpr std::string_view SparkImage = "texture/etcdat/defeff?palette=1";
// The first seed of the effects' rolls (libc rand's increment); each scene takes the next.
constexpr std::uint32_t FirstEffectSeed = 0x3039;
constexpr std::uint32_t BitsPerMask = 64;
// The partner's sound slots: its voices (sound/vlall) and its own bank (sound/vball).
constexpr std::int64_t PartnerVoiceSlot = 3;
constexpr std::int64_t PartnerBankSlot = 4;
// Hold to cancel (CancelHold): the stop fades the screen to black over CancelFadeFrames
// (Horizon's evolution cancel, MIT).
constexpr std::int32_t CancelFadeFrames = 16;

float progress(std::int32_t from, std::int32_t to, std::int32_t frame) {
  return std::clamp(static_cast<float>(frame - from) / static_cast<float>(to - from), 0.0F, 1.0F);
}

const char* phaseName(std::uint8_t phase) {
  constexpr std::array<const char*, 10> Names{"idle",      "approaching", "glowing",  "gathering",
                                              "dimming",   "closing",     "bursting", "restoring",
                                              "finishing", "cancelling"};
  return phase < Names.size() ? Names.at(phase) : "?";
}

} // namespace

EvolutionScene::EvolutionScene(const EvolutionSceneDesc& desc)
    : session_(desc.session), scene_(desc.scene), species_(desc.species),
      evolution_(desc.evolution), fishing_(desc.fishing), frameSeconds_(desc.frameSeconds),
      drawn_(desc.session->partnerView().species) {}

std::vector<PartnerEvent> EvolutionScene::take(std::span<const PartnerEvent> events) {
  std::vector<PartnerEvent> rest;
  for (const PartnerEvent& event : events) {
    const std::string species = session_->partnerView().species;
    if (event.kind == EventKind::Evolved && evolution_ != nullptr &&
        evolution_->sceneRules() != nullptr && frameSeconds_ > 0.0) {
      start(species);
      continue;
    }
    if (event.kind == EventKind::Reborn) {
      drawn_ = species;
    }
    rest.push_back(event);
  }
  if (!active() && evolution_ != nullptr) {
    if (const auto held = evolution_->heldTarget()) {
      if (evolution_->sceneRules() != nullptr && frameSeconds_ > 0.0) {
        start(*held);
        heldScene_ = true;
      } else {
        evolution_->commitHeld(*session_);
      }
    }
  }
  return rest;
}

void EvolutionScene::start(const std::string& target) {
  if (active()) {
    // A second evolution during the scene only changes the form it ends on.
    core::logDebug("[port:evolution] getEvoSequenceState (main/evl.c:77): retarget {} -> {}",
                   target_, target);
    target_ = target;
    return;
  }
  target_ = target;
  heldScene_ = false;
  cancelDown_ = false;
  cancelHold_.reset();
  cancelFade_ = 0;
  rules_ = *evolution_->sceneRules();
  core::logDebug("[port:evolution] partnerTickEvolving (partner.c:741): scene {} -> {}", drawn_,
                 target_);
  stage_ = {};
  pendingSeconds_ = 0.0;
  burstClipPlaying_ = false;
  // The partner is the new form already, but until getEvoSequenceState its sound slots still hold
  // the old form's banks.
  session_->keepPartnerSounds(PartnerVoiceSlot, drawn_);
  session_->keepPartnerSounds(PartnerBankSlot, drawn_);
  // partnerTickEvolving (partner.c:751): the fishing stops for the scene.
  if (fishing_ != nullptr) {
    fishing_->setFishingDisabled();
  }
  approachPending_ = true;
  setPhase(Phase::Approaching);
}

void EvolutionScene::approach(float seconds) {
  game::field::Field& field = scene_->field();
  if (std::exchange(approachPending_, false)) {
    if (field.heldByScript()) {
      // The script holds the two and moves them itself (its routines 2 and 10 evolve the partner):
      // the scene starts where the partner stands, once a warp the script queued has landed.
      if (field.mapChangePending()) {
        approachPending_ = true;
        runFieldFade(seconds);
        return;
      }
      core::logDebug("[port:evolution] partnerTickEvolving (partner.c:758): a script holds the "
                     "partner, no walk");
      glow();
      return;
    }
    // partner.c:746-756: sub state 0 stops the game time, closes the menus and holds the player,
    // who turns to the partner; the partner walks (clip 2) toward the player.
    field.holdForCare(true, game::field::CareClock::Stops);
    heldField_ = true;
    field.playerFacePartner();
    field.walkPartnerUp();
  }
  scene_->tick({}, seconds);
  scene_->finishTick();
  if (field.partnerWalking()) {
    return;
  }
  // partner.c:758-768: sub state 1, the partner turns to the player every frame until
  // getPartnerTamerCloseness > 0, then getEvoSequenceState.
  field.faceEachOther();
  core::logDebug("[port:evolution] partnerTickEvolving (partner.c:761): the partner is near the "
                 "player");
  glow();
}

void EvolutionScene::runFieldFade(float seconds) {
  if (scene_->field().mapChangePending()) {
    scene_->tick({}, seconds);
    scene_->finishTick();
    return;
  }
  scene_->field().tickFadeIn(seconds);
}

void EvolutionScene::glow() {
  // EVL_initEvoSequence: the order the bones break in, the squares on the partner's feet.
  effectSeed_ = effectSeed_ == 0 ? FirstEffectSeed : effectSeed_ + 1;
  const FieldScene& field = *scene_;
  effects_.start(field.partnerBody().boneCount(), field.field().partner().position, effectSeed_);
  // getEvoSequenceState: the idle clip, the scene's sound bank in slot 8.
  scene_->playPartnerClip(rules_.clips.idle);
  session_->useSceneSounds(rules_.soundBank);
  // getEvoSequenceState (main/evl.c:107): loadVLALL loads the new form's vball into slot 4 now,
  // but only reads its vlall: slot 3 keeps the old form's voices until the swap.
  // A held evolution has not changed the partner yet: the slot takes the new form's bank by name.
  session_->keepPartnerSounds(PartnerBankSlot,
                              heldScene_ ? std::optional<std::string>{target_} : std::nullopt);
  pendingSeconds_ = 0.0;
  setPhase(Phase::Glowing);
}

void EvolutionScene::tick(double seconds) {
  if (!active()) {
    return;
  }
  if (phase_ == Phase::Approaching) {
    approach(static_cast<float>(seconds));
    return;
  }
  runFieldFade(static_cast<float>(seconds));
  pendingSeconds_ += seconds;
  while (active() && pendingSeconds_ >= frameSeconds_) {
    pendingSeconds_ -= frameSeconds_;
    step();
  }
}

void EvolutionScene::setPhase(Phase phase) {
  core::logDebug("[port:evolution] EVL_tickEvoSequence (evl.c:345): {} -> {} at frame {}",
                 phaseName(static_cast<std::uint8_t>(phase_)),
                 phaseName(static_cast<std::uint8_t>(phase)), frame_);
  phase_ = phase;
  if (phase == Phase::Glowing || phase == Phase::Gathering || phase == Phase::Dimming) {
    frame_ = 0;
  }
}

void EvolutionScene::playSound(std::int32_t sound) {
  sounds_.play(session_->sound(), sound);
}

void EvolutionScene::stopSounds() {
  sounds_.stopAll(session_->sound());
}

void EvolutionScene::step() {
  // evl.c:376: the burst clip goes on with the ready one once it ends.
  if (phase_ == Phase::Cancelling) {
    stepCancelling();
    return;
  }
  if (stepCancelHold()) {
    return;
  }
  if (burstClipPlaying_ && scene_->partnerClipFinished()) {
    burstClipPlaying_ = false;
    scene_->playPartnerClip(rules_.clips.ready);
  }
  switch (phase_) {
  case Phase::Glowing:
    // tickEvoSequenceLoading state 0 (main/evl.c:41): the ready clip and the evolving bubble
    // (addConditionBubble(7), main/evl.c:47), which bubbleFrame counts from this frame on.
    if (frame_ >= rules_.waitFrames) {
      scene_->playPartnerClip(rules_.clips.ready);
      core::logDebug("[port:evolution] tickEvoSequenceLoading (main/evl.c:47): evolving bubble "
                     "over {}",
                     drawn_);
      setPhase(Phase::Gathering);
    }
    break;
  case Phase::Gathering:
    if (frame_ >= rules_.waitFrames) {
      setPhase(Phase::Dimming);
    }
    break;
  case Phase::Dimming:
    // State 0: the map's and the other characters' palettes fade to black over these frames, and
    // the scenery goes at their end.
    stage_.sceneryDarkness =
        frame_ < rules_.dimFrames
            ? static_cast<float>(originalLerp(0, PaletteLevelMax, 0, rules_.dimFrames, frame_)) /
                  static_cast<float>(PaletteLevelMax)
            : 1.0F;
    scene_->setStage(stage_);
    if (frame_ >= rules_.dimFrames) {
      stage_.sceneryDarkness = 0.0F;
      const render::MapCamera& map = scene_->mapCamera();
      mapEye_ = map.desc().eye;
      mapTarget_ = map.desc().target;
      mapProjection_ = map.projection();
      mapFocalLength_ = map.desc().focalLength;
      camera_ = {.eye = mapEye_, .target = mapTarget_};
      focalLength_ = mapFocalLength_;
      drop_ = 0.0F;
      recentre_ = 0.0F;
      // evl.c:400: EVL_setOtherEntitiesVisible(0) and setMapLayerEnabled(0): the player and every
      // NPC off the map, only the partner on black (FieldStage::showsPlayer). The stage only masks
      // the drawing, so whoever was hidden before stays hidden after, as the saved isOnMap table
      // of the original keeps it.
      stage_.sceneryHidden = true;
      scene_->setStage(stage_);
      setPhase(Phase::Closing);
    }
    break;
  case Phase::Closing:
    stepClosing();
    showEffects();
    break;
  case Phase::Bursting:
    // evl.c:420: the effects of state 2 run before the camera and the growth.
    effects_.step(frame_, scene_->partnerBody());
    playEffectSounds();
    stepBursting();
    if (phase_ == Phase::Bursting) {
      showEffects();
    }
    break;
  case Phase::Restoring:
    restore();
    break;
  case Phase::Finishing:
    waitFrames_ += 1;
    if (scene_->partnerClipFinished() || waitFrames_ >= ClipWaitGuardFrames) {
      finish();
      return;
    }
    break;
  case Phase::Idle:
  case Phase::Approaching:
  case Phase::Cancelling:
    return;
  }
  frame_ += 1;
}

bool EvolutionScene::cancelWindow() const {
  return heldScene_ && evolution_->heldTarget() &&
         (phase_ == Phase::Closing || (phase_ == Phase::Bursting && frame_ < rules_.grow.from));
}

std::optional<float> EvolutionScene::cancelPrompt() const {
  if (!active() || !cancelWindow()) {
    return std::nullopt;
  }
  return cancelHold_.fill();
}

bool EvolutionScene::stepCancelHold() {
  if (!heldScene_) {
    return false;
  }
  if (!cancelWindow()) {
    if (phase_ == Phase::Bursting || phase_ == Phase::Restoring || phase_ == Phase::Finishing ||
        !evolution_->heldTarget()) {
      commitHeld();
    }
    return false;
  }
  if (!cancelHold_.step(cancelDown_)) {
    return false;
  }
  core::logInfo("[evolution] hold to cancel: {} stops at {} frame {}", target_,
                phaseName(static_cast<std::uint8_t>(phase_)), frame_);
  stopSounds();
  cancelFade_ = 0;
  setPhase(Phase::Cancelling);
  return true;
}

void EvolutionScene::commitHeld() {
  if (!std::exchange(heldScene_, false)) {
    return;
  }
  cancelHold_.reset();
  evolution_->commitHeld(*session_);
}

void EvolutionScene::stepCancelling() {
  game::field::Field& field = scene_->field();
  const game::field::TransitionRules& transition = field.rules().transition;
  cancelFade_ += 1;
  field.holdShade(transition.shadeMax * std::min(cancelFade_, CancelFadeFrames) / CancelFadeFrames);
  if (cancelFade_ < CancelFadeFrames) {
    return;
  }
  evolution_->cancelHeld();
  heldScene_ = false;
  cancelHold_.reset();
  target_ = drawn_;
  stage_ = {};
  scene_->setStage(stage_);
  effects_.clear();
  session_->useSceneSounds(std::nullopt);
  burstClipPlaying_ = false;
  field.releaseShade();
  finish();
}

void EvolutionScene::stepClosing() {
  // EVL_updateEvoCamera (evl.c:702): aim at the partner, move in, then circle it.
  const game::evolution::EvolutionSceneCamera& rules = rules_.camera;
  const Size size = sizeOf(drawn_);
  if (frame_ >= rules_.dimFrames && frame_ <= rules_.cameraMoveEnd) {
    orbitAngle_ = rules.startAngle;
    const Orbit orbit = orbitAt(size);
    if (frame_ <= rules_.cameraAimEnd) {
      const float t = progress(rules_.dimFrames, rules_.cameraAimEnd, frame_);
      camera_.target = glm::mix(mapTarget_, orbit.target, t);
      recentre_ = t;
    } else {
      const float t = progress(rules_.cameraAimEnd, rules_.cameraMoveEnd, frame_);
      camera_.eye = glm::mix(mapEye_, orbit.eye, t);
      const std::int32_t drop = originalLerp(0, rules.maxDrop, 0, rules.dropHeight,
                                             static_cast<std::int32_t>(size.height));
      drop_ = static_cast<float>(
          originalLerp(0, drop, rules_.cameraAimEnd, rules_.cameraMoveEnd, frame_));
      focalLength_ = glm::mix(mapFocalLength_, static_cast<float>(rules.focalLength), t);
    }
  } else if (frame_ > rules_.cameraMoveEnd) {
    orbitAngle_ += rules.angleStep;
    camera_ = orbitAt(size);
  }
  showCamera();
  if (frame_ == rules_.burstFrame) {
    for (const std::int32_t sound : rules_.burstSounds) {
      playSound(sound);
    }
    scene_->playPartnerClip(rules_.clips.burst);
    burstClipPlaying_ = true;
    // evl.c:419: the first bone breaks on the frame state 2 starts.
    effects_.burst(frame_, scene_->partnerBody());
    playEffectSounds();
    setPhase(Phase::Bursting);
  }
}

void EvolutionScene::stepBursting() {
  // State 2 (evl.c:410); its particles, shards and flashes are not drawn yet.
  const game::evolution::EvolutionSceneCamera& rules = rules_.camera;
  const Size size = grownSize();
  if (frame_ > rules_.orbitEase.from) {
    orbitAngle_ +=
        frame_ > rules_.orbitEase.to
            ? rules.angleStep
            : originalLerp(0, rules.angleStep, rules_.orbitEase.from, rules_.orbitEase.to, frame_);
    camera_ = orbitAt(size);
    showCamera();
  }
  if (frame_ >= rules_.grow.from && frame_ < rules_.grow.to) {
    const Size from = sizeOf(drawn_);
    const Size to = sizeOf(target_);
    const auto ratio = [](float next, float now) {
      return now > 0.0F ? static_cast<std::int32_t>((next * FixedOneF) / now) : FixedOne;
    };
    const auto scaleAt = [&](std::int32_t target) {
      return static_cast<float>(
                 originalLerp(FixedOne, target, rules_.grow.from, rules_.grow.to, frame_)) /
             FixedOneF;
    };
    const float across = scaleAt(ratio(to.radius, from.radius));
    stage_.partnerScale = {across, scaleAt(ratio(to.height, from.height)), across};
    scene_->setStage(stage_);
  }
  if (frame_ == rules_.roarFrame) {
    // evl.c:503: stopSound, then the roar: the burst's sounds loop until they are stopped here.
    stopSounds();
    playSound(rules_.roarSound);
  }
  if (frame_ == rules_.swapFrame) {
    drawNewForm();
  }
  if (frame_ >= rules_.endFrame) {
    // State 3: the map's camera comes back.
    stage_.camera.reset();
    scene_->setStage(stage_);
    setPhase(Phase::Restoring);
  }
}

void EvolutionScene::drawNewForm() {
  // EVL_applyEvolution (evl.c:1332): the new form, at its own size, idle.
  core::logDebug("[port:evolution] EVL_applyEvolution (evl.c:1332): draw {} at frame {}", target_,
                 frame_);
  if (auto shown = scene_->showPartnerSpecies(target_); !shown) {
    core::logWarning(
        "{}", core::formatMessage(messages::PartnerModelNotShown, target_, shown.error().message));
  }
  drawn_ = target_;
  // evl.c:539: the new form's voices reach slot 3 with the new model.
  session_->keepPartnerSounds(PartnerVoiceSlot, std::nullopt);
  stage_.partnerScale = glm::vec3{1.0F};
  scene_->setStage(stage_);
  burstClipPlaying_ = false;
  scene_->playPartnerClip(rules_.clips.idle);
}

void EvolutionScene::restore() {
  // State 3 to 4 (evl.c:569): EVL_setOtherEntitiesVisible(1) and setMapLayerEnabled(1), the
  // scenery and the player come back, the map's sound bank, and the partner plays its last clip.
  stage_ = {};
  scene_->setStage(stage_);
  effects_.clear();
  session_->useSceneSounds(std::nullopt);
  scene_->playPartnerClip(rules_.clips.finish);
  waitFrames_ = 0;
  setPhase(Phase::Finishing);
}

void EvolutionScene::skip() {
  if (!active() || phase_ == Phase::Cancelling) {
    return;
  }
  commitHeld();
  core::logDebug("[port:evolution] skip: the scene ends at {} frame {} as {}",
                 phaseName(static_cast<std::uint8_t>(phase_)), frame_, target_);
  // restore's state 3 to 4 (evl.c:569) without its last clip, then the end (partner.c:774). A
  // skip before the roar would leave the burst's sounds looping: they stop with the scene.
  stopSounds();
  stage_ = {};
  scene_->setStage(stage_);
  effects_.clear();
  session_->useSceneSounds(std::nullopt);
  burstClipPlaying_ = false;
  finish();
}

void EvolutionScene::finish() {
  // partnerTickEvolving (partner.c:774): the game time and the player go on.
  core::logDebug("[port:evolution] partnerTickEvolving (partner.c:774): scene ends as {}", drawn_);
  commitHeld();
  // Nothing the scene played outlives it.
  stopSounds();
  if (drawn_ != target_) {
    drawNewForm();
  }
  session_->keepPartnerSounds(PartnerVoiceSlot, std::nullopt);
  session_->keepPartnerSounds(PartnerBankSlot, std::nullopt);
  scene_->playPartnerClip(std::nullopt);
  scene_->setStage({});
  // partnerTickEvolving (partner.c:780): and comes back.
  if (fishing_ != nullptr) {
    fishing_->setFishingEnabled();
  }
  // partner.c:782-788: the player goes on (tamerSetState(0)), unless a script holds it.
  if (std::exchange(heldField_, false)) {
    scene_->field().holdForCare(false);
  }
  approachPending_ = false;
  setPhase(Phase::Idle);
}

void EvolutionScene::playEffectSounds() {
  for (const std::int32_t sound : effects_.takeSounds()) {
    playSound(sound);
  }
}

void EvolutionScene::showEffects() {
  effects_.tickObjects();
  const EvolutionBody& body = scene_->partnerBody();
  EvolutionView view{.frame = {},
                     .focalLength = focalLength_,
                     .images = {.white = scene_->whiteTexture(),
                                .glow = scene_->sceneImage(GlowImage),
                                .spark = scene_->sceneImage(SparkImage)}};
  if (stage_.camera) {
    view.frame = {.view = stage_.camera->view,
                  .projection = stage_.camera->projection,
                  .pixelScale = scene_->mapCamera().scale()};
  }
  stage_.prims = stage_.camera ? effects_.draw(body, view) : std::vector<ScenePrim>{};
  stage_.partnerLift = effects_.lift();
  stage_.partnerHiddenBones = 0;
  for (std::uint32_t bone = 0; bone < body.boneCount() && bone < BitsPerMask; ++bone) {
    if (effects_.boneWired(bone)) {
      stage_.partnerHiddenBones |= std::uint64_t{1} << bone;
    }
  }
  scene_->setStage(stage_);
}

EvolutionScene::Size EvolutionScene::sizeOf(std::string_view species) const {
  const assets::DigimonRow* row = species_ != nullptr ? species_->find(species) : nullptr;
  if (row == nullptr) {
    return {};
  }
  return {.radius = static_cast<float>(row->radius), .height = static_cast<float>(row->height)};
}

EvolutionScene::Size EvolutionScene::grownSize() const {
  const Size from = sizeOf(drawn_);
  const Size to = sizeOf(target_);
  if (frame_ < rules_.grow.from) {
    return from;
  }
  if (frame_ >= rules_.grow.to) {
    return to;
  }
  const auto at = [&](float start, float end) {
    return static_cast<float>(originalLerp(static_cast<std::int32_t>(start),
                                           static_cast<std::int32_t>(end), rules_.grow.from,
                                           rules_.grow.to, frame_));
  };
  return {.radius = at(from.radius, to.radius), .height = at(from.height, to.height)};
}

EvolutionScene::Orbit EvolutionScene::orbitAt(Size size) const {
  // EVL_calculateCameraVectors (evl.c:834) in the original's axes (Y down), turned into world
  // space: the camera looks at half the partner's height from its root, from `distance` away at the
  // orbit angle plus the partner's facing, raised by rise plus twice the height.
  const game::evolution::EvolutionSceneCamera& rules = rules_.camera;
  const game::field::CharacterState partner = scene_->field().partner();
  const float distance =
      (std::max(size.radius, size.height) * static_cast<float>(rules.distancePerSize)) +
      static_cast<float>(rules.distance);
  const float angle = (static_cast<float>(orbitAngle_) * 2.0F * std::numbers::pi_v<float> /
                       static_cast<float>(core::OriginalAnglePerTurn)) -
                      partner.yaw;
  const glm::vec3 target = partner.position + glm::vec3{0.0F, size.height / 2.0F, 0.0F};
  const glm::vec3 offset =
      core::fromOriginalAxes({distance * std::sin(angle), 0.0F, distance * std::cos(angle)});
  const glm::vec3 rise{0.0F, static_cast<float>(rules.rise) + (2.0F * size.height), 0.0F};
  return {.eye = target + offset + rise, .target = target};
}

void EvolutionScene::showCamera() {
  const render::MapCamera& map = scene_->mapCamera();
  const glm::vec2 visible = map.visibleSize();
  const glm::vec2 viewport = map.viewportSize();
  const float fovY = 2.0F * std::atan((visible.y / 2.0F) / focalLength_);
  // DRAWING_OFFSET_Y below the screen's centre moves the picture down (clip space Y is down).
  const glm::mat4 centred =
      glm::translate(glm::mat4{1.0F}, glm::vec3{0.0F, 2.0F * drop_ / visible.y, 0.0F}) *
      render::perspective(fovY, viewport.x / viewport.y, render::MapNearClip, render::MapFarClip);
  const glm::mat4 projection = (mapProjection_ * (1.0F - recentre_)) + (centred * recentre_);
  const glm::mat4 view = glm::lookAt(camera_.eye, camera_.target, glm::vec3{0.0F, 1.0F, 0.0F});
  stage_.camera = render::Camera{.view = view, .projection = projection, .viewport = {}};
  scene_->setStage(stage_);
}

} // namespace dwe::app
