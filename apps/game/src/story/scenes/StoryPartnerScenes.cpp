#include "story/scenes/StoryPartnerScenes.hpp"

#include <CoreLog.hpp>

#include <utility>

#include "boss_arrival_scene.hpp"
#include "curling/match/CurlingScreen.hpp"
#include "death/death/DeathScene.hpp"
#include "ending_scene.hpp"

namespace dwe::app {

void StoryPartnerScenes::onEvent(const PartnerSceneEnded& event) {
  switch (event.scene) {
  case PartnerSceneKind::Death:
    ended_.death = true;
    break;
  case PartnerSceneKind::Curling:
    ended_.curling = true;
    break;
  case PartnerSceneKind::BossArrival:
    ended_.boss = true;
    break;
  case PartnerSceneKind::Ending:
    ended_.ending = true;
    break;
  }
}

void StoryPartnerScenes::update(session::StoryScenes& scenes, FieldFeature& scene) {
  if (waits_.death && std::exchange(ended_.death, false)) {
    waits_.death = false;
    scenes.partnerSceneFinished();
  }
  if (waits_.curling && std::exchange(ended_.curling, false)) {
    waits_.curling = false;
    scenes.partnerSceneFinished();
  }
  if (waits_.boss && std::exchange(ended_.boss, false)) {
    waits_.boss = false;
    scenes.partnerSceneFinished();
  }
  if (waits_.ending && std::exchange(ended_.ending, false)) {
    waits_.ending = false;
    scenes.partnerSceneFinished();
  }
  if (const auto partner = scenes.requests().takePartnerScene();
      partner && !play(partner->scene, scenes, scene)) {
    // callDigimonRoutine 5 gives the player its opening tick (tamerTickOpening). Only the debug
    // room's script calls it: it waits two frames and turns the map layer back on, which the engine
    // needs for nothing, so it is over at once here like any routine without a scene.
    core::logDebug("[port:partner] callDigimonRoutine {} (partner.c:1139): the app has no scene "
                   "for it yet, over at once",
                   static_cast<int>(partner->scene));
    scenes.partnerSceneFinished();
  }
}

bool StoryPartnerScenes::play(game::story::PartnerScene partner, session::StoryScenes& scenes,
                              FieldFeature& scene) {
  if (scenes.playsDeath() && screens_.death != nullptr && screens_.death->play(partner)) {
    waits_.death = true;
    return true;
  }
  // partner.c: callDigimonRoutine 1 starts the stones game (KAR_start); the story waits for its
  // end (KAR_finishMatch sets SOME_SCRIPT_SYNC_BIT).
  if (partner == game::story::PartnerScene::Curling && screens_.curling != nullptr &&
      screens_.curling->start(scene)) {
    ended_.curling = false;
    waits_.curling = true;
    return true;
  }
  // tamer.c: tamerTickMachinedramonSpawn plays the final boss's arrival (EAB_tick) and sets
  // SOME_SCRIPT_SYNC_BIT when it ends.
  if (partner == game::story::PartnerScene::BossAppears && screens_.boss != nullptr) {
    ended_.boss = false;
    waits_.boss = true;
    screens_.boss->startArrival();
    return true;
  }
  // partner.c: callDigimonRoutine 6 gives the player its ending tick (tamerTickEnding), which
  // sets SOME_SCRIPT_SYNC_BIT once endi.c's scene is over.
  if (screens_.ending != nullptr && screens_.ending->play(partner)) {
    ended_.ending = false;
    waits_.ending = true;
    return true;
  }
  return false;
}

} // namespace dwe::app
