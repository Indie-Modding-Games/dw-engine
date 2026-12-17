#include "death/death/DeathScene.hpp"

#include <CoreLog.hpp>
#include <CoreMessage.hpp>
#include <FieldParts.hpp>

#include <array>
#include <optional>

#include "core/ui/Messages.hpp"

namespace dwe::app {
namespace {

using DeathEventKind = game::partner::EventKind;
using game::partner::PartnerEvent;

// Not in the original: a last clip that never ends (a model whose clip repeats) gives the field
// back after this many frames instead of holding it forever.
constexpr std::int32_t DeathClipWaitGuardFrames = 200;
// The lives box's sounds are the UI's, in slot 0 (ui.c: createAnimatedUIBox, renderUIBoxAnim).
constexpr std::int64_t DeathBoxSoundSlot = 0;

const char* deathPhaseName(DeathPhase phase) {
  constexpr std::array<const char*, 8> Names{
      "idle",          "lost life alone", "lost life fade out", "lost life fade in", "dissolve",
      "await rebirth", "rebirth",         "rebirth finish"};
  const auto index = static_cast<std::uint8_t>(phase);
  return index < Names.size() ? Names.at(index) : "?";
}

} // namespace

void DeathRun::setPhase(DeathPhase next) {
  core::logDebug("[port:death] {} -> {} at frame {}", deathPhaseName(phase), deathPhaseName(next),
                 frame);
  phase = next;
}

void showLivesBox(DeathParts& parts) {
  const DeathSceneDesc& desc = parts.stage.desc();
  if (const std::optional<std::int64_t> sound = parts.livesBox.takeSound()) {
    if (game::story::SoundPort* port = desc.session->audio().sound()) {
      port->playSound(DeathBoxSoundSlot, *sound);
    }
  }
  if (desc.ui == nullptr) {
    return;
  }
  if (!parts.livesBox.shown()) {
    desc.ui->hide(LivesBoxDocument);
    return;
  }
  screens::publish(*desc.ui, parts.livesBox.settings(), screens::LivesBoxRevisionSetting);
  desc.ui->show(LivesBoxDocument);
}

void finishDeath(DeathParts& parts) {
  DeathRun& run = parts.run;
  const DeathSceneDesc& desc = parts.stage.desc();
  core::logDebug("[port:death] scene ends at frame {}", run.frame);
  parts.stage.stopSounds();
  parts.effects.clear();
  parts.stage.clearIris();
  run.baby.clear();
  desc.session->audio().useSceneSounds(std::nullopt);
  desc.scene->parts().actors.partnerSceneClip.playPartnerClip(std::nullopt);
  parts.stage.stage() = {};
  parts.stage.show();
  run.fade = 0.0F;
  parts.livesBox.remove();
  showLivesBox(parts);
  // partnerTickDying2 (partner.c:810): the rebirth is over; the fishing comes back.
  if (desc.fishing != nullptr &&
      (run.phase == DeathPhase::Rebirth || run.phase == DeathPhase::RebirthFinish)) {
    desc.fishing->setFishingEnabled();
  }
  run.setPhase(DeathPhase::Idle);
  if (run.storyScene) {
    publishOn(desc.events, PartnerSceneEnded{.scene = PartnerSceneKind::Death});
  }
  run.storyScene = false;
}

bool DeathScene::scenesOff() const {
  const DeathSceneDesc& desc = parts_.stage.desc();
  return !desc.session->rules().partnerRules().life.scenes || desc.transition.frameSeconds <= 0.0F;
}

std::vector<PartnerEvent> DeathScene::take(std::span<const PartnerEvent> events) {
  if (scenesOff()) {
    return {events.begin(), events.end()};
  }
  // The story asks for the scenes itself (play).
  const DeathSceneDesc& desc = parts_.stage.desc();
  const bool byStory = desc.scenes != nullptr && desc.scenes->playsDeath();
  std::vector<PartnerEvent> rest;
  for (const PartnerEvent& event : events) {
    if (byStory && (event.kind == DeathEventKind::LostLife || event.kind == DeathEventKind::Died)) {
      rest.push_back(event);
      continue;
    }
    switch (event.kind) {
    case DeathEventKind::LostLife:
      // tamer.c: tamerTickBattleLostLife and tamerTickSicknessLostLife run MURD_tick; with no lives
      // left it leads into the death (murd.c:308).
      if (event.value > 0) {
        pending_.push_back({.kind = DeathSceneKind::LostLife, .lives = event.value});
      } else {
        lastLifeLost_ = true;
      }
      rest.push_back(event);
      break;
    case DeathEventKind::Died:
      pending_.push_back({.kind = DeathSceneKind::Death, .lives = lastLifeLost_ ? 0 : 1});
      lastLifeLost_ = false;
      rest.push_back(event);
      break;
    case DeathEventKind::Reborn:
      // The new baby is drawn on the rebirth's frame, not now; the event names its egg.
      parts_.run.baby = desc.session->care().partnerView().species;
      parts_.run.egg = static_cast<std::int32_t>(event.value);
      core::logDebug("[port:death] reborn as '{}' from egg {}", parts_.run.baby, parts_.run.egg);
      break;
    default:
      rest.push_back(event);
      break;
    }
  }
  return rest;
}

bool DeathScene::play(game::story::PartnerScene scene) {
  using game::story::PartnerScene;
  if (scenesOff()) {
    return false;
  }
  switch (scene) {
  case PartnerScene::SicknessLostLife:
  case PartnerScene::BattleLostLife:
    // tamer.c: tamerTickSicknessLostLife and tamerTickBattleLostLife run MURD_tick, which goes on
    // into the death with no lives left.
    pending_.push_back({.kind = DeathSceneKind::LostLife,
                        .lives = parts_.stage.desc().session->partner().state().life.lives});
    break;
  case PartnerScene::Dying:
    pending_.push_back({.kind = DeathSceneKind::Death, .lives = 1});
    break;
  case PartnerScene::LostAllLives:
    pending_.push_back({.kind = DeathSceneKind::Rebirth, .lives = 0});
    break;
  default:
    return false;
  }
  parts_.run.storyScene = true;
  return true;
}

void DeathScene::tick(double seconds) {
  DeathRun& run = parts_.run;
  if (run.phase == DeathPhase::Idle || run.phase == DeathPhase::AwaitRebirth) {
    if (pending_.empty()) {
      return;
    }
    const DeathPending next = pending_.front();
    pending_.pop_front();
    begin(next);
  }
  run.pendingSeconds += seconds;
  const double frameSeconds = parts_.stage.desc().transition.frameSeconds;
  while (run.phase != DeathPhase::Idle && run.pendingSeconds >= frameSeconds) {
    run.pendingSeconds -= frameSeconds;
    step();
  }
}

void DeathScene::begin(const DeathPending& pending) {
  DeathRun& run = parts_.run;
  const DeathSceneDesc& desc = parts_.stage.desc();
  const std::optional<game::partner::LifeScenes>& scenes =
      desc.session->rules().partnerRules().life.scenes;
  if (!scenes.has_value()) {
    // The scenes went from the ruleset since the event came: the baby is drawn at once.
    if (!run.baby.empty() &&
        !desc.scene->parts().actors.speciesModels.showPartnerSpecies(run.baby)) {
      core::logWarning("{}", core::formatMessage(messages::PartnerModelNotShown, run.baby, ""));
    }
    return;
  }
  run.rules = *scenes;
  run.lives = pending.lives;
  parts_.livesBox.remove();
  run.pendingSeconds = 0.0;
  parts_.stage.stage() = {};
  if (pending.kind == DeathSceneKind::Rebirth) {
    beginRebirth(parts_);
    return;
  }
  if (pending.kind == DeathSceneKind::Death && run.lives > 0) {
    // partner.c: partnerTickDying (natural death): the water of a fishing map goes at once
    // (deinitializeFishing: its fish, sea serpent and ripples are gone until a map loads), then
    // the death's sound bank and DOOA_tick.
    core::logDebug("[port:death] partnerTickDying (partner.c:640): natural death");
    if (desc.fishing != nullptr) {
      desc.fishing->leaveWater();
    }
    startDissolve(parts_, true);
    return;
  }
  // murd.c: MURD_tick; a death with no lives left starts here too and goes on to the dissolve.
  core::logDebug("[port:death] MURD_tick (murd.c:756): lives={}", run.lives);
  if (run.lives != 0) {
    run.deathMap = parts_.stage.deathMap(run.rules.wakeMap);
  }
  run.frame = 0;
  run.setPhase(DeathPhase::LostLifeAlone);
}

void DeathScene::step() {
  // The scenes count their frame first (scene->timer++, seq->frame++); the boxes, which the
  // original ticks as objects of their own, before the scene's moments.
  DeathRun& run = parts_.run;
  run.frame += 1;
  parts_.livesBox.step();
  switch (run.phase) {
  case DeathPhase::LostLifeAlone:
  case DeathPhase::LostLifeFadeOut:
  case DeathPhase::LostLifeFadeIn:
    stepLostLife(parts_);
    break;
  case DeathPhase::Dissolve:
    stepDissolve(parts_);
    break;
  case DeathPhase::Rebirth:
    stepRebirth(parts_);
    break;
  case DeathPhase::RebirthFinish:
    run.waitFrames += 1;
    parts_.effects.tickObjects();
    parts_.stage.showEffects(parts_.effects, parts_.camera.focal());
    if (parts_.stage.desc().scene->parts().actors.partnerSceneClip.partnerClipFinished() ||
        run.waitFrames >= DeathClipWaitGuardFrames) {
      finishDeath(parts_);
    }
    break;
  case DeathPhase::AwaitRebirth:
    // The shards stay where they hang until the rebirth (the effect lives on in DOOA_tick's
    // objects while the story's script runs).
    parts_.effects.tickObjects();
    parts_.stage.showEffects(parts_.effects, parts_.camera.focal());
    break;
  case DeathPhase::Idle:
    break;
  }
  showLivesBox(parts_);
}

} // namespace dwe::app
