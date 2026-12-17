#include "coop/battle_view/CoopBattleView.hpp"

#include <BattleTextKeys.hpp>
#include <SessionSound.hpp>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <format>
#include <map>
#include <string>

#include "battle/screen/BattleScreenCommands.hpp"

namespace dwe::app {

namespace {

constexpr std::int64_t CoopViewPartnerSoundSlot = 4;

namespace coop = game::coop;
using game::battle::Command;
using game::battle::FighterId;

std::vector<std::size_t> allyRowsOf(const coop::BattleBegin& begin, std::size_t own,
                                    std::span<const coop::BattleFighterState> fighters) {
  const std::size_t enemies = begin.enemyNpcs.size();
  std::vector<std::size_t> rows;
  if (begin.duelRival) {
    return rows;
  }
  for (std::size_t index = 0; index < 1 + enemies + begin.allies.size(); ++index) {
    const bool ranOff = index < fighters.size() && fighters[index].ranOff;
    if (index != own && (index == 0 || index > enemies) && !ranOff) {
      rows.push_back(index);
    }
  }
  return rows;
}

screens::FighterView fighterViewOf(const CoopBattleViewSource& source, std::size_t index,
                                   const screens::NameKeys& names) {
  screens::FighterView view;
  view.id = index;
  if (index < source.begin->species.size()) {
    view.nameKey = names.species(source.begin->species[index]);
  }
  if (index < source.fighters.size()) {
    const coop::BattleFighterState& fighter = source.fighters[index];
    view.hp = fighter.hp;
    view.maxHp = fighter.maxHp;
    view.mp = fighter.mp;
    view.maxMp = fighter.maxMp;
    view.fainted = fighter.down;
    view.hpBarShown = fighter.hpBarShown;
    if (fighter.reviveSeconds > 0) {
      view.reviveSeconds = fighter.reviveSeconds;
    }
    if (const auto status = static_cast<game::battle::StatusEffect>(fighter.status);
        status != game::battle::StatusEffect::None) {
      view.statusKey = std::string{game::battle::statusTextKey(status)};
    }
  }
  return view;
}

std::string moveKeyOf(const CoopBattleViewSource& source, std::size_t fighter, std::size_t slot,
                      const screens::NameKeys& names) {
  const std::vector<coop::BattleMoveIds>& moves = source.begin->moves;
  if (fighter >= moves.size() || slot >= moves[fighter].size() || moves[fighter][slot].empty()) {
    return {};
  }
  return names.move(moves[fighter][slot]);
}

// Mirrors screens' allyOrderKeyOf.
std::string allyOrderKeyOf(const CoopBattleViewSource& source, std::size_t index,
                           const screens::NameKeys& names) {
  if (index >= source.fighters.size()) {
    return {};
  }
  const coop::BattleFighterState& fighter = source.fighters[index];
  if (source.begin->folder) {
    return fighter.order > 0 ? moveKeyOf(source, index, fighter.order - 1U, names)
                             : std::format("battle.stance.{}",
                                           screens::stanceName(
                                               static_cast<game::battle::Stance>(fighter.stance)));
  }
  const auto command = static_cast<Command>(fighter.order);
  if (command == Command::None) {
    return {};
  }
  if (command < Command::Technique1) {
    return screens::commandLabelKey(command);
  }
  return moveKeyOf(source, index,
                   command == Command::Finisher ? game::battle::FinisherSlot
                                                : static_cast<std::size_t>(fighter.order) -
                                                      static_cast<std::size_t>(Command::Technique1),
                   names);
}

screens::CommandEntry commandEntryOf(const CoopBattleViewSource& source, std::size_t own,
                                     unsigned number, const screens::NameKeys& names) {
  const auto command = static_cast<Command>(number);
  screens::CommandEntry entry;
  entry.command = command;
  entry.labelKey = coopOrderLabelKey(command, source.begin->folder);
  entry.current = source.frame->command == number;
  if (command >= Command::Technique1) {
    std::string label =
        moveKeyOf(source, own,
                  command == Command::Finisher ? game::battle::FinisherSlot
                                               : static_cast<std::size_t>(command) -
                                                     static_cast<std::size_t>(Command::Technique1),
                  names);
    if (label.empty() && source.partner != nullptr) {
      label = screens::commandLabelOf(command, *source.partner, names);
    }
    if (!label.empty()) {
      entry.labelKey = std::move(label);
    }
  }
  if (source.partner != nullptr && source.moves != nullptr) {
    entry.icon = screens::commandIconOf(command, *source.partner, *source.moves);
  } else if (command < Command::Technique1) {
    entry.icon = std::format("command-{}", number);
  }
  return entry;
}

// Mirrors screens' battleViewOf for the guest's own partner's Folder plate.
void addFolderOf(screens::BattleView& view, const CoopBattleViewSource& source,
                 const coop::BattleFolderPlate& plate, std::size_t own,
                 const screens::NameKeys& names) {
  const coop::BattleBegin& begin = *source.begin;
  const auto foe = [&](std::optional<std::uint8_t> target) -> const screens::FighterView* {
    if (!target || *target == 0 || *target > begin.enemyNpcs.size()) {
      return nullptr;
    }
    const auto found =
        std::ranges::find(view.fighters, std::size_t{*target}, &screens::FighterView::id);
    return found != view.fighters.end() ? &*found : nullptr;
  };
  const auto foeKey = [&](std::optional<std::uint8_t> target) {
    const screens::FighterView* fighter = foe(target);
    return fighter != nullptr ? fighter->nameKey : std::string{};
  };
  const auto foeTag = [&](std::optional<std::uint8_t> target) {
    const screens::FighterView* fighter = foe(target);
    return fighter != nullptr ? fighter->tag : std::string{};
  };
  const auto moveOf = [&](std::uint8_t slot) { return moveKeyOf(source, own, slot, names); };
  screens::BattleView::Folder folder;
  if (plate.active) {
    folder.moveKey = moveOf(plate.active->slot);
    folder.phase =
        std::string{screens::orderPhaseName(static_cast<game::battle::OrderPhase>(plate.phase))};
    folder.phasePercent = plate.phasePercent;
    folder.activeTargetKey = foeKey(plate.active->target);
    folder.activeTargetTag = foeTag(plate.active->target);
    folder.committed = plate.committed;
  }
  for (const coop::BattleOrderShown& order : plate.queue) {
    folder.queue.push_back(moveOf(order.slot));
    folder.queueTargets.push_back(foeKey(order.target));
    folder.queueTargetTags.push_back(foeTag(order.target));
  }
  folder.targetKey = foeKey(plate.target);
  folder.targetTag = foeTag(plate.target);
  folder.stance = std::string{screens::stanceName(static_cast<game::battle::Stance>(plate.stance))};
  folder.bar = plate.bar;
  folder.barMax = plate.barMax;
  folder.broken = plate.brokenSeconds > 0;
  folder.brokenSeconds = plate.brokenSeconds;
  folder.stanceDelaySeconds = plate.stanceDelaySeconds;
  if (const auto& notice = plate.notice) {
    const auto problem = static_cast<game::battle::OrderProblem>(notice->problem);
    folder.notice.key =
        screens::orderEndKey(static_cast<game::battle::OrderEnd>(notice->end), problem);
    folder.notice.moveKey = moveOf(notice->slot);
    folder.notice.reasonKey = screens::orderProblemKey(problem);
    if (notice->by) {
      folder.notice.byKey = moveOf(*notice->by);
    }
  }
  view.folder = std::move(folder);
  const auto aims = [](const coop::BattleOrderShown& order, std::size_t id) {
    return order.target == id;
  };
  for (screens::FighterView& fighter : view.fighters) {
    fighter.targeted = plate.target == fighter.id && fighter.id != own;
    fighter.queued = fighter.id != own &&
                     ((plate.active && aims(*plate.active, fighter.id)) ||
                      std::ranges::any_of(plate.queue, [&](const coop::BattleOrderShown& order) {
                        return aims(order, fighter.id);
                      }));
  }
}

} // namespace

std::string coopOrderLabelKey(Command command, bool folder) {
  if (folder &&
      game::battle::folderCommandTextKey(command) != game::battle::commandTextKey(command)) {
    return std::string{game::battle::folderCommandTextKey(command)};
  }
  if (std::string key = screens::commandLabelKey(command); !key.empty()) {
    return key;
  }
  switch (command) {
  case Command::Technique1:
    return "battle.command.technique_1";
  case Command::Technique2:
    return "battle.command.technique_2";
  case Command::Technique3:
    return "battle.command.technique_3";
  case Command::Technique4:
    return "battle.command.technique_4";
  case Command::Finisher:
    return "battle.command.finisher";
  default:
    return "battle.command.none";
  }
}

std::size_t coopOwnFighterOf(const coop::BattleBegin& begin, coop::BattleRole role,
                             coop::PlayerId self) {
  // A duel's rival is the battle's one enemy (game::battle::RivalId).
  if (begin.duelRival == self) {
    return 1;
  }
  if (role == coop::BattleRole::Ally) {
    if (const auto ally = std::ranges::find(begin.allies, self); ally != begin.allies.end()) {
      return 1 + begin.enemyNpcs.size() +
             static_cast<std::size_t>(std::distance(begin.allies.begin(), ally));
    }
  }
  return 0;
}

std::vector<std::size_t> coopBeatenNpcsHere(const coop::BattleEnd& end, std::string_view battleMap,
                                            std::string_view here) {
  std::vector<std::size_t> npcs;
  if (battleMap.empty() || battleMap != here) {
    return npcs;
  }
  for (const std::int16_t npc : end.leftMap) {
    if (npc >= 0) {
      npcs.push_back(static_cast<std::size_t>(npc));
    }
  }
  return npcs;
}

bool coopFightersLeftBe(bool running, bool watching, bool duel, bool sameMap) {
  return running && !watching && !duel && sameMap;
}

std::vector<game::field::NpcContact>
coopContactsBesides(std::span<const game::field::NpcContact> contacts,
                    std::span<const std::size_t> fighters, const game::field::FieldNpcs& npcs) {
  std::vector<game::field::NpcContact> free{contacts.begin(), contacts.end()};
  std::erase_if(free, [&](const game::field::NpcContact& contact) {
    const auto slot = npcs.roster().slotOf(contact.entity);
    return slot && std::ranges::contains(fighters, *slot);
  });
  return free;
}

std::optional<std::size_t> coopNextThrowTarget(const coop::BattleBegin& begin,
                                               coop::BattleRole role, coop::PlayerId self,
                                               std::optional<std::size_t> current, int step,
                                               std::span<const coop::BattleFighterState> fighters) {
  const std::vector<std::size_t> rows =
      allyRowsOf(begin, coopOwnFighterOf(begin, role, self), fighters);
  const auto count = static_cast<std::ptrdiff_t>(rows.size()) + 1;
  std::ptrdiff_t at = 0;
  if (current) {
    if (const auto found = std::ranges::find(rows, *current); found != rows.end()) {
      at = std::distance(rows.begin(), found) + 1;
    }
  }
  at = (((at + step) % count) + count) % count;
  return at == 0 ? std::nullopt : std::optional{rows[static_cast<std::size_t>(at - 1)]};
}

screens::BattleView coopBattleViewOf(const CoopBattleViewSource& source,
                                     const screens::NameKeys& names) {
  const coop::BattleBegin& begin = *source.begin;
  const std::size_t enemies = begin.enemyNpcs.size();
  const std::size_t own = coopOwnFighterOf(begin, source.role, source.self);
  screens::BattleView view;
  view.fighters.push_back(fighterViewOf(source, own, names));
  // A duel shows the other duelist's partner as the foe, whichever side this player is.
  const bool duel = begin.duelRival.has_value();
  if (duel) {
    view.fighters.push_back(fighterViewOf(source, own == 0 ? 1 : 0, names));
  }
  std::map<std::string, int> sameSpecies;
  for (std::size_t enemy = 1; enemy <= enemies && enemy < begin.species.size(); ++enemy) {
    ++sameSpecies[begin.species[enemy]];
  }
  std::map<std::string, char> nextTag;
  for (std::size_t enemy = 1; enemy <= enemies && !duel; ++enemy) {
    screens::FighterView fighter = fighterViewOf(source, enemy, names);
    if (enemy < begin.species.size() && sameSpecies[begin.species[enemy]] > 1) {
      char& tag = nextTag.try_emplace(begin.species[enemy], 'A').first->second;
      fighter.tag = std::string(1, tag++);
    }
    view.fighters.push_back(std::move(fighter));
  }
  for (const std::size_t index : allyRowsOf(begin, own, source.fighters)) {
    screens::FighterView& ally = view.allies.emplace_back(fighterViewOf(source, index, names));
    ally.orderKey = allyOrderKeyOf(source, index, names);
    ally.throwTarget = source.throwTarget == index;
  }
  view.reviveSeconds = view.fighters.front().reviveSeconds;
  view.bagOpen = source.bagOpen;
  if (const coop::BattleFrame* frame = source.frame) {
    view.bagAvailable = frame->bagAvailable;
    view.finisher.progress = frame->finisherProgress;
    view.finisher.goal = frame->finisherGoal;
    view.finisher.ready = frame->finisherGoal > 0 && frame->finisherProgress >= frame->finisherGoal;
    view.finisher.charging = frame->finisherCharging;
    if (source.role != coop::BattleRole::Helper) {
      for (const std::uint8_t number : frame->menu) {
        screens::CommandEntry& entry =
            view.menu.emplace_back(commandEntryOf(source, own, number, names));
        entry.available = entry.command != Command::Finisher || view.finisher.ready;
      }
    }
    if (frame->folder) {
      addFolderOf(view, source, *frame->folder, own, names);
    }
  }
  return view;
}

std::int64_t CoopBattleSounds::slotOf(std::int16_t figureSlot) const {
  const auto found = slots.find(figureSlot);
  return found != slots.end() ? found->second : CoopViewPartnerSoundSlot;
}

CoopBattleSounds coopBattleSoundsOf(const game::coop::BattleBegin& begin,
                                    game::coop::PlayerId self) {
  CoopBattleSounds sounds;
  const auto speciesAt = [&begin](std::size_t fighter) {
    return fighter < begin.species.size() ? begin.species[fighter] : std::string{};
  };
  for (std::size_t enemy = 0; enemy < begin.enemyNpcs.size(); ++enemy) {
    sounds.enemies.push_back(speciesAt(enemy + 1));
    sounds.slots[begin.enemyNpcs[enemy]] =
        CoopViewPartnerSoundSlot + 1 + static_cast<std::int64_t>(enemy);
  }
  const auto other = [&](std::int16_t figureSlot, std::size_t fighter) {
    if (sounds.partners.size() >= session::AllySoundSlots) {
      return;
    }
    sounds.slots[figureSlot] =
        session::FirstAllySoundSlot + static_cast<std::int64_t>(sounds.partners.size());
    sounds.partners.push_back(speciesAt(fighter));
  };
  if (begin.starter != self) {
    other(game::coop::PartnerFigureSlot, 0);
  }
  for (std::size_t ally = 0; ally < begin.allies.size(); ++ally) {
    if (begin.allies[ally] != self) {
      other(game::coop::allyFigureSlot(begin.allies[ally]), 1 + begin.enemyNpcs.size() + ally);
    }
  }
  return sounds;
}

std::optional<std::string_view> coopHudPhaseOf(coop::BattlePhase phase) {
  switch (phase) {
  case coop::BattlePhase::Intro:
    return IntroPhase;
  case coop::BattlePhase::Fight:
    return FightPhase;
  case coop::BattlePhase::Victory:
    return VictoryPhase;
  case coop::BattlePhase::End:
  case coop::BattlePhase::Closing:
    break;
  }
  return std::nullopt;
}

std::string_view coopOutcomeName(std::optional<coop::BattleOutcome> outcome) {
  if (!outcome) {
    return {};
  }
  switch (*outcome) {
  case coop::BattleOutcome::Victory:
    return "victory";
  case coop::BattleOutcome::Fled:
    return "fled";
  case coop::BattleOutcome::Defeat:
    return "defeat";
  }
  return {};
}

std::optional<glm::vec2> coopFightCentre(std::span<const coop::BattleFigure> figures) {
  if (figures.empty()) {
    return std::nullopt;
  }
  glm::vec2 sum{0.0F};
  for (const coop::BattleFigure& figure : figures) {
    sum += glm::vec2{static_cast<float>(figure.x), static_cast<float>(figure.z)};
  }
  return sum / static_cast<float>(figures.size());
}

glm::vec2 coopFollowFight(glm::vec2 from, glm::vec2 to, std::uint32_t frames) {
  constexpr float EasePerFrame = 0.1F;
  const float kept = std::pow(1.0F - EasePerFrame, static_cast<float>(frames));
  return to + ((from - to) * kept);
}

} // namespace dwe::app
