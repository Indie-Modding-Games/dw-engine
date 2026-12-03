#include "versus/match/VersusFlow.hpp"

#include <dwe/core/log.hpp>
#include <dwe/net/signal.hpp>
#include <dwe/session/versus_match.hpp>

#include <algorithm>
#include <cstddef>
#include <utility>
#include <vector>

namespace dwe::app {

VersusFlow::VersusFlow(VersusFlowDesc desc) : state_{std::move(desc)} {}

VersusFlow::~VersusFlow() = default;

void VersusFlow::open() {
  versus_flow::reset(state_);
}

void VersusFlow::act(std::string_view action) {
  versus_flow::act(state_, action);
}

void VersusFlow::type(std::string_view text, bool enter) {
  versus_flow::type(state_, text, enter);
}

void VersusFlow::tick(net::Millis now) {
  versus_flow::tick(state_, now);
}

screens::ScreenSettings VersusFlow::settings() const {
  return versus_flow::settings(state_);
}

namespace versus_flow {
namespace {

using game::battle::Command;
using game::versus::LinkPhase;
using game::versus::Side;

// Where both machines place the fighters without an arena's start: no map, the rules' arena
// radius holds them, the host's fighter south and the guest's north, and nobody standing aside.
const session::VersusPlacement Placement{.map = "",
                                         .host = {.x = 0, .z = -300},
                                         .guest = {.x = 0, .z = 300},
                                         .bystander = {.x = 0, .z = -4000}};

} // namespace

void reset(VersusFlowState& s) {
  // The result comes after the view has already shown the series' end.
  if (s.series && s.desc.view != nullptr && s.view != View::Result) {
    s.desc.view->battlesOver();
  }
  s.series.reset();
  s.link.reset();
  if (s.room) {
    s.room->close();
  }
  s.view = View::Menu;
  s.closed = false;
  s.menu.cursor = 0;
  s.menu.typed.clear();
  s.menu.badEntry = false;
  s.menu.picks.clear();
  s.log.clear();
  s.score.reset();
  s.scoring = false;
  s.confirmed = false;
}

std::int32_t seriesLength(const VersusFlowState& s) {
  if (s.series && s.series->link().setup()) {
    return s.series->link().setup()->battles;
  }
  const auto* rules = s.desc.battles != nullptr ? &s.desc.battles->rules() : nullptr;
  if (rules == nullptr || !rules->versus || rules->versus->series.empty()) {
    return 1;
  }
  return rules->versus->series.at(static_cast<std::size_t>(s.menu.seriesChoice));
}

std::int32_t arenaOf(const VersusFlowState& s) {
  if (s.series && s.series->link().setup()) {
    return s.series->link().setup()->arena;
  }
  const auto* rules = s.desc.battles != nullptr ? &s.desc.battles->rules() : nullptr;
  if (rules == nullptr || !rules->versus || rules->versus->arenas.empty()) {
    return 0;
  }
  return rules->versus->arenas.at(static_cast<std::size_t>(s.menu.arenaChoice));
}

bool enoughPartners(const VersusFlowState& s, const VersusSave& save) {
  // vs_select.c: VS__tickSelectMode offers a series only when both players registered as many
  // partners as it has battles. Online the host picks the length first, so a save with fewer
  // registered partners than the series' battles cannot be picked.
  return static_cast<std::int32_t>(save.partners.size()) >= seriesLength(s);
}

void moveCursor(VersusFlowState& s, std::int32_t step, std::int32_t count) {
  if (count > 0) {
    s.menu.cursor = std::clamp(s.menu.cursor + step, 0, count - 1);
  }
}

void leave(VersusFlowState& s) {
  if (s.series && s.series->link().phase() != LinkPhase::Failed) {
    s.series->link().leave();
  }
  reset(s);
}

void fail(VersusFlowState& s, std::string key, std::string detail) {
  if (s.desc.view != nullptr) {
    s.desc.view->battlesOver();
  }
  if (s.room) {
    s.room->close(key);
  }
  if (!detail.empty()) {
    core::logWarning("versus: {}", detail);
  }
  s.errorKey = std::move(key);
  s.errorDetail = std::move(detail);
  s.view = View::Error;
  s.menu.cursor = 0;
}

void startHosting(VersusFlowState& s) {
  s.room.emplace(
      net::RoomSessionDesc{.hosting = true, .listed = false, .code = {}, .server = {}, .open = {}});
  s.link = s.desc.host();
  s.room->observe(*s.link);
  const game::versus::SeriesSetup setup{.battles = seriesLength(s),
                                        .arena = arenaOf(s),
                                        .seed = s.desc.seed(),
                                        .inputDelay = game::versus::DefaultInputDelay,
                                        .boostedMoves =
                                            s.desc.boostedMoves && s.desc.boostedMoves()};
  s.series.emplace(*s.desc.battles, game::versus::VersusLink::host(*s.link, s.desc.identity, setup),
                   Placement);
  core::logInfo("versus: hosting a series of {} on arena {}", setup.battles, setup.arena);
  s.view = View::Hosting;
}

void startJoining(VersusFlowState& s) {
  const std::optional<std::string> code = net::normalizedRoomCode(s.menu.typed);
  if (!code) {
    s.menu.badEntry = true;
    return;
  }
  s.room.emplace(net::RoomSessionDesc{
      .hosting = false, .listed = false, .code = *code, .server = {}, .open = {}});
  s.link = s.desc.join(*code);
  s.room->observe(*s.link);
  s.series.emplace(*s.desc.battles, game::versus::VersusLink::guest(*s.link, s.desc.identity),
                   Placement);
  core::logInfo("versus: joining room {}", *code);
  s.view = View::Joining;
}

void enterSavePick(VersusFlowState& s) {
  s.menu.saves = s.desc.saves ? s.desc.saves() : std::vector<VersusSave>{};
  s.view = View::SavePick;
  s.menu.cursor = 0;
}

void pickPartner(VersusFlowState& s) {
  const std::vector<session::RegisteredPartner>& partners =
      s.menu.saves.at(static_cast<std::size_t>(s.menu.save)).partners;
  if (s.menu.cursor < 0 || static_cast<std::size_t>(s.menu.cursor) >= partners.size()) {
    return;
  }
  // vs_select.c: VS__isAlreadySelected: a partner goes into the lineup once.
  if (std::ranges::contains(s.menu.picks, s.menu.cursor)) {
    return;
  }
  s.menu.picks.push_back(s.menu.cursor);
  if (static_cast<std::int32_t>(s.menu.picks.size()) < seriesLength(s)) {
    return;
  }
  std::vector<game::versus::VersusFighter> lineup;
  for (const std::int32_t pick : s.menu.picks) {
    lineup.push_back(session::versusFighterOf(partners.at(static_cast<std::size_t>(pick))));
  }
  // The guest's partners are checked by the host's battles too: one this content cannot build
  // ends the series for both (BadLineup) as the first battle starts.
  if (auto sent = s.series->link().sendLineup(std::move(lineup)); !sent) {
    fail(s, "versus.error.lineup", sent.error().message);
    return;
  }
  s.view = View::WaitingLineup;
}

void startBattle(VersusFlowState& s) {
  VersusBattleView* view = s.desc.view;
  // vs_scene.c: VS_initializeVS: VS_loadVSAssets(VS_BATTLE_SETUP.stage); vs_intro.c:
  // VS__placePlayer1 and VS__placePlayer2 put the fighters at the arena's start.
  const std::int32_t arena = arenaOf(s);
  if (s.desc.placement) {
    if (const std::optional<session::VersusPlacement> placement = s.desc.placement(arena)) {
      s.series->setPlacement(*placement);
    }
  }
  if (view != nullptr) {
    view->showScore(false, false, std::nullopt);
    view->useArena(arena);
  }
  auto started = s.series->startNext([view](game::battle::Battle& battle) {
    if (view != nullptr) {
      view->battleStarted(battle);
    }
  });
  if (!started) {
    fail(s, "versus.error.lineup", started.error().message);
    return;
  }
  s.view = View::Match;
  // vs_combat.c: VS__combatInit: the cursor starts on the last command (your call).
  s.menu.cursor = std::max(static_cast<std::int32_t>(localMenu(s).size()) - 1, 0);
  s.confirmed = false;
  s.shownFrames = 0;
  s.stalledFrames = 0;
  s.leaveFrames = 0;
  s.log.clear();
}

// vs_scene.c: VS_initializeVS: VS_playVersusIntroSequence before the first battle and after each
// one; the arena hides while it shows, and after the last battle the winner's letters show over it.
void startScore(VersusFlowState& s, game::tournament::VersusScoreShow::Moment moment) {
  using Moment = game::tournament::VersusScoreShow::Moment;
  if (!s.score) {
    s.score.emplace(seriesLength(s));
  }
  s.score->start(moment);
  std::optional<std::size_t> winner;
  if (moment == Moment::Last) {
    if (const auto side = s.series->link().series().winner()) {
      winner = *side == Side::Host ? 0 : 1;
      s.outcome = *side == s.series->link().side();
    }
  }
  s.desc.view->showScore(true, moment == Moment::Last, winner);
  s.scoring = true;
  s.view = View::Intermission;
  s.menu.cursor = 0;
}

std::vector<Command> localMenu(const VersusFlowState& s) {
  if (!s.series || s.series->battle() == nullptr) {
    return {};
  }
  return s.series->battle()->menuOf(s.series->localFighter());
}

} // namespace versus_flow

} // namespace dwe::app
