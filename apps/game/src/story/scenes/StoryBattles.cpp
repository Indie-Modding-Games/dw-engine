#include "story/scenes/StoryBattles.hpp"

#include <CoreLog.hpp>
#include <Field.hpp>
#include <FieldNpcs.hpp>

#include <cstddef>
#include <cstdint>
#include <utility>
#include <vector>

#include "battle_trigger.hpp"
#include "play/PlayEvents.hpp"
#include "tournament/medals/StoryTournament.hpp"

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

// The enemies are the map's NPCs as entities (game::field::FirstNpcInstance + their slot), as
// btl.c: handleBattleStart reads COMBAT_DATA.player.entityIds: NPCs that share a script id (a map's
// wild NPCs of one species) are each their own fighter. A battle with none predefined is the one
// against the NPC the player talked to, which the story names, with the NPCs on screen that join
// it; the others with its script id roll to join as any other.
std::vector<std::size_t> enemyNpcs(BattleScreen& battle, const FieldFeature& scene,
                                   const game::story::ScriptedBattle& request) {
  std::vector<std::size_t> npcs;
  const auto& mapNpcs = scene.queries().map().npcs;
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
  return npcs;
}

} // namespace

void StoryBattles::update(session::StoryScenes& scenes, BattleScreen& battle,
                          const assets::DigimonTable* species, FieldFeature& scene,
                          StoryTournament& tournament) {
  if (const auto outcome = std::exchange(ended_, std::nullopt); outcome && storyBattle_) {
    storyBattle_ = false;
    scenes.requests().battleFinished(storyOutcome(*outcome));
  } else if (outcome && tournament.matchRunning()) {
    tournament.matchOver(*outcome);
  } else if (outcome == game::battle::Outcome::Fled) {
    // A flee the story did not ask for has no map change after it: the black screen fades back in.
    scene.field().transition().releaseShade();
  }
  if (const auto handed = std::exchange(handedOutcome_, std::nullopt)) {
    scenes.requests().battleFinished(*handed);
  }
  if (std::exchange(runHandedHere_, false) && handedWaits_ && handedRequest_) {
    // The host could not run it: a solo battle here, as with no other player around.
    const game::story::ScriptedBattle request = *std::exchange(handedRequest_, std::nullopt);
    handedWaits_ = false;
    const bool handOver = std::exchange(handOver_, false);
    startBattle(scenes, battle, species, scene, request);
    handOver_ = handOver;
  }
  if (const auto request = scenes.requests().takeBattleRequest()) {
    startBattle(scenes, battle, species, scene, *request);
  }
}

void StoryBattles::startBattle(session::StoryScenes& scenes, BattleScreen& battle,
                               const assets::DigimonTable* species, const FieldFeature& scene,
                               const game::story::ScriptedBattle& request) {
  const std::vector<std::size_t> npcs = enemyNpcs(battle, scene, request);
  if (holdBattles_) {
    core::logInfo("coop: no battle starts while a partner dies or waits to be reborn");
    publishOn(events_, StoryBattleHeld{});
    scenes.requests().battleFinished(game::story::BattleOutcome::Refused);
    return;
  }
  if (handOver_) {
    handOver(scenes, npcs, request);
    return;
  }
  if (npcs.empty()) {
    // No enemy on this map: the section ends where it stands, never as a flight to another map.
    core::logError("[port:battle] startBattle (tamer.c:832): no enemy of the map's NPCs");
    scenes.requests().battleFinished(game::story::BattleOutcome::Refused);
    return;
  }
  auto started = [&]() -> core::Result<void> {
    if (species == nullptr) {
      return core::fail("no species table");
    }
    auto battleRequest = mapBattleRequest(scene.field(), scene.queries().map(), *species, npcs);
    if (!battleRequest) {
      return std::unexpected{battleRequest.error()};
    }
    battleRequest->request.predefined = request.predefined;
    battleRequest->request.tamerless = request.tamerless;
    return battle.start(std::move(battleRequest->request), std::move(battleRequest->enemyNpcs),
                        request.fixedFight);
  }();
  if (!started) {
    core::logError("[port:battle] startBattle (tamer.c:832): {}", started.error().message);
    scenes.requests().battleFinished(game::story::BattleOutcome::NotStarted);
    return;
  }
  storyBattle_ = true;
}

void StoryBattles::handOver(session::StoryScenes& scenes, const std::vector<std::size_t>& npcs,
                            const game::story::ScriptedBattle& request) {
  if (npcs.empty()) {
    scenes.requests().battleFinished(game::story::BattleOutcome::Refused);
    return;
  }
  HandedBattle handed{.npcs = {},
                      .fixedFight = request.fixedFight,
                      .tamerless = request.tamerless,
                      .predefined = request.predefined};
  for (const std::size_t npc : npcs) {
    handed.npcs.push_back(static_cast<std::int32_t>(npc));
  }
  publishOn(events_, StoryBattleHanded{.battle = std::move(handed)});
  handedRequest_ = request;
  handedWaits_ = true;
}

void StoryBattles::finishHandedBattle(game::story::BattleOutcome outcome) {
  if (!std::exchange(handedWaits_, false)) {
    return;
  }
  handedRequest_.reset();
  handedOutcome_ = outcome;
}

void StoryBattles::runHandedBattleHere() {
  if (handedWaits_) {
    runHandedHere_ = true;
  }
}

} // namespace dwe::app
