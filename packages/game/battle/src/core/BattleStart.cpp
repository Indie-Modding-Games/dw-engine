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
#include "core/TechniqueCommands.hpp"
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

constexpr std::int32_t Hundred = 100;
// battle_setup.c: BTL_initializeCombat: BATTLE_FRAME_COUNT starts at 1.
constexpr std::int64_t FirstFrame = 1;

// Which side a fighter is made for: the partner's slots are fixed, an enemy's are not.
enum class Side : std::uint8_t { Partner, Enemy };

// Resolves the equipped moves. The partner's first three are techniques and its fourth a finisher;
// an enemy's NPC record may equip any of its species' moves in any slot (btl.c: loadBattleData
// loads each one), and a finisher there starts as a finisher wherever it sits.
core::Result<std::array<std::optional<MoveRef>, EquippedSlots>>
resolveMoves(const Combatant& combatant, const MoveCatalog& moves, Side side) {
  std::array<std::optional<MoveRef>, EquippedSlots> resolved{};
  for (std::size_t slot = 0; slot < EquippedSlots; ++slot) {
    const std::optional<std::string>& id = combatant.moves.at(slot);
    if (!id) {
      continue;
    }
    const auto variant = combatant.moveVariants.find(*id);
    const std::optional<MoveRef> ref =
        variant != combatant.moveVariants.end() ? std::optional{variant->second} : moves.find(*id);
    if (!ref) {
      return core::fail(messages::formatMessage(messages::UnknownMove, *id));
    }
    const bool finisher = moves.at(*ref).finisher;
    if (side == Side::Enemy) {
      resolved.at(slot) = ref;
      continue;
    }
    if (slot == FinisherSlot && !finisher) {
      return core::fail(messages::formatMessage(messages::NotFinisherSlot, combatant.species, *id));
    }
    if (slot != FinisherSlot && finisher) {
      return core::fail(
          messages::formatMessage(messages::FinisherInTechniqueSlot, combatant.species, *id));
    }
    resolved.at(slot) = ref;
  }
  return resolved;
}

// battle_setup.c: BTL_initializeCombat: how many support moves a fighter may use, by its brain.
std::int32_t buffUses(const BuffUseRules& rules, std::int32_t brain) {
  std::int32_t uses = (brain / rules.perBrain) + rules.base;
  for (const BuffUseTier& tier : rules.tiers) {
    if (brain >= tier.brain) {
      uses = tier.uses;
    }
  }
  return uses;
}

core::Result<Fighter> makeFighter(const Combatant& combatant, const BattleRules& rules,
                                  const MoveCatalog& moves, Side side) {
  if (combatant.stats.maxHp < 1) {
    return core::fail(messages::formatMessage(messages::NoMaxHp, combatant.species));
  }
  auto resolved = resolveMoves(combatant, moves, side);
  if (!resolved) {
    return std::unexpected{resolved.error()};
  }
  const CombatStats& stats = combatant.stats;
  Fighter fighter;
  fighter.combatant = combatant;
  fighter.moves = *resolved;
  fighter.stats = {.maxHp = stats.maxHp,
                   .maxMp = stats.maxMp,
                   .offense = stats.offense,
                   .defense = stats.defense,
                   .speed = stats.speed,
                   .brain = stats.brain};
  fighter.startStats = stats;
  fighter.hp = std::min(combatant.hp, stats.maxHp);
  fighter.mp = std::min(combatant.mp, stats.maxMp);
  fighter.position = combatant.position;
  fighter.facing = {.x = 0, .z = FacingScale};
  fighter.chargeMode = combatant.chargeMode;
  fighter.speedReserve = rules.speedReserve.start;
  fighter.buffsLeft = buffUses(rules.moves.buffUses, stats.brain);
  fighter.buffPriority =
      (stats.brain / rules.partnerAi.buffPriorityBrainDivisor) + rules.partnerAi.buffPriorityBase;
  fighter.finisherGoal = rules.finisher.goalBase - stats.speed;
  return fighter;
}

// The hard difficulty's enemy (enemy_difficulty.hpp), with the same share of its HP.
Combatant withDifficulty(const Combatant& combatant, const BattleRules& rules, bool fixed) {
  Combatant scaled = combatant;
  scaled.stats = difficultyStats(rules.enemyDifficulty, combatant.stats, fixed);
  if (scaled.stats.maxHp != combatant.stats.maxHp) {
    scaled.hp = combatant.hp >= combatant.stats.maxHp
                    ? scaled.stats.maxHp
                    : std::max<std::int32_t>(
                          1, static_cast<std::int32_t>(static_cast<std::int64_t>(combatant.hp) *
                                                       scaled.stats.maxHp / combatant.stats.maxHp));
  }
  return scaled;
}

// battle_setup.c: BTL_initializeCombat: a sick or injured partner fights with less of each stat but
// its HP and MP.
void applySicknessPenalty(Fighter& partner, const BattleRules& rules) {
  const std::int32_t percent = rules.condition.statPenaltyPercent;
  for (std::int32_t* stat : {&partner.stats.offense, &partner.stats.defense, &partner.stats.speed,
                             &partner.stats.brain}) {
    *stat -= *stat * percent / Hundred;
  }
}

Command commandOf(MenuEntry entry) {
  switch (entry) {
  case MenuEntry::Finisher:
    return Command::Finisher;
  case MenuEntry::Flee:
    return Command::Flee;
  case MenuEntry::YourCall:
    return Command::YourCall;
  case MenuEntry::Attack:
    return Command::Attack;
  case MenuEntry::Moderate:
    return Command::Moderate;
  case MenuEntry::Distance:
    return Command::Distance;
  case MenuEntry::Defend:
    return Command::Defend;
  case MenuEntry::Change:
    return Command::Change;
  case MenuEntry::Techniques:
    break;
  }
  return Command::None;
}

// battle_setup.c: BTL_initializeCombat: the menu by the partner's brain before any penalty. A
// versus side's comes from the versus menus (vs_combat.c: VS__combatInit), without flee or change.
std::vector<Command> buildMenu(const BattleRules& rules, const Fighter& partner, bool scripted,
                               bool versus) {
  const std::vector<MenuTier>& tiers =
      versus && !rules.versusMenus.empty() ? rules.versusMenus : rules.menus;
  const MenuTier* tier = &tiers.front();
  for (const MenuTier& candidate : tiers) {
    if (partner.startStats.brain >= candidate.brain) {
      tier = &candidate;
    }
  }
  std::vector<MenuEntry> entries = tier->entries;
  const bool hasTechniques = std::ranges::find(entries, MenuEntry::Techniques) != entries.end();
  if (hasTechniques) {
    for (const MenuEntry missing : {MenuEntry::Moderate, MenuEntry::Attack}) {
      if (std::ranges::find(entries, missing) == entries.end()) {
        entries.insert(std::ranges::find(entries, MenuEntry::Techniques), missing);
      }
    }
  }
  std::vector<Command> menu;
  for (const MenuEntry entry : entries) {
    if (entry == MenuEntry::Techniques) {
      const auto techniques = techniqueCommands(partner.moves);
      menu.insert(menu.end(), techniques.begin(), techniques.end());
    } else if (versus && (entry == MenuEntry::Flee || entry == MenuEntry::Change)) {
      continue;
    } else if (entry != MenuEntry::Flee || !scripted) {
      menu.push_back(commandOf(entry));
    }
  }
  return menu;
}

Point centerOf(const std::vector<Fighter>& fighters) {
  std::int64_t x = 0;
  std::int64_t z = 0;
  for (const Fighter& fighter : fighters) {
    x += fighter.position.x;
    z += fighter.position.z;
  }
  const auto count = static_cast<std::int64_t>(fighters.size());
  return {.x = static_cast<std::int32_t>(x / count), .z = static_cast<std::int32_t>(z / count)};
}

// battle_setup.c: BTL_initializeCombat: the shape a setup must have.
core::Result<void> checkSetup(const BattleSetup& setup, const BattleRules& rules) {
  const auto enemies = static_cast<std::int32_t>(setup.enemies.size());
  if (enemies < 1 || enemies > rules.limits.maxEnemies) {
    return core::fail(
        messages::formatMessage(messages::NoEnemies, rules.limits.maxEnemies, enemies));
  }
  const bool versus = setup.versus.has_value();
  if ((versus || setup.kind == BattleKind::Versus) &&
      (!versus || setup.kind != BattleKind::Versus || enemies != 1 || !setup.timeLimit)) {
    return core::fail(std::string{messages::VersusShape});
  }
  if (setup.system != BattleSystemId::Folder) {
    return {};
  }
  if (versus) {
    return core::fail(std::string{messages::FolderVersus});
  }
  if (!rules.folder) {
    return core::fail(std::string{messages::NoFolderRules});
  }
  return {};
}

core::Result<void> addFighters(BattleState& state, const BattleSetup& setup,
                               const BattleRules& rules, const MoveCatalog& moves) {
  const bool versus = setup.versus.has_value();
  auto partner = makeFighter(setup.partner, rules, moves, Side::Partner);
  if (!partner) {
    return std::unexpected{partner.error()};
  }
  state.fighters.push_back(std::move(*partner));
  for (const Combatant& combatant : setup.enemies) {
    // vs_combat.c: VS_loadFighterEntities: a versus rival equips as a partner does.
    auto enemy = makeFighter(versus ? combatant : withDifficulty(combatant, rules, setup.scripted),
                             rules, moves, versus ? Side::Partner : Side::Enemy);
    if (!enemy) {
      return std::unexpected{enemy.error()};
    }
    enemy->startStats = combatant.stats;
    state.fighters.push_back(std::move(*enemy));
  }
  state.enemies = setup.enemies.size();
  return {};
}

// apps/docs/architecture/coop-combat.md §4.1: the other players' partners, after the enemies.
core::Result<void> addAllies(BattleState& state, const BattleSetup& setup, const BattleRules& rules,
                             const MoveCatalog& moves) {
  if (!setup.allies.empty() && (setup.versus || setup.timeLimit)) {
    return core::fail(std::string{messages::VersusShape});
  }
  for (const AllySetup& ally : setup.allies) {
    auto fighter = makeFighter(ally.partner, rules, moves, Side::Partner);
    if (!fighter) {
      return std::unexpected{fighter.error()};
    }
    if (ally.condition.sick || ally.condition.injured) {
      applySicknessPenalty(*fighter, rules);
    }
    AllyState allyState{.id = state.fighters.size(),
                        .owner = ally.owner,
                        .commands = {},
                        .condition = ally.condition,
                        .counters = {},
                        .tamer = ally.tamer,
                        .thrownItem = std::nullopt,
                        .fleeFrames = std::nullopt,
                        .deathFrames = 0,
                        .released = false};
    allyState.commands.menu = buildMenu(rules, *fighter, setup.scripted, false);
    allyState.commands.savedChargeMode = fighter->chargeMode;
    state.fighters.push_back(std::move(*fighter));
    state.allies.push_back(std::move(allyState));
  }
  return {};
}

// Every HP bar starts shown; the bone counts of the fighters, for the hit sparks.
std::vector<std::int32_t> startHpBars(BattleState& state, const BattleRules& rules) {
  std::vector<std::int32_t> nodeCounts;
  for (Fighter& each : state.fighters) {
    each.hpBarFrames = rules.hud.enemyHpBarFrames;
    nodeCounts.push_back(each.combatant.boneCount);
  }
  return nodeCounts;
}

void startCommands(BattleState& state, const BattleSetup& setup, const BattleRules& rules) {
  Fighter& fighter = state.partner();
  if (setup.condition.sick || setup.condition.injured) {
    applySicknessPenalty(fighter, rules);
  }
  const bool versus = setup.versus.has_value();
  const bool versusMenus = versus && !setup.versus->duel;
  state.commands.menu = buildMenu(rules, fighter, setup.scripted, versusMenus);
  state.commands.savedChargeMode = fighter.chargeMode;
  if (versus) {
    const Fighter& rival = state.fighters.at(RivalId);
    state.rival = VersusRival{.commands = {}, .discipline = setup.versus->rivalDiscipline};
    state.rival->commands.menu = buildMenu(rules, rival, setup.scripted, versusMenus);
    state.rival->commands.savedChargeMode = rival.chargeMode;
  }
}

void startClock(BattleState& state, const BattleSetup& setup) {
  state.frame = FirstFrame;
  state.tamer = setup.tamer;
  state.scripted = setup.scripted;
  state.tamerless = setup.tamerless;
  state.noItems = setup.noItems;
  state.weather = setup.weather;
  state.arenaCenter = centerOf(state.fighters);
  if (setup.timeLimit) {
    // std_main.c: STD_initializeCombat keeps each side's HP as the match starts (STD_STARTING_HP).
    state.matchClock = MatchClock{.seconds = *setup.timeLimit,
                                  .frames = 1,
                                  .partnerStartHp = state.partner().hp,
                                  .enemyStartHp = state.fighters.at(1).hp};
  }
}

FighterId nearestPartner(const BattleState& state, FighterId enemy) {
  FighterId nearest = PartnerId;
  const Point at = state.fighters[enemy].position;
  for (const AllyState& ally : state.allies) {
    if (distanceSquared(at, state.fighters[ally.id].position) <
        distanceSquared(at, state.fighters[nearest].position)) {
      nearest = ally.id;
    }
  }
  return nearest;
}

// apps/docs/architecture/coop-combat.md §4.2: the touched enemy goes for the starter's partner,
// the others for the partner nearest to them.
void faceOpponents(BattleState& state) {
  lookAt(state.partner(), state.fighters.at(1).position);
  for (FighterId id = 1; id <= state.enemyCount(); ++id) {
    lookAt(state.fighters[id], state.partner().position);
  }
  for (const AllyState& ally : state.allies) {
    lookAt(state.fighters[ally.id], state.fighters.at(1).position);
  }
  if (state.allies.empty()) {
    return;
  }
  state.fighters.at(1).target = PartnerId;
  for (FighterId id = 2; id <= state.enemyCount(); ++id) {
    state.fighters[id].target = nearestPartner(state, id);
  }
}

// A ruleset's wild evolution, only in a classic wild battle the session gave forms for.
void startWildEvolution(BattleState& state, const BattleSetup& setup, const BattleRules& rules) {
  if (setup.wildForms.empty() || !rules.extras.wildEvolution.on || setup.versus ||
      !setup.allies.empty() || setup.system != BattleSystemId::Classic || setup.timeLimit) {
    return;
  }
  WildEvolutionState wild;
  wild.forms = setup.wildForms;
  wild.forms.resize(setup.enemies.size());
  wild.rolled.assign(setup.enemies.size(), false);
  state.wildEvolution = std::move(wild);
}

} // namespace

core::Result<Fighter> enemyFighterOf(const Combatant& combatant, const BattleRules& rules,
                                     const MoveCatalog& moves, bool scripted) {
  return makeFighter(withDifficulty(combatant, rules, scripted), rules, moves, Side::Enemy);
}

core::Result<Battle> Battle::start(BattleSetup setup, const BattleRules& rules,
                                   const MoveCatalog& moves, BattleStrategies strategies,
                                   std::uint64_t seed) {
  if (auto checked = checkSetup(setup, rules); !checked) {
    return std::unexpected{checked.error()};
  }
  Battle battle{rules, moves, std::move(strategies), seed};
  battle.core_->system = makeBattleSystem(setup.system);
  BattleState& state = battle.core_->state;
  if (auto added = addFighters(state, setup, rules, moves); !added) {
    return std::unexpected{added.error()};
  }
  if (auto added = addAllies(state, setup, rules, moves); !added) {
    return std::unexpected{added.error()};
  }
  battle.core_->hitParticles.setNodeCounts(startHpBars(state, rules));
  startCommands(state, setup, rules);
  startClock(state, setup);
  faceOpponents(state);
  // btl.c: loadBattleData: everyone stands as the battle loads.
  startShownClips(state);
  startWildEvolution(state, setup, rules);
  battle.core_->setup = std::move(setup);
  scaleEnemies(*battle.core_);
  BattleContext context = contextOf(*battle.core_, pendingEvents(*battle.core_));
  battle.core_->system->start(context);
  if (battle.system() == BattleSystemId::Folder && !battle.core_->state.tamerless) {
    folderStartStance(context, battle.core_->setup.startStance, PartnerId);
    for (std::size_t index = 0; index < battle.core_->state.allies.size(); ++index) {
      folderStartStance(context, battle.core_->setup.allies[index].startStance,
                        battle.core_->state.allies[index].id);
    }
  }
  return battle;
}

void scaleEnemies(BattleCore& core) {
  std::size_t partners = 0;
  for (FighterId id = 0; id < core.state.fighters.size(); ++id) {
    if (core.state.isPlayerSide(id) && core.state.fighters[id].departure != Departure::Fled) {
      ++partners;
    }
  }
  const ScalingFactors next =
      coopScalingFactors(*core.rules, core.setup.coopScaling.level, partners,
                         core.setup.coopScaling.helpers, core.setup.scripted);
  if (next == core.scaling) {
    return;
  }
  const auto percentOf = [](std::int32_t value, std::int32_t percent) {
    return static_cast<std::int32_t>(static_cast<std::int64_t>(value) * percent / Hundred);
  };
  // The same share of the new maximum; a fighter with some left keeps at least 1.
  const auto keepShare = [](std::int32_t value, std::int32_t oldMax, std::int32_t newMax) {
    if (value <= 0 || oldMax <= 0) {
      return value <= 0 ? value : newMax;
    }
    return std::max<std::int32_t>(
        1, static_cast<std::int32_t>(static_cast<std::int64_t>(value) * newMax / oldMax));
  };
  for (FighterId id = 1; id <= core.state.enemyCount(); ++id) {
    Fighter& enemy = core.state.fighters[id];
    const CombatStats base =
        difficultyStats(core.rules->enemyDifficulty, enemy.startStats, core.setup.scripted);
    const std::int32_t maxHp = std::max(1, percentOf(base.maxHp, next.hp));
    const std::int32_t maxMp = percentOf(base.maxMp, next.mp);
    enemy.hp = std::min(keepShare(enemy.hp, enemy.stats.maxHp, maxHp), maxHp);
    enemy.mp = std::min(keepShare(enemy.mp, enemy.stats.maxMp, maxMp), maxMp);
    enemy.stats.maxHp = maxHp;
    enemy.stats.maxMp = maxMp;
    // Off grows by the change of factor (a buff it took stays), never past the stat cap nor below
    // its own.
    const std::int32_t offense = static_cast<std::int32_t>(
        static_cast<std::int64_t>(enemy.stats.offense) * next.offense / core.scaling.offense);
    enemy.stats.offense = std::max(
        base.offense, std::min(offense, std::max(core.rules->limits.statCap, base.offense)));
    const std::int32_t goal =
        std::max(1, (core.rules->finisher.goalBase - base.speed) * Hundred / next.finisherFill);
    enemy.finisherGoal = goal;
    enemy.finisherProgress = std::min(enemy.finisherProgress, goal);
  }
  core.scaling = next;
}

} // namespace dwe::game::battle
