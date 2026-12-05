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

core::Result<void> Battle::command(Command command) {
  return this->command(command, PartnerId);
}

core::Result<void> Battle::commandable(FighterId side) const {
  if (result_) {
    return core::fail(std::string{messages::BattleOver});
  }
  if (!state_.commanded(side)) {
    return core::fail(std::string{messages::NotCommanded});
  }
  if (state_.tamerless) {
    return core::fail(std::string{messages::NoCommands});
  }
  const AllyState* ally = state_.allyOf(side);
  if (ally != nullptr && ally->released) {
    return core::fail(std::string{messages::NotCommanded});
  }
  // In co-op a player's bag holds only their own partner (apps/docs/architecture/multiplayer.md
  // §6).
  if (ally != nullptr ? ally->bagOpen : state_.bagOpen) {
    return core::fail(std::string{messages::BagOpen});
  }
  // battle_tick.c: handleCommands: once the partner is called back it only runs (currentCommand 1
  // returns before the buttons are read), the finisher's button included.
  if (state_.fleeFramesOf(side) || state_.fighters.at(side).gone()) {
    return core::fail(std::string{messages::Fleeing});
  }
  return {};
}

core::Result<void> Battle::command(Command command, FighterId side) {
  if (core::Result<void> open = commandable(side); !open) {
    return open;
  }
  CommandState& commands = state_.commandsOf(side);
  if (std::ranges::find(commands.menu, command) == commands.menu.end()) {
    return core::fail(std::string{messages::CommandNotInMenu});
  }
  if (state_.remainingOthers(side).empty()) {
    return {};
  }
  if (command == Command::Flee && setup_.versus && setup_.versus->duel) {
    concede(side);
    return {};
  }
  if (command == Command::Flee) {
    commands.buffered = command;
    commands.current = command;
    state_.fleeFramesOf(side) = 0;
    pending().push_back({.kind = EventKind::FleeStarted,
                         .fighter = side,
                         .other = std::nullopt,
                         .move = std::nullopt,
                         .amount = 0,
                         .status = StatusEffect::None,
                         .command = Command::None});
    return {};
  }
  BattleContext context = contextOf(pending());
  return system_->command(context, command, side);
}

core::Result<void> Battle::order(std::size_t slot, std::optional<FighterId> target,
                                 FighterId side) {
  if (system() != BattleSystemId::Folder) {
    return core::fail(std::string{messages::NotFolder});
  }
  if (core::Result<void> open = commandable(side); !open) {
    return open;
  }
  BattleContext context = contextOf(pending());
  return folderOrder(context, slot, target, side);
}

core::Result<void> Battle::cancelOrders(FighterId side) {
  if (system() != BattleSystemId::Folder) {
    return core::fail(std::string{messages::NotFolder});
  }
  if (core::Result<void> open = commandable(side); !open) {
    return open;
  }
  BattleContext context = contextOf(pending());
  folderCancelOrders(context, side);
  return {};
}

core::Result<void> Battle::setStance(Stance stance, FighterId side) {
  if (system() != BattleSystemId::Folder) {
    return core::fail(std::string{messages::NotFolder});
  }
  if (core::Result<void> open = commandable(side); !open) {
    return open;
  }
  BattleContext context = contextOf(pending());
  folderSetStance(context, stance, side);
  return {};
}

core::Result<void> Battle::setTarget(FighterId target, FighterId side) {
  if (system() != BattleSystemId::Folder) {
    return core::fail(std::string{messages::NotFolder});
  }
  if (core::Result<void> open = commandable(side); !open) {
    return open;
  }
  if (target >= state_.fighters.size() || !state_.foes(side, target) ||
      state_.fighters[target].gone() || state_.fighters[target].defeated()) {
    return core::fail(messages::formatMessage(messages::NotATarget, target));
  }
  BattleContext context = contextOf(pending());
  battle::setTarget(context, side, target);
  return {};
}

OrderProblem Battle::orderProblem(std::size_t slot, FighterId side) const {
  const AllyState* ally = state_.allyOf(side);
  const OrderProblem problem = folderSlotProblem(
      state_, *moves_, *rules_, ally != nullptr ? ally->condition : setup_.condition, side, slot);
  return problem == OrderProblem::None && state_.fighters.at(side).status.stunned
             ? OrderProblem::Stunned
             : problem;
}

const FolderFighter* Battle::folderOf(FighterId fighter) const {
  if (!state_.folder || fighter >= state_.folder->fighters.size()) {
    return nullptr;
  }
  return &state_.folder->fighters[fighter];
}

std::int32_t Battle::defenseBarCapacity(FighterId fighter) const {
  const FolderFighter* own = folderOf(fighter);
  if (own == nullptr || !rules_->folder) {
    return 0;
  }
  const std::int32_t defense = state_.fighters.at(fighter).stats.defense;
  return folder::barCapacity(
      *rules_->folder, own->broken() ? folder::brokenStat(*rules_->folder, defense) : defense);
}

std::optional<folder::Technique> Battle::folderTechnique(std::size_t slot, FighterId side) const {
  if (system() != BattleSystemId::Folder || !rules_->folder || slot >= EquippedSlots ||
      side >= state_.fighters.size()) {
    return std::nullopt;
  }
  const std::optional<MoveRef>& ref = state_.fighters[side].moves.at(slot);
  if (!ref) {
    return std::nullopt;
  }
  return folder::techniqueOf(*rules_->folder, *moves_, *ref);
}

void Battle::defeatEnemies() {
  BattleContext context = contextOf(pending());
  for (FighterId enemy = 1; enemy <= state_.enemyCount(); ++enemy) {
    strikeDown(context, enemy);
  }
}

void Battle::defeatPartner() {
  if (state_.fighters.empty()) {
    return;
  }
  Fighter& partner = state_.fighters.front();
  partner.pendingDamage = std::max(partner.pendingDamage, partner.hp);
}

void Battle::defeatPartner(FighterId partner) {
  if (partner >= state_.fighters.size() || !state_.isPlayerSide(partner) ||
      state_.fighters[partner].gone()) {
    return;
  }
  Fighter& fighter = state_.fighters[partner];
  fighter.pendingDamage = std::max(fighter.pendingDamage, fighter.hp);
}

void Battle::runOutClock(std::optional<bool> partnerWins) {
  if (!state_.matchClock || state_.fighters.size() < 2) {
    return;
  }
  // Wide enough that a hit still landing before the judgement does not turn it round.
  constexpr std::int32_t Margin = 200;
  Fighter& partner = state_.fighters.at(0);
  Fighter& enemy = state_.fighters.at(1);
  const std::int32_t partnerLost = state_.matchClock->partnerStartHp - partner.hp;
  const std::int32_t enemyLost = state_.matchClock->enemyStartHp - enemy.hp;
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
  state_.matchClock->seconds = 0;
}

void Battle::concede(FighterId side) {
  if (result_ || !state_.rival || (side != PartnerId && side != RivalId)) {
    return;
  }
  finish(side == PartnerId ? Outcome::Defeat : Outcome::Victory);
}

void Battle::pressFinisherCharge() {
  chargePressed_ = true;
}

void Battle::cheerFinisher() {
  cheered_ = true;
}

bool Battle::bagAvailableFor(FighterId thrower) const {
  const AllyState* ally = state_.allyOf(thrower);
  if (ally == nullptr) {
    return bagAvailable();
  }
  return !result_ && !state_.tamerless && !ally->fleeFrames && !ally->thrownItem &&
         !state_.fighters.at(thrower).gone();
}

core::Result<void> Battle::throwItem(ThrownItem item, FighterId thrower, FighterId target) {
  if (!bagAvailableFor(thrower)) {
    return core::fail(std::string{messages::BagUnavailable});
  }
  if (target >= state_.fighters.size() || !state_.isPlayerSide(target) ||
      state_.fighters[target].gone()) {
    return core::fail(std::string{messages::BagUnavailable});
  }
  BattleContext context = contextOf(pending());
  battle::throwItem(context, item, thrower, target);
  return {};
}

void Battle::releaseAlly(FighterId ally) {
  if (AllyState* state = state_.allyOf(ally)) {
    state->released = true;
    state->commands.buffered = Command::YourCall;
    if (state->commands.current != Command::Flee) {
      state->commands.current = Command::YourCall;
    }
  }
}

std::int32_t Battle::deathFramesOf(FighterId id) const {
  const AllyState* ally = state_.allyOf(id);
  return ally != nullptr ? ally->deathFrames : state_.deathFrames;
}

void Battle::setClips(FighterId fighter, FighterClips clips) {
  state_.fighters.at(fighter).clips = std::make_shared<const FighterClips>(std::move(clips));
}

std::optional<std::int32_t> Battle::partnerMoveCost(std::size_t slot) const {
  return partnerMoveCost(slot, PartnerId);
}

std::optional<std::int32_t> Battle::partnerMoveCost(std::size_t slot, FighterId id) const {
  const Fighter& fighter = state_.fighters.at(id);
  const std::optional<MoveRef>& ref = fighter.moves.at(slot);
  if (!ref) {
    return std::nullopt;
  }
  const AllyState* ally = state_.allyOf(id);
  const PartnerCondition& condition = ally != nullptr ? ally->condition : setup_.condition;
  if (system() == BattleSystemId::Folder) {
    return folderMpCost(*rules_, *moves_, *ref, condition);
  }
  const bool unwell = condition.sick || condition.injured;
  return partnerMpCost(*rules_, moves_->at(*ref).mpCost, fighter.stats.brain, unwell);
}

bool Battle::bagAvailable() const {
  return !result_ && !state_.tamerless && !state_.fleeFrames && !state_.thrownItem &&
         !state_.matchClock;
}

core::Result<void> Battle::openBag() {
  if (!bagAvailable()) {
    return core::fail(std::string{messages::BagUnavailable});
  }
  state_.bagOpen = true;
  return {};
}

void Battle::closeBag() {
  state_.bagOpen = false;
}

bool Battle::bagOpen(FighterId thrower) const {
  const AllyState* ally = state_.allyOf(thrower);
  return ally != nullptr ? ally->bagOpen : state_.bagOpen;
}

core::Result<void> Battle::openBag(FighterId thrower) {
  AllyState* ally = state_.allyOf(thrower);
  if (ally == nullptr) {
    return openBag();
  }
  if (!bagAvailableFor(thrower)) {
    return core::fail(std::string{messages::BagUnavailable});
  }
  ally->bagOpen = true;
  return {};
}

void Battle::closeBag(FighterId thrower) {
  if (AllyState* ally = state_.allyOf(thrower)) {
    ally->bagOpen = false;
  } else {
    closeBag();
  }
}

core::Result<void> Battle::throwItem(ThrownItem item) {
  if (!bagAvailable()) {
    return core::fail(std::string{messages::BagUnavailable});
  }
  BattleContext context = contextOf(pending());
  battle::throwItem(context, item);
  return {};
}

std::optional<std::int32_t> Battle::thrownItemFlightFrame() const {
  return thrownItemFlightFrame(PartnerId);
}

const std::optional<ThrownItemState>& Battle::thrownItemOf(FighterId thrower) const {
  const AllyState* ally = state_.allyOf(thrower);
  return ally != nullptr ? ally->thrownItem : state_.thrownItem;
}

std::optional<std::int32_t> Battle::thrownItemFlightFrame(FighterId thrower) const {
  const std::optional<ThrownItemState>& item = thrownItemOf(thrower);
  if (!item) {
    return std::nullopt;
  }
  return flightFrameOf(*item, rules_->itemThrow);
}

bool Battle::hpBarShown(FighterId fighter) const {
  return state_.isPlayerSide(fighter) ||
         state_.fighters.at(fighter).hpBarFrames < rules_->hud.enemyHpBarFrames;
}

void Battle::restorePartner(std::int32_t hp, std::int32_t mp) {
  battle::restorePartner(state_.partner(), hp, mp);
}

void Battle::curePartnerStatus() {
  BattleContext context = contextOf(pending());
  cureStatus(context, PartnerId);
}

void Battle::protectPartner() {
  state_.partner().status.protectedFromStatus = true;
}

core::Result<void> Battle::revivePartner(std::int32_t hp) {
  const Fighter& partner = state_.partner();
  if (result_ || !partner.fainted || state_.deathFrames >= rules_->ending.reviveFrames) {
    return core::fail(std::string{messages::NotRevivable});
  }
  BattleContext context = contextOf(pending());
  battle::revivePartner(context, hp);
  return {};
}

} // namespace dwe::game::battle
