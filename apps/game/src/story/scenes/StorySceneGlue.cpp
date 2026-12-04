#include "story/scenes/StorySceneGlue.hpp"

#include <dwe/core/log.hpp>
#include <dwe/game/field/field.hpp>
#include <dwe/game/field/npcs.hpp>
#include <dwe/render/map_layers.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <utility>
#include <vector>

#include "StoryBirdTransport.hpp"
#include "battle_trigger.hpp"

namespace dwe::app {

namespace {

game::story::BattleOutcome storyOutcome(game::battle::Outcome outcome) {
  switch (outcome) {
  case game::battle::Outcome::Victory:
    return game::story::BattleOutcome::Victory;
  case game::battle::Outcome::Fled:
    return game::story::BattleOutcome::Fled;
  case game::battle::Outcome::Defeat:
    return game::story::BattleOutcome::Defeat;
  }
  return game::story::BattleOutcome::Victory;
}

} // namespace

void restartObjectAnimations(render::MapDepthLayers& layers, std::int64_t first,
                             std::int64_t count) {
  core::logDebug("[port:story] resetMapObjectAnimation (overworld.c:1002): objects {} to {}", first,
                 first + count - 1);
  for (std::int64_t object = std::max<std::int64_t>(first, 0); object < first + count; ++object) {
    // restartAnimation leaves an object the map lacks alone; the original writes past its objects.
    layers.restartAnimation(static_cast<std::size_t>(object));
  }
}

void StorySceneGlue::update(session::StoryScenes& scenes, BattleScreen& battle,
                            const assets::DigimonTable* species, FieldScene& scene) {
  if (const auto outcome = battle.takeOutcome(); outcome && storyBattle_) {
    storyBattle_ = false;
    scenes.battleFinished(storyOutcome(*outcome));
  } else if (outcome && tournament_.matchRunning()) {
    tournament_.matchOver(*outcome);
  } else if (outcome == game::battle::Outcome::Fled) {
    // A flee the story did not ask for has no map change after it: the black screen fades back in.
    scene.field().releaseShade();
  }
  if (const auto handed = std::exchange(handedOutcome_, std::nullopt)) {
    scenes.battleFinished(*handed);
  }
  if (std::exchange(runHandedHere_, false) && handedWaits_ && handedRequest_) {
    // The host could not run it: a solo battle here, as with no other player around.
    const game::story::ScriptedBattle request = *std::exchange(handedRequest_, std::nullopt);
    handedWaits_ = false;
    handed_.reset();
    const bool handOver = std::exchange(handOver_, false);
    startBattle(scenes, battle, species, scene, request);
    handOver_ = handOver;
  }
  if (const auto request = scenes.takeBattleRequest()) {
    startBattle(scenes, battle, species, scene, *request);
  }
  shop_.update(scenes);
  itemKeeper_.update(scenes);
  gym_.update(scenes);
  tournament_.update(scenes, battle, scene);
  if (eggBox_ != nullptr) {
    eggBox_->update(scenes);
  }
  if (shopHaggle_ != nullptr) {
    shopHaggle_->update(scenes);
  }
  naming_.update(scenes);
  if (discard_ != nullptr) {
    discard_->update(scenes);
  }
  if (jukebox_ != nullptr) {
    jukebox_->update(scenes);
  }
  if (schedule_ != nullptr) {
    schedule_->update(scenes);
  }
  if (trade_ != nullptr) {
    trade_->update(scenes);
  }
  if (bird_ != nullptr) {
    bird_->update(scenes);
  }
  if (cardShop_ != nullptr) {
    cardShop_->update(scenes);
  }
  if (meritShop_ != nullptr) {
    meritShop_->update(scenes);
  }
  if (saveMachine_ != nullptr && saveMachine_->takeClosed() && saveMachineWaits_) {
    saveMachineWaits_ = false;
    scenes.screenClosed();
  }
  while (const auto screen = scenes.takeScreenRequest()) {
    if (shop_.take(*screen, scene) || itemKeeper_.take(*screen, scene) || gym_.take(*screen) ||
        naming_.take(*screen) || tournament_.take(*screen, scenes, scene) ||
        (eggBox_ != nullptr && eggBox_->take(*screen, scenes)) ||
        (shopHaggle_ != nullptr && shopHaggle_->take(*screen, scenes)) ||
        (discard_ != nullptr && discard_->take(*screen)) ||
        (jukebox_ != nullptr && jukebox_->take(*screen, scene)) ||
        (schedule_ != nullptr && schedule_->take(*screen, scene)) ||
        (trade_ != nullptr && trade_->take(*screen, scene)) ||
        (bird_ != nullptr && openBirdTransport(*bird_, *screen, scene)) ||
        (cardShop_ != nullptr && cardShop_->take(*screen, scene)) ||
        (meritShop_ != nullptr && meritShop_->take(*screen, scene)) ||
        (moneyBox_ != nullptr && moneyBox_->take(*screen, scene)) || takeSaveMachine(*screen)) {
      continue;
    }
    // Routine 38 (overworld.c: createNinjamonEffect): the smoke runs on its own while the section
    // goes on.
    if (screen->screen == session::StoryScreen::SmokeEffect) {
      scene.startObjectSmoke();
      if (screen->waits) {
        scenes.screenClosed();
      }
      continue;
    }
    // Routine 21 (overworld.c: resetMapObjectAnimation): the `second` map objects from `first` play
    // their sprites again from the first frame, as Elecmon's sparks each time it shocks the player;
    // the section goes on.
    if (screen->screen == session::StoryScreen::ObjectAnimation) {
      restartObjectAnimations(scene.mapLayers(), screen->first, screen->second);
      if (screen->waits) {
        scenes.screenClosed();
      }
      continue;
    }
    core::logDebug("[port:story] call_routine {}: the app has no screen {} yet, closed at once",
                   screen->routine, static_cast<int>(screen->screen));
    if (screen->waits) {
      scenes.screenClosed();
    }
  }
  if (deathScene_ && std::exchange(ended_.death, false)) {
    deathScene_ = false;
    scenes.partnerSceneFinished();
  }
  if (curlingScene_ && std::exchange(ended_.curling, false)) {
    curlingScene_ = false;
    scenes.partnerSceneFinished();
  }
  if (bossScene_ && boss_->takeOver()) {
    bossScene_ = false;
    scenes.partnerSceneFinished();
  }
  if (endingScene_ && std::exchange(ended_.ending, false)) {
    endingScene_ = false;
    scenes.partnerSceneFinished();
  }
  if (const auto partner = scenes.takePartnerScene()) {
    if (scenes.playsDeath() && death_ != nullptr && death_->play(partner->scene)) {
      deathScene_ = true;
      return;
    }
    // partner.c: callDigimonRoutine 1 starts the stones game (KAR_start); the story waits for its
    // end (KAR_finishMatch sets SOME_SCRIPT_SYNC_BIT).
    if (partner->scene == game::story::PartnerScene::Curling && curling_ != nullptr &&
        curling_->start(scene)) {
      ended_.curling = false;
      curlingScene_ = true;
      return;
    }
    // tamer.c: tamerTickMachinedramonSpawn plays the final boss's arrival (EAB_tick) and sets
    // SOME_SCRIPT_SYNC_BIT when it ends.
    if (partner->scene == game::story::PartnerScene::BossAppears && boss_ != nullptr) {
      boss_->startArrival();
      bossScene_ = true;
      return;
    }
    // partner.c: callDigimonRoutine 6 gives the player its ending tick (tamerTickEnding), which
    // sets SOME_SCRIPT_SYNC_BIT once endi.c's scene is over.
    if (ending_ != nullptr && ending_->play(partner->scene)) {
      ended_.ending = false;
      endingScene_ = true;
      return;
    }
    // callDigimonRoutine 5 gives the player its opening tick (tamerTickOpening). Only the debug
    // room's script calls it: it waits two frames and turns the map layer back on, which the engine
    // needs for nothing, so it is over at once here like any routine without a scene.
    core::logDebug("[port:partner] callDigimonRoutine {} (partner.c:1139): the app has no scene "
                   "for it yet, over at once",
                   static_cast<int>(partner->scene));
    scenes.partnerSceneFinished();
  }
}

void StorySceneGlue::onEvent(const PartnerSceneEnded& event) {
  switch (event.scene) {
  case PartnerSceneKind::Death:
    ended_.death = true;
    break;
  case PartnerSceneKind::Curling:
    ended_.curling = true;
    break;
  case PartnerSceneKind::Ending:
    ended_.ending = true;
    break;
  }
}

// script_interp.c: call_routine 48 opens the save machine (main_menu.c: openSaveMachine) and
// call_routine 54 its save's question for the ending (gameClearSave); the script goes on once it
// closes.
bool StorySceneGlue::takeSaveMachine(const session::StoryScreenRequest& request) {
  const bool machine = request.screen == session::StoryScreen::SaveMenu;
  if ((!machine && request.screen != session::StoryScreen::ClearSave) || saveMachine_ == nullptr) {
    return false;
  }
  if (machine) {
    saveMachine_->open();
  } else {
    saveMachine_->openClearSave();
  }
  saveMachineWaits_ = request.waits;
  return true;
}

// The enemies are the map's NPCs as entities (game::field::FirstNpcInstance + their slot), as
// btl.c: handleBattleStart reads COMBAT_DATA.player.entityIds: NPCs that share a script id (a map's
// wild NPCs of one species) are each their own fighter. A battle with none predefined is the one
// against the NPC the player talked to, which the story names, with the NPCs on screen that join
// it; the others with its script id roll to join as any other.
void StorySceneGlue::startBattle(session::StoryScenes& scenes, BattleScreen& battle,
                                 const assets::DigimonTable* species, const FieldScene& scene,
                                 const game::story::ScriptedBattle& request) {
  std::vector<std::size_t> npcs;
  const auto& mapNpcs = scene.map().npcs;
  for (const std::int64_t enemy : request.enemies) {
    const std::int64_t slot = enemy - static_cast<std::int64_t>(game::field::FirstNpcInstance);
    if (slot >= 0 && std::cmp_less(slot, mapNpcs.size())) {
      npcs.push_back(static_cast<std::size_t>(slot));
    }
  }
  if (request.joinable && npcs.size() == 1) {
    for (const std::int32_t joiner :
         battle.joiningNpcs(static_cast<std::int32_t>(npcs.front()), request.fixedFight)) {
      npcs.push_back(static_cast<std::size_t>(joiner));
    }
  }
  if (holdBattles_) {
    core::logInfo("coop: no battle starts while a partner dies or waits to be reborn");
    heldBattle_ = true;
    scenes.battleFinished(game::story::BattleOutcome::Refused);
    return;
  }
  if (handOver_) {
    if (npcs.empty()) {
      scenes.battleFinished(game::story::BattleOutcome::NotStarted);
      return;
    }
    HandedBattle handed{
        .npcs = {}, .fixedFight = request.fixedFight, .predefined = request.predefined};
    for (const std::size_t npc : npcs) {
      handed.npcs.push_back(static_cast<std::int32_t>(npc));
    }
    handed_ = std::move(handed);
    handedRequest_ = request;
    handedWaits_ = true;
    return;
  }
  auto started = [&]() -> core::Result<void> {
    if (species == nullptr || npcs.empty()) {
      return core::fail("no enemy of the map's NPCs");
    }
    auto battleRequest = mapBattleRequest(scene.field(), scene.map(), *species, npcs);
    if (!battleRequest) {
      return std::unexpected{battleRequest.error()};
    }
    battleRequest->request.predefined = request.predefined;
    return battle.start(std::move(battleRequest->request), std::move(battleRequest->enemyNpcs),
                        request.fixedFight);
  }();
  if (!started) {
    core::logError("[port:battle] startBattle (tamer.c:832): {}", started.error().message);
    scenes.battleFinished(game::story::BattleOutcome::NotStarted);
    return;
  }
  storyBattle_ = true;
}

void StorySceneGlue::finishHandedBattle(game::story::BattleOutcome outcome) {
  if (!std::exchange(handedWaits_, false)) {
    return;
  }
  handed_.reset();
  handedRequest_.reset();
  handedOutcome_ = outcome;
}

void StorySceneGlue::runHandedBattleHere() {
  if (handedWaits_) {
    runHandedHere_ = true;
  }
}

} // namespace dwe::app
