// An engine addition: the original has no online play (docs/architecture/multiplayer.md, §6
// decision 3).
#include "coop/battles/HostBattles.hpp"

#include <CoreLog.hpp>
#include <FieldParts.hpp>

#include <algorithm>
#include <array>
#include <cstdint>
#include <iterator>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

#include "battle_trigger.hpp"
#include "coop/battle_view/CoopBattleView.hpp"
#include "coop/battles/BattleFigures.hpp"
#include "coop/battles/BattleOffers.hpp"
#include "coop/battles/BattleSpoils.hpp"
#include "coop/battles/CoopBattleEvents.hpp"
#include "coop/world/CoopWorld.hpp"
#include "play/session/PlaySession.hpp"

namespace dwe::app {
namespace {

namespace coop = game::coop;

constexpr std::uint64_t FrameTicks = 3;

BattleOffers offersOf(const HostBattleState& s, const PlaySession& play) {
  return {s.referee, play, s.here, s.sessionLevel, s.apart.players};
}

} // namespace

void HostBattles::tick(const BattleTick& tick) {
  HostBattleState& s = state_;
  PlaySession& play = tick.play;
  s.peers.assign(tick.peers.begin(), tick.peers.end());
  s.here.assign(tick.here.begin(), tick.here.end());
  s.ticks = tick.tick;
  receive(s, play);
  followOwnBattle(s, play);
  for (const coop::BattleReferee::WaitingAsk& waiting :
       std::vector<coop::BattleReferee::WaitingAsk>{s.referee.waiting()}) {
    answer(s, play, waiting.guest, waiting.ask);
  }
  const BattleOffers offers = offersOf(s, play);
  offers.seat(play.battleScreen(), coop::HostPlayerId, offers.freeAllies(coop::HostPlayerId));
}

void HostBattles::setApart(BattlesApart apart) {
  state_.apart = std::move(apart);
  state_.apartFights.update(state_.apart.others, state_.apart.now);
}

bool HostBattles::partnersDying(const PlaySession& play,
                                std::span<const coop::PlayerId> here) const {
  const HostBattleState& s = state_;
  return BattleOffers{s.referee, play, here, s.sessionLevel, s.apart.players}.partnersDying();
}

void receive(HostBattleState& s, PlaySession& play) {
  for (const CoopBattlePeer& peer : s.peers) {
    if (peer.bridge == nullptr || !coop::validGuest(peer.id)) {
      continue;
    }
    if (!s.referee.present(peer.id)) {
      s.referee.guestJoined(peer.id);
    }
    while (auto message = peer.bridge->receiveBattle()) {
      if (const auto* ask = std::get_if<coop::BattleAsk>(&*message)) {
        answer(s, play, peer.id, *ask);
      } else if (const auto* action = std::get_if<coop::BattleAction>(&*message)) {
        apply(s, play, peer.id, *action);
      } else if (const auto* offer = std::get_if<coop::BattleOffer>(&*message)) {
        s.referee.receive(peer.id, *offer);
      }
    }
  }
}

// A battle of the host's own began (its story's, a tournament's, the console's); while one runs
// each guest's frame shows its own partner's strip, bag and finisher.
void followOwnBattle(HostBattleState& s, PlaySession& play) {
  BattleScreen& screen = play.battleScreen();
  if (screen.active() && !s.referee.running()) {
    static_cast<void>(screen.coop().takeCoopOutcome());
    static_cast<void>(screen.coop().takeLeftMap());
    sendAll(s, beginOf(s, play, coop::HostPlayerId, 0));
  }
  if (s.referee.running() && screen.active()) {
    for (const coop::PlayerId guest : s.referee.guests()) {
      if (s.referee.roleOf(guest) == coop::BattleRole::Ally &&
          !std::ranges::contains(s.here, guest)) {
        screen.coop().withdrawAlly(guest);
      }
    }
  }
  if (const game::battle::Battle* battle = screen.battle();
      battle != nullptr && s.referee.running() && screen.active()) {
    s.cues.observe(battle->state(), battle->hitParticles().sparkSlots(),
                   [&moves = battle->moves()](game::battle::MoveRef move) {
                     return static_cast<std::uint16_t>(
                         moves.find(moves.at(move).id).value_or(move));
                   });
  }
  if (s.referee.running() && screen.active() && s.ticks % FrameTicks == 0) {
    ++s.frames;
    for (const CoopBattlePeer& peer : s.peers) {
      sendBattle(peer.bridge, frameOf(s, play, peer.id));
    }
  }
  if (s.referee.running() && !screen.active()) {
    endBattle(s, play);
  }
  screen.options().setCoopShared(s.referee.running() &&
                                 std::ranges::any_of(s.referee.guests(), [&](coop::PlayerId guest) {
                                   return s.referee.roleOf(guest) != coop::BattleRole::Helper ||
                                          coopPlayerHere(play.scene().field(), s.here, guest);
                                 }));
}

void HostBattles::reset() {
  HostBattleState& s = state_;
  s.referee = {};
  s.cues.reset();
  s.frames = 0;
  s.duel.reset();
  s.duelEnded.reset();
  s.apart = {};
  s.apartFights = {};
}

void sendTo(HostBattleState& s, coop::PlayerId to, coop::Message message) {
  if (const auto peer = std::ranges::find(s.peers, to, &CoopBattlePeer::id);
      peer != s.peers.end()) {
    sendBattle(peer->bridge, std::move(message));
  }
}

void sendAll(HostBattleState& s, const coop::Message& message) {
  for (const CoopBattlePeer& peer : s.peers) {
    sendBattle(peer.bridge, message);
  }
}

void endBattle(HostBattleState& s, PlaySession& play) {
  s.cues.reset();
  BattleScreen& screen = play.battleScreen();
  const coop::PlayerId starter = s.referee.running()->starter;
  if (const std::optional<coop::PlayerId> rival = s.referee.running()->duelRival) {
    endDuel(s, play, starter, *rival);
    return;
  }
  const game::battle::Outcome outcome =
      screen.coop().takeCoopOutcome().value_or(game::battle::Outcome::Fled);
  std::vector<std::int16_t> leftMap;
  for (const std::int32_t npc : screen.coop().takeLeftMap()) {
    leftMap.push_back(static_cast<std::int16_t>(npc));
  }
  // Each guest whose partner fought gets its own share back: the starter's as the visitor, the
  // others' as allies.
  std::vector<std::pair<coop::PlayerId, coop::BattleSpoils>> spoils;
  const auto visitor = screen.coop().takeVisitorResult();
  if (visitor) {
    spoils.emplace_back(starter, spoilsOf(*visitor));
  }
  for (const game::battle::AllyResult& ally : screen.coop().takeAllyResults()) {
    if (ally.owner != coop::HostPlayerId) {
      spoils.emplace_back(ally.owner, spoilsOf(ally.result));
    }
  }
  const std::int32_t bits = visitor ? visitor->bits : 0;
  s.events->publish(CoopEnemiesRanHere{.enemies = std::exchange(s.runningEnemies, {})});
  for (coop::BattleReferee::Addressed& end :
       s.referee.end(coopOutcomeOf(outcome), std::move(leftMap), bits, spoils)) {
    core::logInfo("coop: battle {} ended for player {}", end.end.battle, end.to);
    sendTo(s, end.to, std::move(end.end));
  }
  play.scene().parts().battle.fighters.setBattlePartner(std::nullopt);
}

void HostBattles::guestLeft(coop::PlayerId guest, PlaySession* play) {
  HostBattleState& s = state_;
  s.referee.guestLeft(guest);
  if (play != nullptr) {
    play->battleScreen().coop().withdrawAlly(guest);
  }
}

void answer(HostBattleState& s, PlaySession& play, coop::PlayerId from,
            const coop::BattleAsk& ask) {
  if (refuses(s, play, from, ask)) {
    return;
  }
  std::vector<std::int32_t> npcs;
  for (const std::int16_t npc : ask.enemyNpcs) {
    npcs.push_back(npc);
  }
  if (!ask.fixedFight && !ask.predefined &&
      enemiesOnField(play.scene().field(), npcs, false).empty()) {
    core::logInfo("coop: player {}'s battle {} is refused: its enemies are gone from this map",
                  from, ask.ask);
    sendTo(s, from, coop::BattleRefused{.ask = ask.ask, .reason = coop::BattleRefusal::Busy});
    return;
  }
  startAsked(s, play, from, ask);
}

// The referee's verdict on a guest's ask: it waits, or it is refused (and the guest told).
bool refuses(HostBattleState& s, PlaySession& play, coop::PlayerId from,
             const coop::BattleAsk& ask) {
  const game::field::Field& field = play.scene().field();
  const std::string_view hostMap = field.transition().mapChangePending()
                                       ? std::string_view{}
                                       : std::string_view{field.terrain().mapId()};
  const bool apart = std::ranges::contains(s.apart.players, from);
  const bool elsewhere = s.engagements != nullptr && !hostMap.empty() && ask.mapId != hostMap;
  const coop::BattleAskVerdict verdict = s.referee.judge(
      ask, {.map = hostMap,
            .guestHere = coopPlayerHere(field, s.here, from),
            .battling = play.battleScreen().active(),
            .held = play.coopBattleBlocked(),
            .partnerDying =
                offersOf(s, play).partnersDying() || s.referee.partnerDying(std::array{from}),
            .roamsFree = s.engagements != nullptr,
            .enemiesTaken =
                (elsewhere ? *s.engagements : s.apartFights).taken(from, ask.mapId, ask.enemyNpcs),
            .apart = apart});
  if (verdict.refusal == coop::BattleRefusal::Apart && !ask.enemyNpcs.empty()) {
    s.apartFights.engage(from, ask.mapId, ask.enemyNpcs);
  }
  if (elsewhere && verdict.refusal == coop::BattleRefusal::NotHere && !ask.enemyNpcs.empty()) {
    s.engagements->engage(from, ask.mapId, ask.enemyNpcs);
  } else if (elsewhere && verdict.refusal == coop::BattleRefusal::Busy) {
    core::logInfo("coop: player {}'s battle {} on {}: another player fights those enemies", from,
                  ask.ask, ask.mapId);
  }
  if (verdict.waits) {
    if (s.referee.wait(from, ask, s.ticks)) {
      return true;
    }
    core::logInfo("coop: player {}'s battle {} is refused: this game stayed held{}", from, ask.ask,
                  verdict.waitRefusal == coop::BattleRefusal::PartnerDying
                      ? " while a partner is reborn"
                      : "");
    sendTo(s, from, coop::BattleRefused{.ask = ask.ask, .reason = verdict.waitRefusal});
    return true;
  }
  s.referee.forget(from);
  if (verdict.refusal) {
    core::logInfo("coop: player {}'s battle {} is refused: the world is busy or elsewhere", from,
                  ask.ask);
    sendTo(s, from, coop::BattleRefused{.ask = ask.ask, .reason = *verdict.refusal});
    return true;
  }
  return false;
}

// The host stands on the guest's map and is free: its own partner fights beside the guest's, and
// so does every other free guest's on this map.
void startAsked(HostBattleState& s, PlaySession& play, coop::PlayerId from,
                const coop::BattleAsk& ask) {
  std::vector<std::int32_t> npcs;
  for (const std::int16_t npc : ask.enemyNpcs) {
    npcs.push_back(npc);
  }
  const BattleOffers offers = offersOf(s, play);
  std::vector<BattleScreen::CoopAlly> allies;
  if (!std::ranges::contains(s.apart.players, coop::HostPlayerId)) {
    allies.push_back({.owner = coop::HostPlayerId, .visitor = std::nullopt});
  }
  std::ranges::move(offers.freeAllies(from), std::back_inserter(allies));
  BattleScreen& screen = play.battleScreen();
  offers.seat(screen, from, std::move(allies));
  if (auto started = play.startVisitorBattle(from, npcs, visitorOf(ask.fighter), ask.fixedFight,
                                             ask.predefined);
      !started) {
    core::logWarning("coop: player {}'s battle did not start: {}", from, started.error().message);
    sendTo(s, from, coop::BattleRefused{.ask = ask.ask, .reason = coop::BattleRefusal::Failed});
    return;
  }
  core::logInfo("coop: player {}'s partner fights{}", from,
                screen.coopView().fighterOf(coop::HostPlayerId) ? ", this player's beside it"
                                                                : "; this player helps");
  sendAll(s, beginOf(s, play, from, ask.ask));
}

void apply(HostBattleState& s, PlaySession& play, coop::PlayerId from,
           const coop::BattleAction& action) {
  if (!s.referee.allows(from, action)) {
    return;
  }
  BattleScreen& screen = play.battleScreen();
  if (s.duel && !duelAllows(screen, from, action.kind)) {
    return;
  }
  switch (action.kind) {
  case coop::BattleActionKind::Command:
    static_cast<void>(
        screen.coop().commandFromPlayer(from, static_cast<game::battle::Command>(action.value)));
    break;
  case coop::BattleActionKind::ThrowItem:
    static_cast<void>(screen.coop().throwLentItem(
        from, action.item,
        action.value > 0
            ? std::optional<game::battle::FighterId>{static_cast<game::battle::FighterId>(
                  action.value - 1)}
            : std::nullopt));
    break;
  case coop::BattleActionKind::Cheer:
    screen.coop().cheer(from);
    break;
  case coop::BattleActionKind::Order:
    static_cast<void>(screen.coop().orderFromPlayer(from, action.value));
    break;
  case coop::BattleActionKind::Stance:
    static_cast<void>(
        screen.coop().stanceFromPlayer(from, static_cast<game::battle::Stance>(action.value)));
    break;
  case coop::BattleActionKind::CloseEnd:
    if (screen.coopView().coopPhase() == coop::BattlePhase::End) {
      screen.coop().closeEnd();
    }
    break;
  }
}

coop::BattleBegin beginOf(HostBattleState& s, PlaySession& play, coop::PlayerId starter,
                          std::uint32_t ask) {
  const BattleScreen& screen = play.battleScreen();
  std::vector<std::int16_t> enemies;
  for (const std::int32_t npc : screen.enemyNpcs()) {
    enemies.push_back(static_cast<std::int16_t>(npc));
  }
  std::vector<std::string> species;
  std::vector<coop::PlayerId> allies;
  bool folder = false;
  if (const game::battle::Battle* battle = screen.battle()) {
    folder = battle->system() == game::battle::BattleSystemId::Folder;
    for (const auto& fighter : battle->state().fighters) {
      species.push_back(fighter.combatant.species);
    }
    for (const game::battle::AllyState& ally : battle->state().allies) {
      allies.push_back(ally.owner);
    }
  }
  s.frames = 0;
  s.runningEnemies = enemies;
  coop::BattleBegin begin =
      s.referee.begin(starter, ask, play.scene().field().terrain().mapId(), std::move(enemies),
                      std::move(species), screen.fixedFight(), std::move(allies), folder);
  if (const game::battle::Battle* battle = screen.battle()) {
    begin.moves = coopBattleMovesOf(*battle);
  }
  return begin;
}

coop::BattleFrame frameOf(HostBattleState& s, const PlaySession& play, coop::PlayerId to) {
  const BattleScreen& screen = play.battleScreen();
  // A helper shows the fighting partner's strip, bag, finisher and plate.
  const game::battle::Battle* battle = screen.battle();
  coop::BattleFrame frame =
      battle != nullptr
          ? coopBattleFrameOf(*battle,
                              screen.coopView().fighterOf(to).value_or(game::battle::PartnerId))
          : coop::BattleFrame{};
  frame.battle = s.referee.running()->battle;
  frame.frame = s.frames;
  frame.phase = screen.coopView().coopPhase();
  if (const auto& outcome = screen.coopView().coopOutcome();
      outcome && frame.phase != coop::BattlePhase::Fight) {
    frame.outcome = coopOutcomeOf(*outcome);
  }
  frame.throws = screen.coopView().coopThrows();
  s.cues.fill(frame);
  for (const HeldFigure& held : play.scene().parts().battle.fighters.heldFigures()) {
    if (frame.figures.size() >= coop::MaxBattleFigures) {
      break;
    }
    frame.figures.push_back(figureOf(held));
  }
  fitCoopCues(frame);
  return frame;
}

} // namespace dwe::app
