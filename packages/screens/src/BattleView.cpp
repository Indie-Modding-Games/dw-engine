#include <BattleTextKeys.hpp>
#include <BattleView.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <format>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace dwe::screens {
namespace {

namespace battle = game::battle;

FighterView fighterViewOf(const battle::Fighter& fighter, bool hpBarShown, const NameKeys& names) {
  const battle::StatusEffect status = shownStatusOf(fighter.status);
  return {.nameKey = names.species(fighter.combatant.species),
          .hp = fighter.hp,
          .maxHp = fighter.stats.maxHp,
          .mp = fighter.mp,
          .maxMp = fighter.stats.maxMp,
          .fainted = fighter.fainted,
          .hpBarShown = hpBarShown,
          .statusKey = status == battle::StatusEffect::None
                           ? std::string{}
                           : std::string{battle::statusTextKey(status)},
          .reviveSeconds = std::nullopt,
          .id = 0,
          .tag = {},
          .targeted = false,
          .queued = false,
          .orderKey = {},
          .throwTarget = false};
}

bool gaugeFull(const battle::Fighter& fighter) {
  return fighter.hasFinisher() && fighter.finisherGoal > 0 &&
         fighter.finisherProgress >= fighter.finisherGoal;
}

} // namespace

std::optional<std::int32_t> reviveSecondsOf(const battle::Battle& battle, battle::FighterId own) {
  const battle::EndingRules& ending = battle.rules().ending;
  const std::int32_t deathFrames = battle.deathFramesOf(own);
  // Only the player's side revives, and a partner whose countdown ran out stays down.
  const battle::Fighter& fighter = battle.state().fighters.at(own);
  if (!battle.state().isPlayerSide(own) || !fighter.fainted || fighter.gone() ||
      deathFrames < ending.reviveCountdownShownAt) {
    return std::nullopt;
  }
  const std::int32_t framesLeft = std::max(0, ending.reviveFrames - deathFrames);
  return (framesLeft + battle::FramesPerSecond - 1) / battle::FramesPerSecond;
}

namespace {

// The partner's technique slot a command picks (Technique1 to Technique4); none for the others.
std::optional<std::size_t> techniqueSlotOf(battle::Command command) {
  const auto number = static_cast<std::int32_t>(command);
  constexpr auto FirstTechnique = static_cast<std::int32_t>(battle::Command::Technique1);
  constexpr auto LastTechnique = static_cast<std::int32_t>(battle::Command::Technique4);
  if (number < FirstTechnique || number > LastTechnique) {
    return std::nullopt;
  }
  return static_cast<std::size_t>(number - FirstTechnique);
}

// A technique's MP cost to the partner now; the other commands cost nothing.
std::int32_t techniqueCostOf(const battle::Battle& battle, battle::Command command,
                             battle::FighterId own) {
  const std::optional<std::size_t> slot = techniqueSlotOf(command);
  return slot ? battle.partnerMoveCost(*slot, own).value_or(0) : 0;
}

// The letter of a foe that shares its species with another foe, by their order in the battle.
std::string foeTagOf(const battle::BattleState& state, battle::FighterId own,
                     battle::FighterId id) {
  if (id >= state.fighters.size() || !state.foes(own, id)) {
    return {};
  }
  std::size_t same = 0;
  char letter = 'A';
  for (battle::FighterId other = 0; other < state.fighters.size(); ++other) {
    if (!state.foes(own, other) ||
        state.fighters[other].combatant.species != state.fighters[id].combatant.species) {
      continue;
    }
    ++same;
    if (other < id) {
      ++letter;
    }
  }
  return same > 1 ? std::string(1, letter) : std::string{};
}

std::string commandProblemOf(const battle::Battle& battle, battle::Command command,
                             battle::FighterId own) {
  if (command == battle::Command::Finisher) {
    return orderProblemKey(battle.orderProblem(battle::FinisherSlot, own));
  }
  const std::optional<std::size_t> slot = techniqueSlotOf(command);
  return slot ? orderProblemKey(battle.orderProblem(*slot, own)) : std::string{};
}

std::string_view areaName(battle::AreaShape area) {
  switch (area) {
  case battle::AreaShape::Single:
    break;
  case battle::AreaShape::AroundSelf:
    return "around_self";
  case battle::AreaShape::AroundTarget:
    return "around_target";
  case battle::AreaShape::Global:
    return "global";
  }
  return {};
}

void addFolderTechnique(CommandEntry& entry, const battle::Battle& battle, battle::FighterId own) {
  const std::optional<std::size_t> slot = techniqueSlotOf(entry.command);
  if (!slot) {
    return;
  }
  const std::optional<battle::folder::Technique> technique = battle.folderTechnique(*slot, own);
  if (technique) {
    entry.area = std::string{areaName(technique->area)};
    entry.friendlyFire = technique->friendlyFire;
  }
}

std::string orderMoveKey(const battle::Battle& battle, battle::FighterId own,
                         const battle::Order& order, const NameKeys& names) {
  const auto& move = battle.state().fighters[own].moves.at(order.slot);
  return move ? names.move(*move) : std::string{};
}

std::string allyOrderKeyOf(const battle::Battle& battle, battle::FighterId id,
                           const NameKeys& names) {
  if (const battle::FolderFighter* folder = battle.folderOf(id)) {
    return folder->active ? orderMoveKey(battle, id, *folder->active, names)
                          : std::format("battle.stance.{}", stanceName(folder->effectiveStance()));
  }
  const battle::Command current = battle.state().commandsOf(id).current;
  return current == battle::Command::None
             ? std::string{}
             : commandLabelOf(current, battle.state().fighters[id], names);
}

BattleView::Folder folderViewOf(const battle::Battle& battle, const battle::FolderFighter& folder,
                                battle::FighterId own, const NameKeys& names) {
  constexpr std::int32_t Hundred = 100;
  BattleView::Folder view;
  if (folder.active) {
    view.moveKey = orderMoveKey(battle, own, *folder.active, names);
    view.phase = std::string{orderPhaseName(folder.phase)};
    if (folder.phaseLength > 0) {
      view.phasePercent = (folder.phaseLength - folder.phaseFrames) * Hundred / folder.phaseLength;
    }
  }
  const battle::BattleState& state = battle.state();
  const auto foeKey = [&](std::optional<battle::FighterId> target) {
    return target && *target < state.fighters.size() && state.foes(own, *target)
               ? names.species(state.fighters[*target].combatant.species)
               : std::string{};
  };
  const auto foeTag = [&](std::optional<battle::FighterId> target) {
    return target ? foeTagOf(state, own, *target) : std::string{};
  };
  if (folder.active) {
    view.activeTargetKey = foeKey(folder.active->target);
    view.activeTargetTag = foeTag(folder.active->target);
    view.committed = folder.committed;
  }
  for (const battle::Order& order : folder.queue) {
    view.queue.push_back(orderMoveKey(battle, own, order, names));
    view.queueTargets.push_back(foeKey(order.target));
    view.queueTargetTags.push_back(foeTag(order.target));
  }
  view.targetKey = foeKey(state.fighters[own].target);
  view.targetTag = foeTag(state.fighters[own].target);
  view.stance = std::string{stanceName(folder.effectiveStance())};
  view.bar = folder.defenseBar;
  view.barMax = battle.defenseBarCapacity(own);
  view.broken = folder.broken();
  view.brokenSeconds =
      (folder.brokenFrames + battle::FramesPerSecond - 1) / battle::FramesPerSecond;
  view.stanceDelaySeconds =
      (folder.stanceDelayFrames + battle::FramesPerSecond - 1) / battle::FramesPerSecond;
  if (folder.notice) {
    view.notice.key = orderEndKey(folder.notice->end, folder.notice->problem);
    view.notice.moveKey = orderMoveKey(battle, own, folder.notice->order, names);
    view.notice.reasonKey = orderProblemKey(folder.notice->problem);
    if (folder.notice->by) {
      view.notice.byKey = orderMoveKey(battle, own, *folder.notice->by, names);
    }
  }
  return view;
}

std::vector<FighterView> fightersOf(const battle::Battle& battle, const NameKeys& names,
                                    battle::FighterId own) {
  const battle::BattleState& state = battle.state();
  const auto fighterOf = [&](battle::FighterId id) {
    FighterView fighter = fighterViewOf(state.fighters[id], battle.hpBarShown(id), names);
    fighter.id = id;
    fighter.tag = foeTagOf(state, own, id);
    return fighter;
  };
  std::vector<FighterView> fighters{fighterOf(own)};
  for (battle::FighterId id = 1; id < state.fighters.size(); ++id) {
    if (!state.isPlayerSide(id) || state.allies.empty()) {
      fighters.push_back(fighterOf(id));
    }
  }
  return fighters;
}

std::vector<FighterView> alliesOf(const battle::Battle& battle, const NameKeys& names,
                                  battle::FighterId own) {
  const battle::BattleState& state = battle.state();
  std::vector<FighterView> allies;
  for (battle::FighterId id = 0; id < state.fighters.size(); ++id) {
    if (id == own || state.allies.empty() || !state.isPlayerSide(id) ||
        state.fighters[id].departure == battle::Departure::Fled) {
      continue;
    }
    FighterView ally = fighterViewOf(state.fighters[id], true, names);
    const std::optional<std::int32_t> revive = reviveSecondsOf(battle, id);
    ally.reviveSeconds = revive && *revive > 0 ? revive : std::optional<std::int32_t>{};
    ally.orderKey = allyOrderKeyOf(battle, id, names);
    allies.push_back(std::move(ally));
  }
  return allies;
}

std::vector<CommandEntry> menuOf(const battle::Battle& battle, const NameKeys& names,
                                 battle::FighterId own) {
  const battle::Fighter& partner = battle.state().fighters[own];
  const battle::CommandState& commands = battle.state().commandsOf(own);
  const bool folder = battle.system() == battle::BattleSystemId::Folder;
  std::vector<CommandEntry> menu;
  // Nobody gives orders in a fight the partner has to win alone (battle_tick.c: handleCommands).
  if (battle.state().tamerless) {
    return menu;
  }
  for (const battle::Command command : commands.menu) {
    menu.push_back({.command = command,
                    .labelKey = folder && battle::folderCommandTextKey(command) !=
                                              battle::commandTextKey(command)
                                    ? std::string{battle::folderCommandTextKey(command)}
                                    : commandLabelOf(command, partner, names),
                    .available = command != battle::Command::Finisher || gaugeFull(partner),
                    .current = command == commands.current,
                    .icon = commandIconOf(command, partner, battle.moves()),
                    .mpCost = techniqueCostOf(battle, command, own),
                    .problemKey = folder ? commandProblemOf(battle, command, own) : std::string{},
                    .area = {},
                    .friendlyFire = false,
                    .iconImage = commandIconImageOf(command, partner, battle.moves(),
                                                    battle.rules().affinity)});
    if (folder) {
      addFolderTechnique(menu.back(), battle, own);
    }
  }
  return menu;
}

FinisherGauge finisherOf(const battle::BattleState& state, battle::FighterId own) {
  const battle::Fighter& partner = state.fighters[own];
  const bool partnerCharging = state.finisher.fighter == own;
  return {.progress = partner.finisherProgress,
          .goal = partner.finisherGoal,
          .ready = gaugeFull(partner),
          .charging = partnerCharging && state.finisher.charging,
          .charge = partnerCharging ? state.finisher.charge : 0};
}

// The Folder battle marks the foe the next orders aim at and every foe an order aims at.
void markFolderTargets(std::vector<FighterView>& fighters, const battle::BattleState& state,
                       const battle::FolderFighter& orders, battle::FighterId own) {
  for (FighterView& fighter : fighters) {
    const auto aimsAtFighter = [&](const battle::Order& order) {
      return order.target == fighter.id;
    };
    fighter.targeted = state.fighters[own].target == fighter.id && fighter.id != own;
    fighter.queued = fighter.id != own && ((orders.active && aimsAtFighter(*orders.active)) ||
                                           std::ranges::any_of(orders.queue, aimsAtFighter));
  }
}

BattleView::Weather weatherViewOf(const battle::Battle& battle) {
  const battle::BattleWeather& weather = battle.state().weather;
  BattleView::Weather view{.kind = weather.kind, .upKeys = {}, .downKeys = {}};
  for (std::size_t special = 0; special < weather.specialtyPercent.size(); ++special) {
    const std::int32_t percent = weather.specialtyPercent[special];
    if (percent == 0) {
      continue;
    }
    const ruleset::AddedSpecialty* added =
        battle::addedSpecialtyOf(battle.rules().affinity, static_cast<std::int32_t>(special));
    std::string key =
        added != nullptr ? added->nameKey : std::format("battle.specialty.{}", special);
    (percent > 0 ? view.upKeys : view.downKeys).push_back(std::move(key));
  }
  return view;
}

} // namespace

BattleView battleViewOf(const battle::Battle& battle, const NameKeys& names,
                        battle::FighterId own) {
  const battle::BattleState& state = battle.state();
  if (own >= state.fighters.size() || !state.commanded(own)) {
    own = battle::PartnerId;
  }
  BattleView view{.fighters = fightersOf(battle, names, own),
                  .allies = alliesOf(battle, names, own),
                  .menu = menuOf(battle, names, own),
                  .finisher = finisherOf(state, own),
                  .reviveSeconds = reviveSecondsOf(battle, own),
                  .matchSeconds = std::nullopt,
                  .bagAvailable = battle.bagAvailableFor(own),
                  .bagOpen = battle.bagOpen(own),
                  .itemInFlight = battle.thrownItemOf(own).has_value(),
                  .folder = std::nullopt,
                  .weather = weatherViewOf(battle)};
  if (state.matchClock) {
    view.matchSeconds = state.matchClock->seconds;
  }
  if (const battle::FolderFighter* orders = battle.folderOf(own)) {
    view.folder = folderViewOf(battle, *orders, own, names);
    markFolderTargets(view.fighters, state, *orders, own);
  }
  return view;
}

} // namespace dwe::screens
