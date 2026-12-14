#include "tournament/medals/StoryTournament.hpp"

#include <CoreLog.hpp>
#include <FieldParts.hpp>
#include <MapDocument.hpp>

#include <cmath>
#include <cstdint>
#include <utility>
#include <vector>

#include "arena_view.hpp"
#include "battle/BattlePoint.hpp"

namespace dwe::app {
namespace {

// std_main.c: STD_placePlayer2: the rival starts across the field from the partner (a cup played
// without its arena).
constexpr std::int32_t RivalDistance = 1000;

} // namespace

bool StoryTournament::take(const session::StoryScreenRequest& request, session::StoryScenes& scenes,
                           FieldFeature& scene) {
  if (request.screen != session::StoryScreen::Tournament) {
    return false;
  }
  const TournamentPorts& ports = parts_.ports;
  auto started = ports.tournament != nullptr && ports.session != nullptr
                     ? ports.tournament->run().begin(*ports.session)
                     : core::Result<void>{core::fail("the app has no tournament")};
  if (!started) {
    core::logWarning("[port:tournament] scriptStartTournament (tournament.c:128): {}; the "
                     "tournament is over at once",
                     started.error().message);
    if (request.waits) {
      scenes.screenClosed();
    }
    return true;
  }
  parts_.flow.storyWaits = true;
  open(scene);
  return true;
}

bool StoryTournament::startAdded(std::string_view cup, bool storyWaits,
                                 session::StoryScenes& scenes, FieldFeature& scene) {
  const TournamentPorts& ports = parts_.ports;
  auto started = ports.tournament != nullptr && ports.session != nullptr
                     ? ports.tournament->run().begin(*ports.session, cup)
                     : core::Result<void>{core::fail("the app has no tournament")};
  if (!started) {
    core::logWarning("[collections] cup {} could not start: {}", cup, started.error().message);
    if (storyWaits) {
      scenes.screenClosed();
    }
    return false;
  }
  parts_.flow.storyWaits = storyWaits;
  open(scene);
  return true;
}

void StoryTournament::open(FieldFeature& scene) {
  const TournamentPorts& ports = parts_.ports;
  TournamentFlow& flow = parts_.flow;
  flow.running = true;
  flow.matchDue = true;
  flow.boardShown = false;
  flow.championDue = false;
  flow.championNext = false;
  enterArena(parts_, scene);
  // STD_initializeBracket, STD_addBracketIntro: 120 frames before the first board.
  if (ports.bracket != nullptr) {
    ports.bracket->open();
  }
}

void StoryTournament::matchOver(game::battle::Outcome outcome) {
  TournamentFlow& flow = parts_.flow;
  flow.matchRunning = false;
  flow.matchDue = parts_.ports.tournament->run().matchOver(*parts_.ports.session, outcome);
  flow.boardShown = false;
  const bool won = outcome == game::battle::Outcome::Victory;
  if (won) {
    // STD_tournamentMain after a won match: STD_initializeCamera, STD_CAMERA_STATE 10.
    parts_.show.turnCamera = {};
  }
  TournamentBracketScreen* bracket = parts_.ports.bracket;
  if (bracket != nullptr && bracket->opened()) {
    bracket->matchOver(won);
    // STD_tournamentMain: after the final won, STD_addBracket(2).
    flow.championDue = won && !flow.matchDue;
  }
}

void StoryTournament::followFight(BattleScreen& battle, FieldFeature& scene) {
  if (const game::battle::Battle* fight = battle.battle();
      fight != nullptr && fight->state().fighters.size() > 1) {
    showArena(parts_, scene, arenaPointOf(fight->state().partner().position),
              arenaPointOf(fight->state().fighters.at(1).position));
  }
}

void StoryTournament::update(session::StoryScenes& scenes, BattleScreen& battle,
                             FieldFeature& scene) {
  TournamentFlow& flow = parts_.flow;
  if (flow.running && parts_.arena.stage && !parts_.show.camera) {
    followFight(battle, scene);
  }
  if (parts_.champion.show) {
    // STD_removePodiumRenderer, STD_removeChampionScene, STD_deinitializeTournament.
    if (parts_.champion.show->done()) {
      end(scenes, scene);
    }
    return;
  }
  if (parts_.show.intro) {
    // STD_runMatch: the fight once the intro is over.
    if (parts_.show.intro->done()) {
      parts_.show.intro.reset();
      startMatch(scenes, battle, scene);
    }
    return;
  }
  if (!flow.running || flow.matchRunning || battle.active()) {
    return;
  }
  // removeMapEntities after each match: the beaten (or winning) rival leaves the arena;
  // STD_removeWinScene and STD_removeLoseScene after STD_runMatch.
  clearShow(parts_, scene);
  scene.parts().battle.stageFighters.clearStageFighters();
  if (betweenMatches(scenes, scene)) {
    return;
  }
  startNextMatch(scenes, battle, scene);
}

bool StoryTournament::betweenMatches(session::StoryScenes& scenes, FieldFeature& scene) {
  TournamentFlow& flow = parts_.flow;
  TournamentBracketScreen* bracket = parts_.ports.bracket;
  if (bracket != nullptr && bracket->playing()) {
    if (parts_.arena.stage) {
      showArena(parts_, scene, parts_.show.turnCamera.view());
    }
    return true;
  }
  const bool board = bracket != nullptr && bracket->opened();
  if (!flow.matchDue) {
    if (board && flow.championDue) {
      flow.championDue = false;
      flow.championNext = true;
      bracket->show(game::tournament::BracketShow::Champion);
      return true;
    }
    if (std::exchange(flow.championNext, false) && startChampion(parts_)) {
      return true;
    }
    end(scenes, scene);
    return true;
  }
  if (board && !flow.boardShown) {
    flow.boardShown = true;
    bracket->show(game::tournament::BracketShow::Match);
    return true;
  }
  return false;
}

void StoryTournament::startNextMatch(session::StoryScenes& scenes, BattleScreen& battle,
                                     FieldFeature& scene) {
  const game::field::Field& field = scene.field();
  game::battle::Point partner = battlePointOf(field.actors().partner().state().position);
  game::battle::Point rival{.x = partner.x - RivalDistance, .z = partner.z};
  game::battle::Point tamer = battlePointOf(field.actors().host().state().position);
  if (const auto& arena = parts_.arena.stage) {
    // STD_runIntro ends with the fighters where STD_setPostIntroPosition puts them.
    partner = battlePointOf(arena->start.partner);
    rival = battlePointOf(arena->start.rival);
    tamer = partner;
    showArena(parts_, scene, arena->start.partner, arena->start.rival);
  }
  auto request = parts_.ports.tournament->run().matchRequest(*parts_.ports.session, partner, tamer,
                                                             field.terrain().mapId(), rival);
  if (!request) {
    core::logWarning("[port:tournament] STD_runMatch (std_setup.c:401): {}; the tournament ends",
                     request.error().message);
    end(scenes, scene);
    return;
  }
  parts_.flow.matchDue = false;
  if (startIntro(parts_, std::move(*request), scene)) {
    return;
  }
  startMatch(scenes, battle, scene);
}

void StoryTournament::startMatch(session::StoryScenes& scenes, BattleScreen& battle,
                                 FieldFeature& scene) {
  TournamentShow& show = parts_.show;
  const std::optional<session::TournamentAdapter::ArenaStage>& arena = parts_.arena.stage;
  if (!show.request) {
    end(scenes, scene);
    return;
  }
  session::BattleRequest request = std::move(*show.request);
  show.request.reset();
  if (arena) {
    showArena(parts_, scene, arena->start.partner, arena->start.rival);
  }
  // STD_initializeOpponent's entity, placed by STD_placePlayer2: the battle holds it as it holds a
  // map's NPC (the intro added it already).
  std::vector<std::int32_t> fighters;
  const game::battle::Point rival =
      request.enemies.empty() ? game::battle::Point{} : request.enemies.front().position;
  if (arena && !request.enemies.empty() &&
      (scene.parts().battle.fighterViews.fighterModel(TournamentRivalFighter) != nullptr ||
       scene.parts().battle.stageFighters.addStageFighter(
           TournamentRivalFighter, request.enemies.front().species,
           {static_cast<float>(rival.x), static_cast<float>(rival.z)},
           assets::yawFromOriginal(arena->rivalYaw)))) {
    fighters.push_back(TournamentRivalFighter);
  }
  auto started = battle.start(std::move(request), std::move(fighters), true);
  if (!started) {
    core::logWarning("[port:tournament] STD_runMatch (std_setup.c:401): {}; the tournament ends",
                     started.error().message);
    end(scenes, scene);
    return;
  }
  parts_.flow.matchRunning = true;
  // STD_combatSetup: the cup's camera, its nearest distance at 200 as the banner opens.
  if (arena && parts_.ports.matchScreen != nullptr) {
    show.camera.emplace(arena->camera);
  }
  show.seen.reset();
  show.attackFrames = {};
  show.timeUpDone = false;
}

void StoryTournament::tick(double seconds, BattleScreen& battle, FieldFeature& scene) {
  TournamentShow& show = parts_.show;
  const bool running = parts_.flow.running;
  const bool showing = show.intro || show.camera || parts_.champion.show;
  if (running && parts_.arena.stage && !showing && !battle.active()) {
    // STD_applyRotatingCamera between the matches, 2 a frame.
    show.confirm = false;
    show.frameSeconds += seconds;
    bool turned = false;
    while (show.frameSeconds >= TournamentShowFrameSeconds) {
      show.frameSeconds -= TournamentShowFrameSeconds;
      show.turnCamera.tick();
      turned = true;
    }
    if (turned) {
      showArena(parts_, scene, show.turnCamera.view());
    }
    return;
  }
  if (!running || !showing) {
    show.confirm = false;
    return;
  }
  show.frameSeconds += seconds;
  while (show.frameSeconds >= TournamentShowFrameSeconds) {
    show.frameSeconds -= TournamentShowFrameSeconds;
    showFrame(parts_, battle, scene, std::exchange(show.confirm, false));
  }
}

void StoryTournament::end(session::StoryScenes& scenes, FieldFeature& scene) {
  TournamentFlow& flow = parts_.flow;
  flow.running = false;
  flow.matchDue = false;
  flow.championNext = false;
  parts_.show.intro.reset();
  if (parts_.champion.show) {
    parts_.champion.show.reset();
    if (auto podium = assets::AssetId::parse(parts_.champion.podiumModel)) {
      scene.parts().maps.props.setPosedProps(*podium, {});
    }
    showLetters(parts_, scene, {});
    scene.parts().battle.fighters.releaseFighters();
  }
  parts_.show.request.reset();
  clearShow(parts_, scene);
  if (parts_.ports.bracket != nullptr) {
    parts_.ports.bracket->close();
  }
  leaveArena(parts_, scene);
  if (auto finished = parts_.ports.tournament->run().finish(*parts_.ports.session); !finished) {
    core::logWarning("[port:tournament] startTournament (utils2.c:662): {}",
                     finished.error().message);
  }
  if (std::exchange(parts_.flow.storyWaits, true)) {
    scenes.screenClosed();
  }
}

} // namespace dwe::app
