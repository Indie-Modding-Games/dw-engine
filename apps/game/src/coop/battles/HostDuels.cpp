// An engine addition: the original has no online play (apps/docs/architecture/multiplayer.md, §6
// decision 3).
#include <CoreLog.hpp>

#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "coop/battle_view/CoopBattleView.hpp"
#include "coop/battles/BattleSpoils.hpp"
#include "coop/battles/HostBattles.hpp"
#include "field/scene/FieldParts.hpp"
#include "play/session/PlaySession.hpp"

// The friendly duels the host runs (coop/duels/CoopDuels.hpp; coop-combat.md, "Friendly duels").
// The host's own partner is always the duel's partner side when the host duels; between two guests
// the challenger's is, as a visitor's, and the host only watches.
namespace dwe::app {

namespace coop = game::coop;

bool HostBattles::startDuel(PlaySession& play, const coop::DuelState& duel) {
  HostBattleState& s = state_;
  if (s.referee.running() || play.battleScreen().active()) {
    return false;
  }
  const auto [challenger, challenged] = duel.players;
  const coop::PlayerId starter = challenged == coop::HostPlayerId ? challenged : challenger;
  const coop::PlayerId rival = starter == challenger ? challenged : challenger;
  const auto partnerOf = [&](coop::PlayerId player) -> std::optional<session::VisitingPartner> {
    const auto profile = s.referee.lastProfile(player);
    return profile ? std::optional{visitorOf(*profile)} : std::nullopt;
  };
  std::optional<PlaySession::DuelFighter> visitor;
  if (starter != coop::HostPlayerId) {
    auto partner = partnerOf(starter);
    if (!partner) {
      core::logWarning("coop: duel {} did not start: player {}'s partner is unknown", duel.duel,
                       starter);
      return false;
    }
    visitor = PlaySession::DuelFighter{.owner = starter, .partner = std::move(*partner)};
  }
  auto rivalPartner = partnerOf(rival);
  if (!rivalPartner) {
    core::logWarning("coop: duel {} did not start: player {}'s partner is unknown", duel.duel,
                     rival);
    return false;
  }
  if (auto started = play.startDuelBattle(std::move(visitor),
                                          {.owner = rival, .partner = std::move(*rivalPartner)});
      !started) {
    core::logWarning("coop: duel {} did not start: {}", duel.duel, started.error().message);
    return false;
  }
  const game::battle::Battle* battle = play.battleScreen().battle();
  std::vector<std::string> species;
  for (const auto& fighter : battle->state().fighters) {
    species.push_back(fighter.combatant.species);
  }
  s.frames = 0;
  coop::BattleBegin begin = s.referee.beginDuel(starter, rival, duel.duel,
                                                play.scene().field().terrain().mapId(), std::move(species));
  begin.moves = coopBattleMovesOf(*battle);
  s.duel = duel.duel;
  core::logInfo("coop: duel {} began: player {}'s partner against player {}'s", duel.duel, starter,
                rival);
  sendAll(s, begin);
  return true;
}

void HostBattles::concedeDuel(PlaySession& play, coop::PlayerId player) {
  HostBattleState& s = state_;
  if (s.duel) {
    static_cast<void>(play.battleScreen().coop().concedeDuel(player));
  }
}

// Nothing of a duel is sent back: each player's partner stays as it was before it.
void endDuel(HostBattleState& s, PlaySession& play, coop::PlayerId starter, coop::PlayerId rival) {
  BattleScreen& screen = play.battleScreen();
  const std::optional<game::battle::BattleResult> result = screen.coop().takeDuelResult();
  static_cast<void>(screen.coop().takeCoopOutcome());
  static_cast<void>(screen.coop().takeLeftMap());
  static_cast<void>(screen.coop().takeVisitorResult());
  static_cast<void>(screen.coop().takeAllyResults());
  const coop::BattleOutcome outcome =
      result ? coopOutcomeOf(result->outcome) : coop::BattleOutcome::Fled;
  for (coop::BattleReferee::Addressed& end : s.referee.end(outcome, {}, 0, {})) {
    sendTo(s, end.to, std::move(end.end));
  }
  DuelEnded ended{.duel = s.duel.value_or(0), .winner = std::nullopt, .failed = !result};
  if (result && !result->draw) {
    ended.winner = result->outcome == game::battle::Outcome::Victory ? starter : rival;
  }
  s.duelEnded = ended;
  s.duel.reset();
  play.scene().parts().battle.fighters.setBattlePartner(std::nullopt);
}

// A duelist commands its own partner and charges its own finisher; no items, cheers or orders.
bool duelAllows(const BattleScreen& screen, coop::PlayerId from, coop::BattleActionKind kind) {
  if (kind == coop::BattleActionKind::Command || kind == coop::BattleActionKind::CloseEnd) {
    return true;
  }
  const game::battle::Battle* battle = screen.battle();
  if (kind != coop::BattleActionKind::Cheer || battle == nullptr) {
    return false;
  }
  const game::battle::FinisherState& finisher = battle->state().finisher;
  return finisher.charging && screen.coopView().fighterOf(from) == finisher.fighter;
}

} // namespace dwe::app
