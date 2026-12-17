#include <algorithm>
#include <cstddef>
#include <limits>
#include <tuple>

#include "coop/battle_view/CoopBattleView.hpp"

namespace dwe::app {

namespace {

constexpr std::int32_t CoopFrameHundred = 100;

namespace coop = game::coop;
using game::battle::Command;
using game::battle::FighterId;

static_assert(coop::LastOrderPhase ==
              static_cast<std::uint8_t>(game::battle::OrderPhase::Recovering));
static_assert(coop::LastOrderEnd == static_cast<std::uint8_t>(game::battle::OrderEnd::Replaced));
static_assert(coop::LastOrderProblem ==
              static_cast<std::uint8_t>(game::battle::OrderProblem::Stunned));
static_assert(coop::LastStance == static_cast<std::int32_t>(game::battle::Stance::Guard));
static_assert(coop::MaxBattleQueue == game::battle::OrderQueueSize);
static_assert(coop::LastBattleStatus ==
              static_cast<std::uint8_t>(game::battle::StatusEffect::Flatten));
static_assert(std::tuple_size_v<coop::BattleMoveIds> == game::battle::EquippedSlots);

template <typename T>
T clampedTo(std::int64_t value) {
  return static_cast<T>(std::clamp<std::int64_t>(value, 0, std::numeric_limits<T>::max()));
}

std::optional<std::uint8_t> fighterByteOf(std::optional<FighterId> fighter) {
  return fighter && *fighter < coop::MaxBattleFighters
             ? std::optional{static_cast<std::uint8_t>(*fighter)}
             : std::nullopt;
}

coop::BattleOrderShown orderShownOf(const game::battle::Order& order) {
  return {.slot = static_cast<std::uint8_t>(order.slot), .target = fighterByteOf(order.target)};
}

// Mirrors screens' battleViewOf.
void addOrderOf(coop::BattleFighterState& shown, const game::battle::Battle& battle, FighterId id) {
  const game::battle::BattleState& state = battle.state();
  if (!state.isPlayerSide(id)) {
    return;
  }
  if (const game::battle::FolderFighter* folder = battle.folderOf(id)) {
    shown.order = folder->active ? static_cast<std::uint8_t>(folder->active->slot + 1) : 0;
    shown.stance = static_cast<std::uint8_t>(folder->effectiveStance());
  } else if (state.commanded(id)) {
    shown.order = static_cast<std::uint8_t>(state.commandsOf(id).current);
  }
}

coop::BattleFolderPlate plateOf(const game::battle::Battle& battle,
                                const game::battle::FolderFighter& folder, FighterId own) {
  coop::BattleFolderPlate plate;
  if (folder.active) {
    plate.active = orderShownOf(*folder.active);
    plate.phase = static_cast<std::uint8_t>(folder.phase);
    if (folder.phaseLength > 0) {
      plate.phasePercent = clampedTo<std::uint8_t>(std::min(
          (folder.phaseLength - folder.phaseFrames) * CoopFrameHundred / folder.phaseLength,
          CoopFrameHundred));
    }
    plate.committed = folder.committed;
  }
  for (const game::battle::Order& order : folder.queue) {
    if (plate.queue.size() < coop::MaxBattleQueue) {
      plate.queue.push_back(orderShownOf(order));
    }
  }
  plate.target = fighterByteOf(battle.state().fighters[own].target);
  plate.stance = static_cast<std::uint8_t>(folder.effectiveStance());
  plate.bar = clampedTo<std::uint16_t>(folder.defenseBar);
  plate.barMax = clampedTo<std::uint16_t>(battle.defenseBarCapacity(own));
  plate.brokenSeconds = clampedTo<std::uint8_t>(
      (folder.brokenFrames + game::battle::FramesPerSecond - 1) / game::battle::FramesPerSecond);
  plate.stanceDelaySeconds =
      clampedTo<std::uint8_t>((folder.stanceDelayFrames + game::battle::FramesPerSecond - 1) /
                              game::battle::FramesPerSecond);
  if (const auto& notice = folder.notice) {
    plate.notice = coop::BattleOrderNotice{
        .slot = static_cast<std::uint8_t>(notice->order.slot),
        .end = static_cast<std::uint8_t>(notice->end),
        .problem = static_cast<std::uint8_t>(notice->problem),
        .by =
            notice->by ? std::optional{static_cast<std::uint8_t>(notice->by->slot)} : std::nullopt};
  }
  return plate;
}

} // namespace

std::vector<coop::BattleMoveIds> coopBattleMovesOf(const game::battle::Battle& battle) {
  const game::battle::BattleState& state = battle.state();
  std::vector<coop::BattleMoveIds> moves;
  for (FighterId id = 0; id < state.fighters.size() && moves.size() < coop::MaxBattleFighters;
       ++id) {
    coop::BattleMoveIds& ids = moves.emplace_back();
    if (!state.isPlayerSide(id) && !(state.versus() && id == game::battle::RivalId)) {
      continue;
    }
    for (std::size_t slot = 0; slot < ids.size(); ++slot) {
      if (const auto& move = state.fighters[id].moves.at(slot)) {
        ids.at(slot) = battle.moves().at(*move).id;
      }
    }
  }
  return moves;
}

coop::BattleFrame coopBattleFrameOf(const game::battle::Battle& battle, FighterId own) {
  const game::battle::BattleState& state = battle.state();
  coop::BattleFrame frame;
  const game::battle::CommandState& commands = state.commandsOf(own);
  frame.command = static_cast<std::uint8_t>(commands.current);
  for (const Command command : commands.menu) {
    frame.menu.push_back(static_cast<std::uint8_t>(command));
  }
  frame.bagAvailable = battle.bagAvailableFor(own);
  frame.finisherCharging = state.finisher.charging;
  if (const game::battle::Fighter& partner = state.fighters[own]; partner.hasFinisher()) {
    frame.finisherProgress = clampedTo<std::uint16_t>(partner.finisherProgress);
    frame.finisherGoal = clampedTo<std::uint16_t>(partner.finisherGoal);
  }
  if (const game::battle::FolderFighter* folder = battle.folderOf(own)) {
    frame.folder = plateOf(battle, *folder, own);
  }
  for (FighterId id = 0;
       id < state.fighters.size() && frame.fighters.size() < coop::MaxBattleFighters; ++id) {
    const game::battle::Fighter& fighter = state.fighters[id];
    const std::optional<std::int32_t> revive = screens::reviveSecondsOf(battle, id);
    coop::BattleFighterState& shown = frame.fighters.emplace_back(
        coop::BattleFighterState{.hp = fighter.hp,
                                 .mp = fighter.mp,
                                 .maxHp = fighter.stats.maxHp,
                                 .maxMp = fighter.stats.maxMp,
                                 .down = fighter.hp <= 0,
                                 .reviveSeconds = clampedTo<std::uint8_t>(revive.value_or(0))});
    shown.status = static_cast<std::uint8_t>(screens::shownStatusOf(fighter.status));
    shown.hpBarShown = battle.hpBarShown(id);
    shown.ranOff = fighter.departure == game::battle::Departure::Fled;
    addOrderOf(shown, battle, id);
  }
  return frame;
}

void withdrawCoopAlly(game::battle::Battle& battle, FighterId ally) {
  const game::battle::AllyState* state = battle.state().allyOf(ally);
  if (state == nullptr || state->released) {
    return;
  }
  battle.closeBag(ally);
  static_cast<void>(battle.command(Command::Flee, ally));
  battle.releaseAlly(ally);
}

} // namespace dwe::app
