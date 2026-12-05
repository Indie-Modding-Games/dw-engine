#include "sleep/sleep/SleepField.hpp"

#include <CoreLog.hpp>
#include <Field.hpp>
#include <GameSession.hpp>

#include <utility>

#include "field/FieldFeature.hpp"
#include "field/scene/FieldParts.hpp"
#include "partner_walk_up.hpp"

namespace dwe::app {
namespace {

void apply(FieldFeature& scene, const SleepSteps::Order& order) {
  if (order.playerClip) {
    scene.parts().actors.playerSceneClip.setPlayerClip(order.playerClip);
  }
  if (order.partnerClip) {
    scene.parts().actors.partnerSceneClip.playPartnerClip(order.partnerClip, order.partnerMoves);
  }
}

} // namespace

SleepField::Change SleepField::tick(FieldFeature& scene, float seconds, SleepPhase phase,
                                    const std::optional<session::SoundCue>& arrived,
                                    session::GameSession& session) {
  if (std::exchange(pending_.wake, false)) {
    apply(scene, steps_.wakeUp());
  }
  if (std::exchange(pending_.release, false)) {
    // partner.c:356-358: the partner's state 1 and the player's state 0: the two are the field's
    // again.
    scene.parts().actors.playerSceneClip.setPlayerClip(std::nullopt);
    scene.parts().actors.partnerSceneClip.playPartnerClip(std::nullopt);
    scene.field().stage().holds().holdForCare(false);
  }
  switch (phase) {
  case SleepPhase::WalkingUp:
    return walkUp(scene, seconds, arrived, session);
  case SleepPhase::Settling: {
    scene.tick({}, seconds);
    scene.finishTick();
    const SleepSteps::Order order = steps_.tick(
        {.playerPlayedThrough = scene.parts().actors.playerSceneClip.playerClipPlayedThrough(),
         .partnerFramesLeft = scene.parts().actors.partnerSceneClip.partnerClipFramesLeft()});
    apply(scene, order);
    return order.fadeOut ? Change::FadingOut : Change::None;
  }
  case SleepPhase::FadingOut:
  case SleepPhase::FadingIn:
    // The field goes on under the fade, the two holding their clips.
    scene.tick({}, seconds);
    scene.finishTick();
    return Change::None;
  case SleepPhase::Awake:
  case SleepPhase::Menu:
  case SleepPhase::FadeTail:
  case SleepPhase::WaitingWorld:
    break;
  }
  return Change::None;
}

SleepField::Change SleepField::walkUp(FieldFeature& scene, float seconds,
                                      const std::optional<session::SoundCue>& arrived,
                                      session::GameSession& session) {
  game::field::Field& field = scene.field();
  if (std::exchange(pending_.hold, false)) {
    // partner.c:281-289: sub state 0 stops the game time, holds the player (its state 6) and,
    // unless the partner is beside the player already, walks it straight up to the player (clip
    // 2, looking at the player every frame) until getPartnerTamerCloseness gives 2.
    field.stage().holds().holdForCare(true, game::field::CareClock::Stops);
    sendPartnerToPlayer(field);
  }
  scene.tick({}, seconds);
  scene.finishTick();
  if (field.actors().care().walking()) {
    return Change::None;
  }
  // partner.c:292-300: beside the player, the two look at each other, the sound plays and their
  // clips start.
  field.actors().faceEachOther();
  core::logDebug("[port:sleep] partnerTickSleep (partner.c:296): the partner is beside the "
                 "player");
  if (arrived && session.audio().sound() != nullptr) {
    session.audio().sound()->playSound(arrived->slot, arrived->sound);
  }
  apply(scene, steps_.start());
  return Change::Settling;
}

} // namespace dwe::app
