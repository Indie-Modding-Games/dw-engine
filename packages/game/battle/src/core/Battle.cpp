#include <BattleMessages.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <utility>
#include <vector>

#include "core/BattleCore.hpp"
#include "core/BattleNumbers.hpp"
#include "core/aftermath.hpp"
#include "core/battle_system.hpp"
#include "folder/BattleFormulas.hpp"
#include "folder/folder.hpp"
#include "mechanics/actions/actions.hpp"
#include "mechanics/animation/animation.hpp"
#include "mechanics/attacks/attacks.hpp"
#include "mechanics/decisions/decisions.hpp"
#include "mechanics/decisions/usability.hpp"
#include "mechanics/movement/StepBlocking.hpp"
#include "mechanics/movement/movement.hpp"
#include "mechanics/player/player.hpp"
#include "mechanics/status/status.hpp"
#include "mechanics/wild/WildEvolution.hpp"
#include "rules/BattleEnemyDifficulty.hpp"

namespace dwe::game::battle {

namespace {

// The longest real frame advance() takes into account: a longer one (a breakpoint, a window drag)
// runs as this.
constexpr double MaxFrameSeconds = 0.25;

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
    : core_{
          std::make_unique<BattleCore>(&rules, &moves, std::move(strategies), ruleset::Random{seed},
                                       core::FixedStep{1.0 / FramesPerSecond, MaxFrameSeconds})} {}

Battle::Battle(Battle&&) noexcept = default;
Battle& Battle::operator=(Battle&&) noexcept = default;
Battle::~Battle() = default;

bool Battle::finished() const {
  return core_->result.has_value();
}

const std::optional<BattleResult>& Battle::result() const {
  return core_->result;
}

const BattleState& Battle::state() const {
  return core_->state;
}

BattleSystemId BattleSurroundings::system() const {
  return core().system->id();
}

BattleContext contextOf(BattleCore& core, BattleEvents& events) {
  return {.rules = core.rules,
          .moves = core.moves,
          .state = &core.state,
          .strategies = &core.strategies,
          .random = &core.random,
          .events = &events,
          .condition = &core.setup.condition,
          .ground = core.ground,
          .flights = core.flights,
          .particles = &core.hitParticles,
          .originalRolls = core.originalRolls,
          .visuals = &core.statusVisuals,
          .system = core.system.get()};
}

BattleEvents& pendingEvents(BattleCore& core) {
  if (core.delivered) {
    core.events.clear();
    core.delivered = false;
  }
  return core.events;
}

const BattleEvents& Battle::step() {
  BattleCore& core = *core_;
  pendingEvents(core);
  core.delivered = true;
  if (core.result) {
    core.events.clear();
    return core.events;
  }
  BattleContext context = contextOf(core, core.events);
  if (core.state.matchClock && endMatch(core)) {
    return core.events;
  }
  if (!core.state.allies.empty() && endCoop(core)) {
    return core.events;
  }
  if (const std::optional<Outcome> outcome = wildBattleEnd(core.state, *core.rules)) {
    finishBattle(core, *outcome);
    return core.events;
  }
  if (!core.state.matchClock && endStalemate(core, context)) {
    return core.events;
  }
  tickWildEvolution(context);
  core.system->tickDecisions(context);
  tickFighterStates(context);
  tickThrownItem(context);
  // A cheer (co-op) adds half of a press, at least 1.
  const std::int32_t pressed = core.chargePressed ? core.rules->finisher.chargePerPress
                               : core.cheered ? std::max(core.rules->finisher.chargePerPress / 2, 1)
                                              : 0;
  tickFinisherCharge(core.state.finisher, core.rules->finisher, pressed, core.events);
  core.chargePressed = false;
  core.cheered = false;
  drainPendingDamage(context);
  tickHpBars(context);
  updateShownClips(context);
  tickRootMotion(context);
  returnToView(context);
  faceEffectTargets(context);
  // BTL_battleTickFrame: tickObjects, after the fighters: the sparks' draws of the frame.
  core.hitParticles.tick(particleRolls(), core.state.fighters);
  // The status visuals' world objects, with the bubbles' rolls.
  core.statusVisuals.tick(core.originalRolls ? core.random : core.statusVisuals.ownRolls(),
                          core.state.fighters);
  core.system->endFrame(context);
  tickFrameCounters(core.state);
  return core.events;
}

// std_main.c: STD_checkEndCondition. A side is down once its faint has played (anim 0x2B, done).
bool endMatch(BattleCore& core) {
  const Fighter& partner = core.state.partner();
  if (partner.pendingDamage != 0 || core.state.fighters.at(1).pendingDamage != 0) {
    return false;
  }
  const bool partnerDown = partner.fainted && partner.pose == Pose::Fainted;
  if (partnerDown) {
    if (core.state.livingEnemies() > 0) {
      finishBattle(core, Outcome::Defeat);
      return true;
    }
    if (!enemiesDown(core.state)) {
      return false;
    }
    finishBattle(core, Outcome::Defeat, true);
    return true;
  }
  if (enemiesDown(core.state)) {
    if (!partner.defeated()) {
      finishBattle(core, Outcome::Victory);
      return true;
    }
    return false;
  }
  MatchClock& clock = *core.state.matchClock;
  if (clock.seconds != 0 || partner.defeated() || core.state.livingEnemies() == 0) {
    return false;
  }
  // STD_DAMAGE: the HP each side lost since the match started; a duel compares the share of HP
  // each side has left.
  const Fighter& enemy = core.state.fighters.at(1);
  const bool duel = core.setup.versus && core.setup.versus->duel;
  const std::int64_t partnerDamage =
      duel ? static_cast<std::int64_t>(enemy.hp) * std::max(partner.stats.maxHp, 1)
           : clock.partnerStartHp - partner.hp;
  const std::int64_t enemyDamage =
      duel ? static_cast<std::int64_t>(partner.hp) * std::max(enemy.stats.maxHp, 1)
           : clock.enemyStartHp - enemy.hp;
  if (partnerDamage == enemyDamage) {
    finishBattle(core, Outcome::Defeat, true);
  } else {
    const bool won = partnerDamage < enemyDamage;
    finishBattle(core, won ? Outcome::Victory : Outcome::Defeat);
    // STD_tickBattleResultScreen: the winner waits in its stance, the loser falls.
    const FighterId loser = won ? FighterId{1} : PartnerId;
    faintAtTimeUp(core.state.fighters.at(loser), loser);
  }
  return true;
}

// An engine fix (docs/modules/game/battle.md): a battle without flee where no standing fighter
// can pay for a move would never end; after ending.stalemate_seconds of that, the side with the
// larger share of its HP left wins, the partners on a tie.
bool endStalemate(BattleCore& core, const BattleContext& context) {
  if (std::ranges::contains(core.state.commands.menu, Command::Flee)) {
    core.state.stalemateFrames = 0;
    return false;
  }
  std::vector<FighterId> partners;
  for (const FighterId id : core.state.partnersIn()) {
    if (!core.state.fighters[id].fainted && !core.state.fighters[id].defeated()) {
      partners.push_back(id);
    }
  }
  std::vector<FighterId> enemies;
  for (FighterId id = 1; id <= core.state.enemyCount(); ++id) {
    if (!core.state.fighters[id].fainted && !core.state.fighters[id].defeated()) {
      enemies.push_back(id);
    }
  }
  const auto acts = [&context](FighterId id) { return canAct(context, id); };
  if (partners.empty() || enemies.empty() || std::ranges::any_of(partners, acts) ||
      std::ranges::any_of(enemies, acts) || core.state.thrownItem || core.state.finisher.fighter) {
    core.state.stalemateFrames = 0;
    return false;
  }
  if (++core.state.stalemateFrames < core.rules->ending.stalemateSeconds * FramesPerSecond) {
    return false;
  }
  const bool won = hpPercentOf(core.state, partners) >= hpPercentOf(core.state, enemies);
  finishBattle(core, won ? Outcome::Victory : Outcome::Defeat);
  return true;
}

bool endCoop(BattleCore& core) {
  const EndingRules& ending = core.rules->ending;
  for (const FighterId id : core.state.partnersIn()) {
    Fighter& fighter = core.state.fighters[id];
    std::optional<std::int32_t>& flee = core.state.fleeFramesOf(id);
    AllyState* ally = core.state.allyOf(id);
    std::int32_t& countdown = ally != nullptr ? ally->deathFrames : core.state.deathFrames;
    if (flee && *flee >= ending.fleeFrames && !fighter.defeated()) {
      fighter.departure = Departure::Fled;
    } else if (fighter.fainted && fighter.pose == Pose::Fainted && !itemFlyingTo(core.state, id) &&
               ++countdown >= ending.reviveFrames) {
      fighter.departure = Departure::KnockedOut;
    } else {
      continue;
    }
    fighter.planned = true;
    fighter.target.reset();
    core.events.push_back({.kind = EventKind::PartnerLeft,
                           .fighter = id,
                           .other = std::nullopt,
                           .move = std::nullopt,
                           .amount = 0,
                           .status = StatusEffect::None,
                           .command = Command::None});
  }
  // A partner that ran off no longer counts for the enemies' scaling.
  scaleEnemies(core);
  const std::vector<FighterId> in = core.state.partnersIn();
  if (in.empty()) {
    const bool anyFled = std::ranges::any_of(core.state.fighters, [](const Fighter& fighter) {
      return fighter.departure == Departure::Fled;
    });
    finishBattle(core, anyFled ? Outcome::Fled : Outcome::Defeat);
    return true;
  }
  const bool standing = std::ranges::any_of(in, [&core](FighterId id) {
    const Fighter& fighter = core.state.fighters[id];
    return !fighter.fainted && !fighter.defeated();
  });
  if (standing && enemiesDown(core.state)) {
    // A partner still down when the team wins counts as knocked out (it did not get up).
    for (const FighterId id : in) {
      if (core.state.fighters[id].fainted) {
        core.state.fighters[id].departure = Departure::KnockedOut;
      }
    }
    finishBattle(core, Outcome::Victory);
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
  const int ticks = core_->clock.advance(seconds);
  for (int tick = 0; tick < ticks && !finished(); ++tick) {
    const BattleEvents& frame = step();
    onFrame(frame);
    all.insert(all.end(), frame.begin(), frame.end());
  }
  return all;
}

void finishBattle(BattleCore& core, Outcome outcome, bool draw) {
  // BTL_deinitializeCombat: BTL_removeStatusEffects for every fighter.
  core.statusVisuals.clear();
  // battle_main.c: BTL_handleVictorySequence ticks the battle frames (41 at least) before the end
  // box, so the partner's HP bar drains what damage is still on its way (measured: 300 pending at
  // the win, 727 HP to 427). The win checked that the partner outlives it.
  if (outcome == Outcome::Victory) {
    Fighter& partner = core.state.partner();
    partner.hp = std::max(partner.hp - partner.pendingDamage, 0);
    partner.pendingDamage = 0;
    for (const AllyState& ally : core.state.allies) {
      Fighter& fighter = core.state.fighters[ally.id];
      fighter.hp = std::max(fighter.hp - fighter.pendingDamage, 0);
      fighter.pendingDamage = 0;
    }
  }
  core.result =
      settleBattle(outcome, core.setup, core.state, *core.rules, *core.moves, core.random);
  for (const AllyState& ally : core.state.allies) {
    core.allyResults.push_back({.owner = ally.owner,
                                .result = settleAlly(outcome, core.setup, core.state, ally,
                                                     *core.rules, *core.moves, core.random)});
  }
  if (core.state.matchClock) {
    core.result->timeUp = core.state.matchClock->seconds == 0;
    core.result->draw = draw;
  }
  core.events.push_back({.kind = EventKind::BattleEnded,
                         .fighter = PartnerId,
                         .other = std::nullopt,
                         .move = std::nullopt,
                         .amount = 0,
                         .status = StatusEffect::None,
                         .command = Command::None});
}

} // namespace dwe::game::battle
