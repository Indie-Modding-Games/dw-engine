#include <BattleMessages.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <utility>
#include <vector>

#include "core/aftermath.hpp"
#include "core/battle_system.hpp"
#include "folder/BattleFormulas.hpp"
#include "folder/folder.hpp"
#include "mechanics/actions/actions.hpp"
#include "mechanics/animation/animation.hpp"
#include "mechanics/attacks/attacks.hpp"
#include "mechanics/decisions/decisions.hpp"
#include "mechanics/decisions/usability.hpp"
#include "mechanics/movement/movement.hpp"
#include "mechanics/player/player.hpp"
#include "mechanics/status/status.hpp"
#include "rules/BattleEnemyDifficulty.hpp"

namespace dwe::game::battle {

namespace {

// The longest real frame advance() takes into account: a longer one (a breakpoint, a window drag)
// runs as this.
constexpr double MaxFrameSeconds = 0.25;
constexpr std::int32_t Hundred = 100;

bool enemiesDown(const BattleState& state) {
  for (FighterId id = 1; id <= state.enemyCount(); ++id) {
    if (state.fighters[id].pose != Pose::Fainted) {
      return false;
    }
  }
  return true;
}

bool canAct(const BattleContext& context, FighterId id) {
  const Fighter& fighter = context.fighter(id);
  if (fighter.attack || fighter.queuedMove) {
    return true;
  }
  const bool free = !context.state->commanded(id) && context.state->scripted &&
                    context.rules->quirks.on(quirk::ScriptedEnemiesFreeMp);
  return std::ranges::any_of(fighter.moves, [&](const std::optional<MoveRef>& move) {
    if (!move || context.moves->at(*move).counter || context.moves->at(*move).finisher) {
      return false;
    }
    const std::int32_t cost = free ? 0
                              : context.state->commanded(id)
                                  ? context.system->commandedMpCost(context, id, *move)
                                  : context.moves->at(*move).mpCost;
    return fighter.mp >= cost;
  });
}

std::int64_t hpPercentOf(const BattleState& state, const std::vector<FighterId>& side) {
  std::int64_t hp = 0;
  std::int64_t maxHp = 0;
  for (const FighterId id : side) {
    hp += std::max(state.fighters[id].hp - state.fighters[id].pendingDamage, 0);
    maxHp += std::max(state.fighters[id].stats.maxHp, 1);
  }
  return maxHp == 0 ? 0 : hp * Hundred / maxHp;
}

// battle_setup.c: BTL_isBattleFinished, before anything else of the frame, for a battle that is no
// match and no co-op battle.
std::optional<Outcome> wildBattleEnd(BattleState& state, const BattleRules& rules) {
  if (state.matchClock || !state.allies.empty()) {
    return std::nullopt;
  }
  const Fighter& partner = state.partner();
  if (state.fleeFrames && *state.fleeFrames >= rules.ending.fleeFrames && !partner.defeated()) {
    return Outcome::Fled;
  }
  // The countdown waits while a thrown item is on its way (TAMER_ITEM.worldItem.type != 0xff).
  if (partner.fainted && partner.pose == Pose::Fainted && !state.thrownItem &&
      ++state.deathFrames >= rules.ending.reviveFrames) {
    return Outcome::Defeat;
  }
  // The win also needs the partner to outlive the damage still on its way: a lethal hit that lands
  // with the last enemy's fall drains the partner to 0 HP, it faints and the countdown follows.
  if (!partner.fainted && !partner.defeated() && enemiesDown(state)) {
    return Outcome::Victory;
  }
  return std::nullopt;
}

// command_menu.c: BTL_tickFinisherChargeup.
void tickFinisherCharge(FinisherState& finisher, const FinisherRules& rules, std::int32_t pressed,
                        BattleEvents& events) {
  if (!finisher.charging || pressed <= 0 || finisher.charge >= rules.chargeCap) {
    return;
  }
  finisher.charge = std::min(finisher.charge + pressed, rules.chargeCap);
  events.push_back({.kind = EventKind::FinisherCharged,
                    .fighter = finisher.fighter.value_or(PartnerId),
                    .other = std::nullopt,
                    .move = std::nullopt,
                    .amount = finisher.charge,
                    .status = StatusEffect::None,
                    .command = Command::None});
}

// The flee counters, the match clock and the frame move on at the frame's end.
void tickFrameCounters(BattleState& state) {
  if (state.fleeFrames) {
    ++*state.fleeFrames;
  }
  for (AllyState& ally : state.allies) {
    if (ally.fleeFrames) {
      ++*ally.fleeFrames;
    }
  }
  // std_main.c: STD_tickFighterCounter, an object of the frame's end: a second goes every 20
  // counted frames while neither side is down.
  if (MatchClock* clock = state.matchClock ? &*state.matchClock : nullptr) {
    ++clock->frames;
    const bool anyoneDown = std::ranges::any_of(state.fighters, &Fighter::fainted);
    if (!anyoneDown && clock->frames % FramesPerSecond == 0 && clock->seconds > 0) {
      --clock->seconds;
    }
  }
  ++state.frame;
}

} // namespace

Battle::Battle(const BattleRules& rules, const MoveCatalog& moves, BattleStrategies strategies,
               std::uint64_t seed)
    : rules_{&rules}, moves_{&moves}, strategies_{std::move(strategies)}, random_{seed},
      clock_{1.0 / FramesPerSecond, MaxFrameSeconds} {}

Battle::Battle(Battle&&) noexcept = default;
Battle& Battle::operator=(Battle&&) noexcept = default;
Battle::~Battle() = default;

BattleSystemId Battle::system() const {
  return system_->id();
}

BattleContext Battle::contextOf(BattleEvents& events) {
  return {.rules = rules_,
          .moves = moves_,
          .state = &state_,
          .strategies = &strategies_,
          .random = &random_,
          .events = &events,
          .condition = &setup_.condition,
          .ground = ground_,
          .flights = flights_,
          .particles = &hitParticles_,
          .originalRolls = originalRolls_,
          .visuals = &statusVisuals_,
          .system = system_.get()};
}

BattleEvents& Battle::pending() {
  if (delivered_) {
    events_.clear();
    delivered_ = false;
  }
  return events_;
}

const BattleEvents& Battle::step() {
  pending();
  delivered_ = true;
  if (result_) {
    events_.clear();
    return events_;
  }
  BattleContext context = contextOf(events_);
  if (state_.matchClock && endMatch()) {
    return events_;
  }
  if (!state_.allies.empty() && endCoop()) {
    return events_;
  }
  if (const std::optional<Outcome> outcome = wildBattleEnd(state_, *rules_)) {
    finish(*outcome);
    return events_;
  }
  if (!state_.matchClock && endStalemate(context)) {
    return events_;
  }
  system_->tickDecisions(context);
  tickFighterStates(context);
  tickThrownItem(context);
  // A cheer (co-op) adds half of a press, at least 1.
  const std::int32_t pressed = chargePressed_ ? rules_->finisher.chargePerPress
                               : cheered_     ? std::max(rules_->finisher.chargePerPress / 2, 1)
                                              : 0;
  tickFinisherCharge(state_.finisher, rules_->finisher, pressed, events_);
  chargePressed_ = false;
  cheered_ = false;
  drainPendingDamage(context);
  tickHpBars(context);
  updateShownClips(context);
  tickRootMotion(context);
  faceEffectTargets(context);
  // BTL_battleTickFrame: tickObjects, after the fighters: the sparks' draws of the frame.
  hitParticles_.tick(particleRolls(), state_.fighters);
  // The status visuals' world objects, with the bubbles' rolls.
  statusVisuals_.tick(originalRolls_ ? random_ : statusVisuals_.ownRolls(), state_.fighters);
  system_->endFrame(context);
  tickFrameCounters(state_);
  return events_;
}

// std_main.c: STD_checkEndCondition. A side is down once its faint has played (anim 0x2B, done).
bool Battle::endMatch() {
  const Fighter& partner = state_.partner();
  if (partner.pendingDamage != 0 || state_.fighters.at(1).pendingDamage != 0) {
    return false;
  }
  const bool partnerDown = partner.fainted && partner.pose == Pose::Fainted;
  if (partnerDown) {
    if (state_.livingEnemies() > 0) {
      finish(Outcome::Defeat);
      return true;
    }
    if (!enemiesDown(state_)) {
      return false;
    }
    finish(Outcome::Defeat, true);
    return true;
  }
  if (enemiesDown(state_)) {
    if (!partner.defeated()) {
      finish(Outcome::Victory);
      return true;
    }
    return false;
  }
  MatchClock& clock = *state_.matchClock;
  if (clock.seconds != 0 || partner.defeated() || state_.livingEnemies() == 0) {
    return false;
  }
  // STD_DAMAGE: the HP each side lost since the match started; a duel compares the share of HP
  // each side has left.
  const Fighter& enemy = state_.fighters.at(1);
  const bool duel = setup_.versus && setup_.versus->duel;
  const std::int64_t partnerDamage =
      duel ? static_cast<std::int64_t>(enemy.hp) * std::max(partner.stats.maxHp, 1)
           : clock.partnerStartHp - partner.hp;
  const std::int64_t enemyDamage =
      duel ? static_cast<std::int64_t>(partner.hp) * std::max(enemy.stats.maxHp, 1)
           : clock.enemyStartHp - enemy.hp;
  if (partnerDamage == enemyDamage) {
    finish(Outcome::Defeat, true);
  } else {
    const bool won = partnerDamage < enemyDamage;
    finish(won ? Outcome::Victory : Outcome::Defeat);
    // STD_tickBattleResultScreen: the winner waits in its stance, the loser falls.
    const FighterId loser = won ? FighterId{1} : PartnerId;
    faintAtTimeUp(state_.fighters.at(loser), loser);
  }
  return true;
}

// An engine fix (apps/docs/modules/game/battle.md): a battle without flee where no standing fighter
// can pay for a move would never end; after ending.stalemate_seconds of that, the side with the
// larger share of its HP left wins, the partners on a tie.
bool Battle::endStalemate(const BattleContext& context) {
  if (std::ranges::contains(state_.commands.menu, Command::Flee)) {
    state_.stalemateFrames = 0;
    return false;
  }
  std::vector<FighterId> partners;
  for (const FighterId id : state_.partnersIn()) {
    if (!state_.fighters[id].fainted && !state_.fighters[id].defeated()) {
      partners.push_back(id);
    }
  }
  std::vector<FighterId> enemies;
  for (FighterId id = 1; id <= state_.enemyCount(); ++id) {
    if (!state_.fighters[id].fainted && !state_.fighters[id].defeated()) {
      enemies.push_back(id);
    }
  }
  const auto acts = [&context](FighterId id) { return canAct(context, id); };
  if (partners.empty() || enemies.empty() || std::ranges::any_of(partners, acts) ||
      std::ranges::any_of(enemies, acts) || state_.thrownItem || state_.finisher.fighter) {
    state_.stalemateFrames = 0;
    return false;
  }
  if (++state_.stalemateFrames < rules_->ending.stalemateSeconds * FramesPerSecond) {
    return false;
  }
  const bool won = hpPercentOf(state_, partners) >= hpPercentOf(state_, enemies);
  finish(won ? Outcome::Victory : Outcome::Defeat);
  return true;
}

bool Battle::endCoop() {
  const EndingRules& ending = rules_->ending;
  for (const FighterId id : state_.partnersIn()) {
    Fighter& fighter = state_.fighters[id];
    std::optional<std::int32_t>& flee = state_.fleeFramesOf(id);
    AllyState* ally = state_.allyOf(id);
    std::int32_t& countdown = ally != nullptr ? ally->deathFrames : state_.deathFrames;
    if (flee && *flee >= ending.fleeFrames && !fighter.defeated()) {
      fighter.departure = Departure::Fled;
    } else if (fighter.fainted && fighter.pose == Pose::Fainted && !itemFlyingTo(state_, id) &&
               ++countdown >= ending.reviveFrames) {
      fighter.departure = Departure::KnockedOut;
    } else {
      continue;
    }
    fighter.planned = true;
    fighter.target.reset();
    events_.push_back({.kind = EventKind::PartnerLeft,
                       .fighter = id,
                       .other = std::nullopt,
                       .move = std::nullopt,
                       .amount = 0,
                       .status = StatusEffect::None,
                       .command = Command::None});
  }
  // A partner that ran off no longer counts for the enemies' scaling.
  scaleEnemies();
  const std::vector<FighterId> in = state_.partnersIn();
  if (in.empty()) {
    const bool anyFled = std::ranges::any_of(state_.fighters, [](const Fighter& fighter) {
      return fighter.departure == Departure::Fled;
    });
    finish(anyFled ? Outcome::Fled : Outcome::Defeat);
    return true;
  }
  const bool standing = std::ranges::any_of(in, [this](FighterId id) {
    const Fighter& fighter = state_.fighters[id];
    return !fighter.fainted && !fighter.defeated();
  });
  if (standing && enemiesDown(state_)) {
    // A partner still down when the team wins counts as knocked out (it did not get up).
    for (const FighterId id : in) {
      if (state_.fighters[id].fainted) {
        state_.fighters[id].departure = Departure::KnockedOut;
      }
    }
    finish(Outcome::Victory);
    return true;
  }
  return false;
}

BattleEvents Battle::advance(double seconds) {
  return advance(seconds, [](const BattleEvents& /*frame*/) {});
}

BattleEvents Battle::advance(double seconds,
                             const std::function<void(const BattleEvents&)>& onFrame) {
  BattleEvents all;
  const int ticks = clock_.advance(seconds);
  for (int tick = 0; tick < ticks && !finished(); ++tick) {
    const BattleEvents& frame = step();
    onFrame(frame);
    all.insert(all.end(), frame.begin(), frame.end());
  }
  return all;
}

void Battle::finish(Outcome outcome, bool draw) {
  // BTL_deinitializeCombat: BTL_removeStatusEffects for every fighter.
  statusVisuals_.clear();
  // battle_main.c: BTL_handleVictorySequence ticks the battle frames (41 at least) before the end
  // box, so the partner's HP bar drains what damage is still on its way (measured: 300 pending at
  // the win, 727 HP to 427). The win checked that the partner outlives it.
  if (outcome == Outcome::Victory) {
    Fighter& partner = state_.partner();
    partner.hp = std::max(partner.hp - partner.pendingDamage, 0);
    partner.pendingDamage = 0;
    for (const AllyState& ally : state_.allies) {
      Fighter& fighter = state_.fighters[ally.id];
      fighter.hp = std::max(fighter.hp - fighter.pendingDamage, 0);
      fighter.pendingDamage = 0;
    }
  }
  result_ = settleBattle(outcome, setup_, state_, *rules_, *moves_, random_);
  for (const AllyState& ally : state_.allies) {
    allyResults_.push_back(
        {.owner = ally.owner,
         .result = settleAlly(outcome, setup_, state_, ally, *rules_, *moves_, random_)});
  }
  if (state_.matchClock) {
    result_->timeUp = state_.matchClock->seconds == 0;
    result_->draw = draw;
  }
  events_.push_back({.kind = EventKind::BattleEnded,
                     .fighter = PartnerId,
                     .other = std::nullopt,
                     .move = std::nullopt,
                     .amount = 0,
                     .status = StatusEffect::None,
                     .command = Command::None});
}

} // namespace dwe::game::battle
