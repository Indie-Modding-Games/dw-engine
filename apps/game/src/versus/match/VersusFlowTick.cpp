#include <CoreLog.hpp>
#include <NameKeys.hpp>

#include <algorithm>
#include <cstddef>
#include <string>
#include <utility>
#include <vector>

#include "versus/match/VersusFlowState.hpp"

namespace dwe::app::versus_flow {
namespace {

using game::versus::LinkFailure;
using game::versus::LinkPhase;
using game::versus::Side;

// The game ticks 60 times a second and the battle 20 (battle_main.c: BTL_battleTickFrame).
constexpr std::int64_t TicksPerFrame = 3;
// How long a battle's result stays before the next battle (vs_scene.c: VS_playVersusIntroSequence
// shows the score between battles): 3 seconds of battle frames, or a confirm.
constexpr std::int32_t IntermissionFrames = 60;
// The lines of the battle's log on screen.
constexpr std::size_t LogLines = 4;

// The text key that tells the player why the series ended.
std::string failureKey(LinkFailure failure) {
  switch (failure) {
  case LinkFailure::None:
    return "versus.error.unknown";
  case LinkFailure::NoAnswer:
    return "versus.error.no_answer";
  case LinkFailure::Silence:
    return "versus.error.silence";
  case LinkFailure::Left:
    return "versus.error.left";
  case LinkFailure::ProtocolMismatch:
  case LinkFailure::VersionMismatch:
    return "versus.error.version";
  case LinkFailure::ContentMismatch:
    return "versus.error.content";
  case LinkFailure::BadLineup:
    return "versus.error.lineup";
  case LinkFailure::SpeciesMissingHere:
    return "versus.error.species_missing_here";
  case LinkFailure::SpeciesMissingThere:
    return "versus.error.species_missing_there";
  case LinkFailure::SpeciesDiffers:
    return "versus.error.species_differs";
  case LinkFailure::Desync:
    return "versus.error.desync";
  case LinkFailure::Damaged:
    return "versus.error.damaged";
  case LinkFailure::NoServer:
    return "versus.error.no_server";
  case LinkFailure::ServerUnreachable:
    return "versus.error.server_unreachable";
  case LinkFailure::WrongCode:
    return "versus.error.wrong_code";
  case LinkFailure::RoomFull:
    return "versus.error.room_full";
  case LinkFailure::TimedOut:
    return "versus.error.timed_out";
  case LinkFailure::NoRoute:
    return "versus.error.no_route";
  case LinkFailure::Disconnected:
    return "versus.error.disconnected";
  case LinkFailure::Refused:
    return "versus.error.refused";
  case LinkFailure::NoRelay:
    return "versus.error.no_relay";
  }
  return "versus.error.unknown";
}

void takeEvents(VersusFlowState& s, const game::battle::BattleEvents& events) {
  const session::BattleAdapter& battles = *s.desc.battles;
  const screens::NameKeys names{battles.tables().species().table(), nullptr,
                                &battles.tables().catalog()};
  const auto& host = s.series->link().lineup(Side::Host);
  const auto& guest = s.series->link().lineup(Side::Guest);
  const auto round = static_cast<std::size_t>(s.series->link().series().round());
  const auto nameOf = [&](game::battle::FighterId id) {
    const auto& lineup = id == game::battle::PartnerId ? host : guest;
    return lineup && round < lineup->size() ? lineup->at(round).name : std::string{};
  };
  for (const game::battle::BattleEvent& event : events) {
    VersusLogLine line{.key = {},
                       .who = nameOf(event.fighter),
                       .what = event.move ? names.move(*event.move) : std::string{},
                       .amount = event.amount};
    switch (event.kind) {
    case game::battle::EventKind::AttackStarted:
      line.key = "versus.log.attack";
      break;
    case game::battle::EventKind::AttackHit:
      line.key = "versus.log.hit";
      break;
    case game::battle::EventKind::FinisherStarted:
      line.key = "versus.log.finisher";
      break;
    case game::battle::EventKind::Disobeyed:
      line.key = "versus.log.disobey";
      break;
    case game::battle::EventKind::Fainted:
      line.key = "versus.log.faint";
      break;
    default:
      continue;
    }
    s.log.push_back(std::move(line));
    if (s.log.size() > LogLines) {
      s.log.pop_front();
    }
  }
}

// Between two battles: without a view, a short wait; with one, the battle's end as the view shows
// it, then the score screen, then the next battle or, after the last, the result.
void tickPresentation(VersusFlowState& s) {
  using Moment = game::tournament::VersusScoreShow::Moment;
  VersusBattleView* view = s.desc.view;
  if (view == nullptr) {
    s.intermissionFrames = std::max(s.intermissionFrames - 1, 0);
    if (s.intermissionFrames == 0) {
      startBattle(s);
    }
    return;
  }
  if (view->presenting()) {
    view->presentFrame(std::exchange(s.confirmed, false));
    return;
  }
  if (!s.scoring) {
    // The battle's end has shown: the score after it.
    startScore(s, s.series->link().series().finished() ? Moment::Last : Moment::Between);
    return;
  }
  s.score->tick();
  if (!s.score->done()) {
    return;
  }
  s.scoring = false;
  view->showScore(false, false, std::nullopt);
  if (s.score->moment() == Moment::Last) {
    view->battlesOver();
    s.view = View::Result;
  } else {
    startBattle(s);
  }
}

} // namespace

void tick(VersusFlowState& s, net::Millis now) {
  ++s.ticks;
  if (!s.series) {
    return;
  }
  s.series->poll(now);
  if (s.room && s.link != nullptr) {
    s.room->observe(*s.link);
  }
  game::versus::VersusLink& link = s.series->link();
  // Once the series is decided the other player may leave while this one still shows its end.
  if (link.phase() == LinkPhase::Failed && !link.series().finished()) {
    if (s.view != View::Error && s.view != View::Result) {
      core::logWarning("versus: the series ended: {} {}", failureKey(link.failure()),
                       link.failedSpecies());
      const std::string species = link.failedSpecies();
      fail(s, failureKey(link.failure()));
      s.error.species = species;
    }
    return;
  }
  if ((s.view == View::Hosting || s.view == View::Joining) &&
      link.phase() != LinkPhase::Connecting) {
    enterSavePick(s);
  }
  if (s.view == View::WaitingLineup && link.phase() == LinkPhase::Playing) {
    // Both lineups are in: the room is ready, and the series starts.
    if (s.room) {
      s.room->markReady(true);
      s.room->markPlaying();
    }
    if (s.desc.view != nullptr) {
      // VS_CURRENT_BATTLE -1: the score before the first battle, on the series' arena.
      s.desc.view->useArena(arenaOf(s));
      startScore(s, game::tournament::VersusScoreShow::Moment::First);
    } else {
      startBattle(s);
    }
  }
  if (s.ticks % TicksPerFrame != 0) {
    return;
  }
  // A finished battle plays on until both machines agree on its result; its end shows after.
  if (s.view == View::Match && s.desc.view != nullptr && s.desc.view->presenting() &&
      !s.series->battle()->finished()) {
    s.leaveFrames = std::max(s.leaveFrames - 1, 0);
    s.desc.view->presentFrame(std::exchange(s.confirmed, false));
  } else if (s.view == View::Match) {
    s.leaveFrames = std::max(s.leaveFrames - 1, 0);
    ++s.shownFrames;
    const std::int64_t before = s.series->battle()->state().frame;
    const std::vector<game::battle::BattleEvents> ticks = s.series->frame();
    for (const game::battle::BattleEvents& events : ticks) {
      takeEvents(s, events);
    }
    if (s.desc.view != nullptr) {
      s.desc.view->battleFrame(*s.series->battle(), ticks);
    }
    s.stalledFrames = s.series->battle()->state().frame == before ? s.stalledFrames + 1 : 0;
    if (s.series->roundSettled()) {
      s.view = link.phase() == LinkPhase::Finished && s.desc.view == nullptr ? View::Result
                                                                             : View::Intermission;
      s.intermissionFrames = IntermissionFrames;
    }
  } else if (s.view == View::Intermission) {
    tickPresentation(s);
  }
  if (s.view == View::Result && s.room) {
    s.room->close();
  }
}

} // namespace dwe::app::versus_flow
