#include <BattleMessages.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <functional>
#include <memory>
#include <optional>
#include <utility>
#include <vector>

#include "core/BattleCore.hpp"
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

core::Result<void> BattleCommands::command(Command command) {
  return this->command(command, PartnerId);
}

core::Result<void> commandable(const BattleCore& core, FighterId side) {
  if (core.result) {
    return core::fail(std::string{messages::BattleOver});
  }
  if (!core.state.commanded(side)) {
    return core::fail(std::string{messages::NotCommanded});
  }
  if (core.state.tamerless) {
    return core::fail(std::string{messages::NoCommands});
  }
  const AllyState* ally = core.state.allyOf(side);
  if (ally != nullptr && ally->released) {
    return core::fail(std::string{messages::NotCommanded});
  }
  // In co-op a player's bag holds only their own partner (apps/docs/architecture/multiplayer.md
  // §6).
  if (ally != nullptr ? ally->bagOpen : core.state.bagOpen) {
    return core::fail(std::string{messages::BagOpen});
  }
  // battle_tick.c: handleCommands: once the partner is called back it only runs (currentCommand 1
  // returns before the buttons are read), the finisher's button included.
  if (core.state.fleeFramesOf(side) || core.state.fighters.at(side).gone()) {
    return core::fail(std::string{messages::Fleeing});
  }
  return {};
}

core::Result<void> BattleCommands::command(Command command, FighterId side) {
  if (core::Result<void> open = commandable(core(), side); !open) {
    return open;
  }
  CommandState& commands = core().state.commandsOf(side);
  if (std::ranges::find(commands.menu, command) == commands.menu.end()) {
    return core::fail(std::string{messages::CommandNotInMenu});
  }
  if (core().state.remainingOthers(side).empty()) {
    return {};
  }
  if (command == Command::Flee && core().setup.versus && core().setup.versus->duel) {
    concedeMatch(core(), side);
    return {};
  }
  if (command == Command::Flee) {
    commands.buffered = command;
    commands.current = command;
    core().state.fleeFramesOf(side) = 0;
    pendingEvents(core()).push_back({.kind = EventKind::FleeStarted,
                                     .fighter = side,
                                     .other = std::nullopt,
                                     .move = std::nullopt,
                                     .amount = 0,
                                     .status = StatusEffect::None,
                                     .command = Command::None});
    return {};
  }
  BattleContext context = contextOf(core(), pendingEvents(core()));
  return core().system->command(context, command, side);
}

namespace {

core::Result<void> folderCommandable(const BattleCore& core, FighterId side) {
  if (core.system->id() != BattleSystemId::Folder) {
    return core::fail(std::string{messages::NotFolder});
  }
  return commandable(core, side);
}

core::Result<BattleContext> folderContext(BattleCore& core, FighterId side) {
  if (core::Result<void> open = folderCommandable(core, side); !open) {
    return std::unexpected{open.error()};
  }
  return contextOf(core, pendingEvents(core));
}

} // namespace

core::Result<void> BattleCommands::order(std::size_t slot, std::optional<FighterId> target,
                                         FighterId side) {
  core::Result<BattleContext> context = folderContext(core(), side);
  if (!context) {
    return std::unexpected{context.error()};
  }
  return folderOrder(*context, slot, target, side);
}

core::Result<void> BattleCommands::cancelOrders(FighterId side) {
  core::Result<BattleContext> context = folderContext(core(), side);
  if (!context) {
    return std::unexpected{context.error()};
  }
  folderCancelOrders(*context, side);
  return {};
}

core::Result<void> BattleCommands::setStance(Stance stance, FighterId side) {
  core::Result<BattleContext> context = folderContext(core(), side);
  if (!context) {
    return std::unexpected{context.error()};
  }
  folderSetStance(*context, stance, side);
  return {};
}

core::Result<void> BattleCommands::setTarget(FighterId target, FighterId side) {
  if (core::Result<void> open = folderCommandable(core(), side); !open) {
    return open;
  }
  if (target >= core().state.fighters.size() || !core().state.foes(side, target) ||
      core().state.fighters[target].gone() || core().state.fighters[target].defeated()) {
    return core::fail(messages::formatMessage(messages::NotATarget, target));
  }
  BattleContext context = contextOf(core(), pendingEvents(core()));
  battle::setTarget(context, side, target);
  return {};
}

OrderProblem BattleCommands::orderProblem(std::size_t slot, FighterId side) const {
  const AllyState* ally = core().state.allyOf(side);
  const OrderProblem problem =
      folderSlotProblem(core().state, *core().moves, *core().rules,
                        ally != nullptr ? ally->condition : core().setup.condition, side, slot);
  return problem == OrderProblem::None && core().state.fighters.at(side).status.stunned
             ? OrderProblem::Stunned
             : problem;
}

const FolderFighter* BattleCommands::folderOf(FighterId fighter) const {
  if (!core().state.folder || fighter >= core().state.folder->fighters.size()) {
    return nullptr;
  }
  return &core().state.folder->fighters[fighter];
}

std::int32_t BattleCommands::defenseBarCapacity(FighterId fighter) const {
  const FolderFighter* own = folderOf(fighter);
  if (own == nullptr || !core().rules->folder) {
    return 0;
  }
  const std::int32_t defense = core().state.fighters.at(fighter).stats.defense;
  return folder::barCapacity(*core().rules->folder,
                             own->broken() ? folder::brokenStat(*core().rules->folder, defense)
                                           : defense);
}

std::optional<folder::Technique> BattleCommands::folderTechnique(std::size_t slot,
                                                                 FighterId side) const {
  if (core().system->id() != BattleSystemId::Folder || !core().rules->folder ||
      slot >= EquippedSlots || side >= core().state.fighters.size()) {
    return std::nullopt;
  }
  const std::optional<MoveRef>& ref = core().state.fighters[side].moves.at(slot);
  if (!ref) {
    return std::nullopt;
  }
  return folder::techniqueOf(*core().rules->folder, *core().moves, *ref);
}

void BattleInterventions::defeatEnemies() {
  BattleContext context = contextOf(core(), pendingEvents(core()));
  for (FighterId enemy = 1; enemy <= core().state.enemyCount(); ++enemy) {
    strikeDown(context, enemy);
  }
}

void BattleInterventions::defeatPartner() {
  if (core().state.fighters.empty()) {
    return;
  }
  Fighter& partner = core().state.fighters.front();
  partner.pendingDamage = std::max(partner.pendingDamage, partner.hp);
}

void BattleInterventions::defeatPartner(FighterId partner) {
  if (partner >= core().state.fighters.size() || !core().state.isPlayerSide(partner) ||
      core().state.fighters[partner].gone()) {
    return;
  }
  Fighter& fighter = core().state.fighters[partner];
  fighter.pendingDamage = std::max(fighter.pendingDamage, fighter.hp);
}

void BattleInterventions::runOutClock(std::optional<bool> partnerWins) {
  if (!core().state.matchClock || core().state.fighters.size() < 2) {
    return;
  }
  // Wide enough that a hit still landing before the judgement does not turn it round.
  constexpr std::int32_t Margin = 200;
  Fighter& partner = core().state.fighters.at(0);
  Fighter& enemy = core().state.fighters.at(1);
  const std::int32_t partnerLost = core().state.matchClock->partnerStartHp - partner.hp;
  const std::int32_t enemyLost = core().state.matchClock->enemyStartHp - enemy.hp;
  const auto lose = [](Fighter& fighter, std::int32_t hp) {
    fighter.hp = std::max(1, fighter.hp - std::max(0, hp));
  };
  if (!partnerWins) {
    lose(partnerLost < enemyLost ? partner : enemy, std::abs(partnerLost - enemyLost));
  } else if (*partnerWins) {
    lose(enemy, partnerLost - enemyLost + Margin);
  } else {
    lose(partner, enemyLost - partnerLost + Margin);
  }
  core().state.matchClock->seconds = 0;
}

void concedeMatch(BattleCore& core, FighterId side) {
  if (core.result || !core.state.rival || (side != PartnerId && side != RivalId)) {
    return;
  }
  finishBattle(core, side == PartnerId ? Outcome::Defeat : Outcome::Victory);
}

void BattleInterventions::concede(FighterId side) {
  concedeMatch(core(), side);
}

void BattleCommands::pressFinisherCharge() {
  core().chargePressed = true;
}

void BattleCommands::cheerFinisher() {
  core().cheered = true;
}

bool BattleBag::bagAvailableFor(FighterId thrower) const {
  const AllyState* ally = core().state.allyOf(thrower);
  if (ally == nullptr) {
    return bagAvailable();
  }
  return !core().result && !core().state.tamerless && !core().state.noItems && !ally->fleeFrames &&
         !ally->thrownItem && !core().state.fighters.at(thrower).gone();
}

core::Result<void> BattleBag::throwItem(ThrownItem item, FighterId thrower, FighterId target) {
  if (!bagAvailableFor(thrower)) {
    return core::fail(std::string{messages::BagUnavailable});
  }
  if (target >= core().state.fighters.size() || !core().state.isPlayerSide(target) ||
      core().state.fighters[target].gone()) {
    return core::fail(std::string{messages::BagUnavailable});
  }
  BattleContext context = contextOf(core(), pendingEvents(core()));
  battle::throwItem(context, item, thrower, target);
  return {};
}

void BattleInterventions::releaseAlly(FighterId ally) {
  if (AllyState* state = core().state.allyOf(ally)) {
    state->released = true;
    state->commands.buffered = Command::YourCall;
    if (state->commands.current != Command::Flee) {
      state->commands.current = Command::YourCall;
    }
  }
}

std::int32_t BattleInterventions::deathFramesOf(FighterId id) const {
  const AllyState* ally = core().state.allyOf(id);
  return ally != nullptr ? ally->deathFrames : core().state.deathFrames;
}

void BattleSurroundings::setClips(FighterId fighter, FighterClips clips) {
  for (const std::int32_t walk : {WeakWalkClip, WalkClip}) {
    assets::carryRootless(clips, walk, core().rules->timing.walkSpeed);
  }
  core().state.fighters.at(fighter).clips = std::make_shared<const FighterClips>(std::move(clips));
}

std::optional<std::int32_t> BattleCommands::partnerMoveCost(std::size_t slot) const {
  return partnerMoveCost(slot, PartnerId);
}

std::optional<std::int32_t> BattleCommands::partnerMoveCost(std::size_t slot, FighterId id) const {
  const Fighter& fighter = core().state.fighters.at(id);
  const std::optional<MoveRef>& ref = fighter.moves.at(slot);
  if (!ref) {
    return std::nullopt;
  }
  const AllyState* ally = core().state.allyOf(id);
  const PartnerCondition& condition = ally != nullptr ? ally->condition : core().setup.condition;
  if (core().system->id() == BattleSystemId::Folder) {
    return folderMpCost(*core().rules, *core().moves, *ref, condition);
  }
  const bool unwell = condition.sick || condition.injured;
  const BattleMove& move = core().moves->at(*ref);
  return traitMpCost(fighter, move,
                     partnerMpCost(*core().rules, move.mpCost, fighter.stats.brain, unwell));
}

bool BattleBag::bagAvailable() const {
  return !core().result && !core().state.tamerless && !core().state.noItems &&
         !core().state.fleeFrames && !core().state.thrownItem && !core().state.matchClock;
}

core::Result<void> BattleBag::openBag() {
  if (!bagAvailable()) {
    return core::fail(std::string{messages::BagUnavailable});
  }
  core().state.bagOpen = true;
  return {};
}

void BattleBag::closeBag() {
  core().state.bagOpen = false;
}

bool BattleBag::bagOpen(FighterId thrower) const {
  const AllyState* ally = core().state.allyOf(thrower);
  return ally != nullptr ? ally->bagOpen : core().state.bagOpen;
}

core::Result<void> BattleBag::openBag(FighterId thrower) {
  AllyState* ally = core().state.allyOf(thrower);
  if (ally == nullptr) {
    return openBag();
  }
  if (!bagAvailableFor(thrower)) {
    return core::fail(std::string{messages::BagUnavailable});
  }
  ally->bagOpen = true;
  return {};
}

void BattleBag::closeBag(FighterId thrower) {
  if (AllyState* ally = core().state.allyOf(thrower)) {
    ally->bagOpen = false;
  } else {
    closeBag();
  }
}

core::Result<void> BattleBag::throwItem(ThrownItem item) {
  if (!bagAvailable()) {
    return core::fail(std::string{messages::BagUnavailable});
  }
  BattleContext context = contextOf(core(), pendingEvents(core()));
  battle::throwItem(context, item);
  return {};
}

std::optional<std::int32_t> BattleBag::thrownItemFlightFrame() const {
  return thrownItemFlightFrame(PartnerId);
}

const std::optional<ThrownItemState>& BattleBag::thrownItemOf(FighterId thrower) const {
  const AllyState* ally = core().state.allyOf(thrower);
  return ally != nullptr ? ally->thrownItem : core().state.thrownItem;
}

std::optional<std::int32_t> BattleBag::thrownItemFlightFrame(FighterId thrower) const {
  const std::optional<ThrownItemState>& item = thrownItemOf(thrower);
  if (!item) {
    return std::nullopt;
  }
  return flightFrameOf(*item, core().rules->itemThrow);
}

bool BattleInterventions::hpBarShown(FighterId fighter) const {
  return core().state.isPlayerSide(fighter) ||
         core().state.fighters.at(fighter).hpBarFrames < core().rules->hud.enemyHpBarFrames;
}

void BattleInterventions::restorePartner(std::int32_t hp, std::int32_t mp) {
  battle::restorePartner(core().state.partner(), hp, mp);
}

void BattleInterventions::curePartnerStatus() {
  BattleContext context = contextOf(core(), pendingEvents(core()));
  cureStatus(context, PartnerId);
}

void BattleInterventions::protectPartner() {
  core().state.partner().status.protectedFromStatus = true;
}

core::Result<void> BattleInterventions::revivePartner(std::int32_t hp) {
  const Fighter& partner = core().state.partner();
  if (core().result || !partner.fainted ||
      core().state.deathFrames >= core().rules->ending.reviveFrames) {
    return core::fail(std::string{messages::NotRevivable});
  }
  BattleContext context = contextOf(core(), pendingEvents(core()));
  battle::revivePartner(context, hp);
  return {};
}

} // namespace dwe::game::battle
