#include <dwe/core/log.hpp>
#include <dwe/session/game_session.hpp>

#include <cstddef>
#include <string_view>

#include "arena_letters.hpp"
#include "arena_view.hpp"
#include "battle/screen/BattleScreen.hpp"
#include "tournament/medals/StoryTournamentParts.hpp"
#include "tournament_match_screen.hpp"

namespace dwe::app {
namespace {

using game::tournament::MatchEnding;

// std_main.c: STD_tickIntroStats: playSound(0, 0x16) while the stats count.
constexpr std::int64_t SystemSoundSlot = 0;
constexpr std::int32_t StatsCountSound = 0x16;

std::string firstLetters(std::string_view text, std::int32_t count) {
  std::size_t at = 0;
  for (std::int32_t shown = 0; shown < count && at < text.size(); ++shown) {
    ++at;
    while (at < text.size() && (static_cast<unsigned char>(text[at]) & 0xC0U) == 0x80U) {
      ++at;
    }
  }
  return std::string{text.substr(0, at)};
}

// STD_runIntro: as each fighter walks in, playMusic(STD_MUSIC, 0) for the partner and 1 for the
// rival.
void playIntroSong(const TournamentParts& parts, std::int32_t turn) {
  const std::optional<session::TournamentAdapter::ArenaStage>& arena = parts.arena.stage;
  session::GameSession* session = parts.ports.session;
  if (!arena || !arena->musicFont || !arena->music || session == nullptr ||
      session->music() == nullptr) {
    return;
  }
  const std::int32_t track = turn == 0 ? arena->music->partnerIntro : arena->music->rivalIntro;
  core::logDebug("[port:audio] STD_runIntro (std_main.c:1918, 1948): playMusic(STD_MUSIC {}, {})",
                 *arena->musicFont, track);
  session->music()->playSong({.font = *arena->musicFont, .track = track});
}

void introFrame(TournamentParts& parts, FieldScene& scene, bool confirm,
                TournamentMatchView& shown) {
  TournamentShow& show = parts.show;
  game::tournament::MatchIntro& intro = *show.intro;
  session::GameSession* session = parts.ports.session;
  intro.tick(confirm, {});
  if (const std::optional<std::int32_t> turn = intro.takeMusic()) {
    playIntroSong(parts, *turn);
  }
  if (intro.counting() && session != nullptr && session->sound() != nullptr) {
    session->sound()->playSound(SystemSoundSlot, StatsCountSound);
  }
  for (std::size_t i = 0; i < 2; ++i) {
    const game::tournament::MatchIntro::Figure& figure = intro.figure(i);
    const game::battle::Point ground = battlePointOf(figure.position);
    scene.holdFighter(i == 0 ? std::nullopt : std::optional{TournamentRivalFighter},
                      FighterFigure{.x = static_cast<float>(ground.x),
                                    .z = static_cast<float>(ground.z),
                                    .yaw = assets::yawFromOriginal(figure.yaw),
                                    .clip = figure.clip,
                                    .starts = figure.starts});
  }
  scene.runFighters(TournamentShowFrameSeconds);
  show.view = intro.view();
  if (!intro.done()) {
    const std::string& name = intro.turn() == 0 ? show.partnerName : show.rivalName;
    shown.intro = TournamentMatchView::Intro{.name = firstLetters(name, intro.nameShown()),
                                             .nameY = intro.nameY(),
                                             .stats = intro.stats(),
                                             .counted = intro.statsCounted()};
  }
}

void watchFight(TournamentShow& show, const game::battle::Battle& fight) {
  const game::battle::BattleState& state = fight.state();
  const game::battle::Fighter& partner = state.partner();
  const game::battle::Fighter& rival = state.fighters.at(1);
  TournamentSeen seen{
      .partner = arenaPointOf(partner.position),
      .rival = arenaPointOf(rival.position),
      .partnerBody = {.height = partner.combatant.height, .radius = partner.combatant.radius},
      .rivalBody = {.height = rival.combatant.height, .radius = rival.combatant.radius},
      .partnerLost = 0,
      .rivalLost = 0,
      .seconds = -1,
      .partnerDown = partner.defeated(),
      .rivalDown = rival.defeated()};
  seen.figures = fightFiguresOf(fight);
  if (state.matchClock) {
    // STD_DAMAGE: the HP each side lost since the match started.
    seen.partnerLost = state.matchClock->partnerStartHp - partner.hp;
    seen.rivalLost = state.matchClock->enemyStartHp - rival.hp;
    seen.seconds = state.matchClock->seconds;
  }
  show.seen = seen;
}

// STD_setupMoveExecution's camera: tells the match camera of the moves that started.
void noteMoveStarts(TournamentShow& show, const game::battle::Battle& fight) {
  const game::battle::BattleState& state = fight.state();
  for (std::size_t i = 0; i < show.attackFrames.size(); ++i) {
    const game::battle::Fighter& fighter = state.fighters.at(i);
    std::optional<std::int32_t>& last = show.attackFrames.at(i);
    if (!fighter.attack) {
      last.reset();
      continue;
    }
    const bool started = !last || fighter.attack->frame < *last;
    last = fighter.attack->frame;
    // The flattened fighter's shot has no technique camera (STD_startQueuedMove skips
    // STD_setupMoveExecution).
    if (!started || fighter.attack->move == fight.moves().flattenedShot()) {
      continue;
    }
    const std::optional<std::size_t> focused = show.camera->focused();
    std::optional<std::int32_t> focusedRange;
    if (focused && show.seen) {
      focusedRange = show.seen->figures.at(*focused).moveRange;
    }
    show.camera->moveStarted(
        i, static_cast<std::int32_t>(fight.moves().at(fighter.attack->move).range), focusedRange,
        show.random);
  }
}

void startLetters(TournamentShow& show, MatchEnding ending) {
  show.letters.emplace(ending, show.random);
  show.lettersModel =
      std::string{ending == MatchEnding::Drawn ? DrawLetters.model : WinLoseLetters.model};
  if (ending != MatchEnding::Drawn && show.seen) {
    show.endCamera.emplace(show.seen->partner, show.seen->partnerBody, show.seen->rival,
                           show.seen->rivalBody, show.random);
  }
  core::logInfo("[port:tournament] {}: the match's letters",
                ending == MatchEnding::Won    ? "STD_addWinScene (std_hud.c)"
                : ending == MatchEnding::Lost ? "STD_addLoseScene (std_hud.c)"
                                              : "STD_addVersusModelScene");
}

// The match camera on this frame of the fight.
void tickMatchCamera(TournamentShow& show, BattleScreen& battle,
                     const game::battle::Battle& fight) {
  if (battle.introShowing()) {
    show.camera->tickBanner(true);
    return;
  }
  bool busy = false;
  for (const game::battle::Fighter& fighter : fight.state().fighters) {
    busy = busy || fighter.pose == game::battle::Pose::Attacking ||
           fighter.pose == game::battle::Pose::HitReaction;
  }
  noteMoveStarts(show, fight);
  show.camera->tickFight(busy, show.random);
}

void followFight(TournamentShow& show, BattleScreen& battle, const game::battle::Battle& fight) {
  watchFight(show, fight);
  // tickPartnerAI, tickEnemyAI: a fighter fell with the other standing: selectRandomCamera
  // (mode 5), STD_addWinScene(1) or STD_addLoseScene, STD_startCameraIntro.
  if (!show.letters && (show.seen->partnerDown || show.seen->rivalDown)) {
    startLetters(show, show.seen->rivalDown && !show.seen->partnerDown ? MatchEnding::Won
                                                                       : MatchEnding::Lost);
  }
  if (show.camera) {
    tickMatchCamera(show, battle, fight);
  }
}

// STD_tickBattleResultScreen: the time ran out with both standing.
void tickTimeUp(TournamentShow& show, BattleScreen& battle, bool confirm) {
  const TournamentSeen& seen = *show.seen;
  const bool draw = seen.partnerLost == seen.rivalLost;
  if (!show.timeUp) {
    show.timeUp.emplace(draw);
    battle.options().holdMatchEnd(true);
    core::logInfo("[port:tournament] STD_tickBattleResultScreen (std_main.c:4690): time up, "
                  "damage dealt {} taken {}",
                  seen.rivalLost, seen.partnerLost);
  }
  show.timeUp->tick(confirm);
  if (show.timeUp->done()) {
    show.timeUpDone = true;
    show.timeUp.reset();
    startLetters(show,
                 draw ? MatchEnding::Drawn
                      : (seen.partnerLost < seen.rivalLost ? MatchEnding::Won : MatchEnding::Lost));
  }
}

void fightFrame(TournamentShow& show, BattleScreen& battle, bool confirm,
                TournamentMatchView& shown) {
  if (const game::battle::Battle* fight = battle.battle();
      fight != nullptr && fight->state().fighters.size() > 1) {
    followFight(show, battle, *fight);
  } else if (battle.options().matchEnding() && show.seen && !show.timeUpDone &&
             show.seen->seconds == 0 && !show.seen->partnerDown && !show.seen->rivalDown) {
    tickTimeUp(show, battle, confirm);
  }
  if (show.timeUpDone &&
      (!show.letters || show.letters->ending() != MatchEnding::Drawn || show.letters->finished())) {
    battle.options().holdMatchEnd(false);
  }
  if (show.letters) {
    show.letters->tick();
  }
  if (show.endCamera) {
    show.endCamera->tick();
    show.view = show.endCamera->view(show.seen->rival, std::nullopt);
  } else if (show.camera && show.seen) {
    show.view = show.camera->view(show.seen->figures, std::nullopt);
  }
  if (show.timeUp) {
    shown.timeUp = TournamentMatchView::TimeUp{.box = show.timeUp->boxShown(),
                                               .partner = show.partnerName,
                                               .rival = show.rivalName,
                                               .dealt = show.seen->rivalLost,
                                               .taken = show.seen->partnerLost};
  }
  if (show.letters && show.letters->ending() == MatchEnding::Lost) {
    shown.wipe = show.letters->scene().wipe;
  }
}

} // namespace

void showFrame(TournamentParts& parts, BattleScreen& battle, FieldScene& scene, bool confirm) {
  TournamentShow& show = parts.show;
  if (parts.champion.show) {
    if (!parts.champion.show->done()) {
      championFrame(parts, scene);
    }
    return;
  }
  TournamentMatchView shown;
  if (show.intro) {
    if (show.intro->done()) {
      return;
    }
    introFrame(parts, scene, confirm, shown);
  } else {
    fightFrame(show, battle, confirm, shown);
  }
  if (show.view) {
    showArena(parts, scene, *show.view);
  }
  TournamentMatchScreen* screen = parts.ports.matchScreen;
  if (screen != nullptr) {
    if (shown.intro || shown.timeUp || !shown.wipe.empty()) {
      screen->show(shown);
    } else {
      screen->hide();
    }
  }
}

} // namespace dwe::app
