#include "CoopSharedBattle.hpp"

#include <doctest/doctest.h>

#include <algorithm>
#include <format>
#include <string>
#include <utility>
#include <variant>

#include "coop/battle_view/CoopBattleView.hpp"
#include "coop/battles/BattleSpoils.hpp"
#include "packages/game/battle/tests/fixture.hpp"

namespace dwe::app::test {

namespace {

namespace battle = game::battle;
namespace coop = game::coop;

// An attack's event as much as a cue carries of it (CoopCueFollower::follow).
std::optional<std::string> attackOf(const battle::BattleEvent& event) {
  const auto number = [](const auto& value) {
    return value ? std::to_string(*value) : std::string{"-"};
  };
  switch (event.kind) {
  case battle::EventKind::AttackStarted:
    return std::format("started {}>{} {}", event.fighter, number(event.other), number(event.move));
  case battle::EventKind::AttackLanded:
    return std::format("landed {}>{}", event.fighter, number(event.other));
  // A cue tells a fighter struck, whether the attack hit it or it blocked it.
  case battle::EventKind::AttackHit:
  case battle::EventKind::AttackBlocked:
    return std::format("struck {}", event.fighter);
  default:
    return std::nullopt;
  }
}

// One battle frame's attacks, in a fixed order: a frame's cues come fighter by fighter.
void seeAttacks(SharedBattleView& view, std::int64_t frame, const battle::BattleEvents& events) {
  std::vector<std::string> attacks;
  for (const battle::BattleEvent& event : events) {
    if (auto attack = attackOf(event)) {
      attacks.push_back(std::format("{}: {}", frame, *attack));
    }
  }
  std::ranges::sort(attacks);
  view.attacks.insert(view.attacks.end(), attacks.begin(), attacks.end());
}

void hash(SharedBattleView& view, std::int64_t value) {
  constexpr std::uint64_t Prime = 1'099'511'628'211ULL;
  view.digest = (view.digest ^ static_cast<std::uint64_t>(value)) * Prime;
}

// One frame's fighters: their HP, MP and whether each is down (1) or not (0).
void see(SharedBattleView& view, const std::vector<std::int32_t>& hp,
         const std::vector<std::int32_t>& mp, const std::vector<std::int32_t>& down) {
  view.hp.emplace_back(hp.begin(), hp.end());
  for (std::size_t fighter = 0; fighter < hp.size(); ++fighter) {
    hash(view, hp[fighter]);
    hash(view, mp[fighter]);
    hash(view, down[fighter]);
  }
}

void hostSees(CoopSharedBattle& shared, const battle::BattleEvents& events) {
  seeAttacks(shared.host, shared.battle.state().frame, events);
  std::vector<std::int32_t> hp;
  std::vector<std::int32_t> mp;
  std::vector<std::int32_t> down;
  for (const battle::Fighter& fighter : shared.battle.state().fighters) {
    hp.push_back(fighter.hp);
    mp.push_back(fighter.mp);
    down.push_back(fighter.hp <= 0 ? 1 : 0);
  }
  see(shared.host, hp, mp, down);
}

void guestSees(CoopSharedBattle& shared, const coop::BattleFrame& frame) {
  shared.mirror.receive(frame);
  for (const CoopCueFollower::Step& step :
       shared.follower.follow(frame, shared.battle.moves().size())) {
    seeAttacks(shared.guest, step.tick, step.events);
  }
  std::vector<std::int32_t> hp;
  std::vector<std::int32_t> mp;
  std::vector<std::int32_t> down;
  for (const coop::BattleFighterState& fighter : frame.fighters) {
    hp.push_back(fighter.hp);
    mp.push_back(fighter.mp);
    down.push_back(fighter.hp <= 0 ? 1 : 0);
  }
  see(shared.guest, hp, mp, down);
}

// What the guest's bridge brought of the host's battle.
void guestReceives(CoopSharedBattle& shared) {
  SessionsGuestSide& side = shared.room->guest();
  while (side.bridge) {
    auto message = side.bridge->receiveBattle();
    if (!message) {
      return;
    }
    if (const auto* begin = std::get_if<coop::BattleBegin>(&*message)) {
      shared.mirror.receive(*begin);
    } else if (const auto* frame = std::get_if<coop::BattleFrame>(&*message)) {
      guestSees(shared, *frame);
    } else if (const auto* end = std::get_if<coop::BattleEnd>(&*message)) {
      shared.mirror.receive(*end);
    }
  }
}

// What the host's bridge brought from the guest: its offer and its partner's commands.
void hostReceives(CoopSharedBattle& shared) {
  CoopHostSide& side = shared.room->host();
  const coop::PlayerId from = shared.mirror.self();
  while (side.bridge) {
    auto message = side.bridge->receiveBattle();
    if (!message) {
      return;
    }
    if (const auto* offer = std::get_if<coop::BattleOffer>(&*message)) {
      shared.referee.receive(from, *offer);
    } else if (const auto* action = std::get_if<coop::BattleAction>(&*message);
               action != nullptr && shared.referee.allows(from, *action) &&
               action->kind == coop::BattleActionKind::Command) {
      const auto commanded =
          shared.battle.command(static_cast<battle::Command>(action->value), shared.ally);
      CHECK_MESSAGE(commanded.has_value(), (commanded ? std::string{} : commanded.error().message));
      shared.commands += commanded ? 1 : 0;
    }
  }
}

void hostSends(CoopSharedBattle& shared, coop::Message message) {
  if (CoopHostSide& side = shared.room->host(); side.bridge) {
    CHECK(side.bridge->sendBattle(std::move(message)));
  }
}

void hostFrame(CoopSharedBattle& shared) {
  const battle::Battle& running = shared.battle;
  shared.recorder.observe(running.state(), running.hitParticles().sparkSlots(),
                          [&moves = running.moves()](battle::MoveRef move) {
                            return static_cast<std::uint16_t>(
                                moves.find(moves.at(move).id).value_or(move));
                          });
  coop::BattleFrame frame = coopBattleFrameOf(running, shared.ally);
  frame.battle = shared.referee.running().value_or(coop::BattleReferee::Running{}).battle;
  frame.frame = ++shared.frames;
  frame.phase = running.finished() ? coop::BattlePhase::End : coop::BattlePhase::Fight;
  if (const auto& result = running.result()) {
    frame.outcome = coopOutcomeOf(result->outcome);
  }
  shared.recorder.fill(frame);
  fitCoopCues(frame);
  hostSends(shared, coop::Message{std::move(frame)});
}

} // namespace

game::coop::BattleFighterProfile offeredPartnerOf(WindowlessGame& game) {
  const game::partner::PartnerState& partner = game.session().partner().state();
  game::coop::BattleFighterProfile fighter{.species = partner.species,
                                           .stats = {},
                                           .hp = partner.stats.currentHp,
                                           .mp = partner.stats.currentMp,
                                           .chargeMode = 1,
                                           .equipped = {-1, -1, -1, -1},
                                           .discipline = 50,
                                           .tiredness = 0,
                                           .sick = false,
                                           .injured = false,
                                           .knownMoves = {},
                                           .startStance = 0};
  std::ranges::copy(partner.stats.base.values, fighter.stats.begin());
  return fighter;
}

game::battle::Battle allyBattleOf(const game::coop::BattleFighterProfile& fighter,
                                  game::coop::PlayerId owner) {
  using namespace battle_test;
  const std::vector<std::string> moves{"punch"};
  BattleSetup setup = duel(evenStats(400, 300), evenStats(900, 120), moves);
  setup.allies.push_back(
      {.partner = fighterWith(fighter.species, evenStats(400, 300), moves, {.x = 300, .z = 0}),
       .condition = {.discipline = fighter.discipline,
                     .tiredness = 0,
                     .sick = false,
                     .injured = false,
                     .knownMoves = {}},
       .tamer = {.x = 300, .z = -800},
       .owner = owner});
  return startBattle(std::move(setup), 9);
}

CoopSharedBattle::CoopSharedBattle(CoopSessions& room, game::battle::Battle battle)
    : room{&room}, battle{std::move(battle)}, mirror{room.guest().id()} {
  REQUIRE_FALSE(this->battle.state().allies.empty());
  ally = this->battle.state().allies.front().id;
  referee.guestJoined(mirror.self());
}

void CoopSharedBattle::offer(const game::coop::BattleFighterProfile& fighter) {
  const auto offered = mirror.offer(true, fighter);
  if (!offered) {
    FAIL("the guest's mirror made no offer");
    return;
  }
  REQUIRE(room->guest().bridge->sendBattle(game::coop::Message{*offered}));
  room->run(3);
  hostReceives(*this);
  REQUIRE(referee.offered(mirror.self()).has_value());
}

void CoopSharedBattle::begin(std::string mapId) {
  std::vector<std::string> species;
  for (const game::battle::Fighter& fighter : battle.state().fighters) {
    species.push_back(fighter.combatant.species);
  }
  game::coop::BattleBegin begun = referee.begin(game::coop::HostPlayerId, 0, std::move(mapId), {5},
                                                std::move(species), false, {mirror.self()});
  begun.moves = coopBattleMovesOf(battle);
  hostSends(*this, game::coop::Message{std::move(begun)});
  room->run(3);
  guestReceives(*this);
  REQUIRE(mirror.takeBegan().has_value());
  REQUIRE(mirror.role() == game::coop::BattleRole::Ally);
}

void CoopSharedBattle::play(int count) {
  for (int frame = 0; frame < count && !battle.finished(); ++frame) {
    hostReceives(*this);
    hostSees(*this, battle.step());
    hostFrame(*this);
    room->run(1);
    guestReceives(*this);
  }
}

void CoopSharedBattle::guestCommands(game::battle::Command command) const {
  const auto action =
      mirror.action(game::coop::BattleActionKind::Command, static_cast<std::int32_t>(command));
  if (!action) {
    FAIL("the guest's mirror allows no command now");
    return;
  }
  REQUIRE(room->guest().bridge->sendBattle(game::coop::Message{*action}));
}

void CoopSharedBattle::finish(std::int64_t limit) {
  while (!battle.finished() && battle.state().frame < limit) {
    play(1);
  }
  const auto& result = battle.result();
  if (!result) {
    FAIL("the host's battle did not end");
    return;
  }
  const game::coop::BattleOutcome outcome = coopOutcomeOf(result->outcome);
  host.outcome = outcome;
  hash(host, static_cast<std::int64_t>(outcome));
  std::vector<std::pair<game::coop::PlayerId, game::coop::BattleSpoils>> spoils;
  for (const game::battle::AllyResult& fought : battle.allyResults()) {
    spoils.emplace_back(fought.owner, spoilsOf(fought.result));
  }
  for (game::coop::BattleReferee::Addressed& end : referee.end(outcome, {}, result->bits, spoils)) {
    hostSends(*this, game::coop::Message{std::move(end.end)});
  }
  room->run(3);
  guestReceives(*this);
  if (const auto ended = mirror.takeEnded()) {
    guest.outcome = ended->outcome;
    hash(guest, static_cast<std::int64_t>(ended->outcome));
  }
}

void CoopSharedBattle::guestDropped() {
  referee.guestLeft(mirror.self());
  withdrawCoopAlly(battle, ally);
  const auto dropped = mirror.hostLeft();
  CHECK(dropped.battle);
}

} // namespace dwe::app::test
