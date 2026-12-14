#include <BattleView.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <format>
#include <string>
#include <string_view>

namespace dwe::screens {
namespace {

namespace battle = game::battle;

// BTL_COMMAND_ICON_UVS and BTL_SPECIAL_ICON_UVS: seven icons in each row of BTLCOMND.
constexpr std::int32_t IconsPerRow = 7;

} // namespace

// A technique's or the finisher's entry shows its move's name; the others the original's command
// name.
std::string commandLabelOf(battle::Command command, const battle::Fighter& partner,
                           const NameKeys& names) {
  const auto number = static_cast<std::size_t>(command);
  constexpr auto FirstTechnique = static_cast<std::size_t>(battle::Command::Technique1);
  if (number < FirstTechnique) {
    return commandLabelKey(command);
  }
  const std::size_t slot =
      command == battle::Command::Finisher ? battle::FinisherSlot : number - FirstTechnique;
  const auto& move = partner.moves.at(slot);
  return move ? names.move(*move) : std::string{};
}

// battle_main.c: BTL_setCommandIconUV: a command's own icon, or for a technique the icon of its
// move's special effect.
std::string commandIconOf(battle::Command command, const battle::Fighter& partner,
                          const battle::MoveCatalog& moves) {
  const auto number = static_cast<std::int32_t>(command);
  constexpr auto FirstTechnique = static_cast<std::int32_t>(battle::Command::Technique1);
  if (command == battle::Command::Finisher || command == battle::Command::None) {
    return {};
  }
  if (number < FirstTechnique) {
    return std::format("command-{}", number);
  }
  const auto& move = partner.moves.at(static_cast<std::size_t>(number - FirstTechnique));
  if (!move) {
    return {};
  }
  return std::format("special-{}", std::clamp(moves.at(*move).special, 0, IconsPerRow - 1));
}

std::string commandIconImageOf(battle::Command command, const battle::Fighter& partner,
                               const battle::MoveCatalog& moves,
                               const battle::AffinityRules& affinity) {
  const auto number = static_cast<std::int32_t>(command);
  constexpr auto FirstTechnique = static_cast<std::int32_t>(battle::Command::Technique1);
  constexpr auto LastTechnique = static_cast<std::int32_t>(battle::Command::Finisher) - 1;
  if (number < FirstTechnique || number > LastTechnique) {
    return {};
  }
  const auto& move = partner.moves.at(static_cast<std::size_t>(number - FirstTechnique));
  const ruleset::AddedSpecialty* added =
      move ? battle::addedSpecialtyOf(affinity, moves.at(*move).special) : nullptr;
  return added != nullptr ? added->icon : std::string{};
}

battle::StatusEffect shownStatusOf(const battle::StatusState& status) {
  if (status.flattened) {
    return battle::StatusEffect::Flatten;
  }
  if (status.stunned) {
    return battle::StatusEffect::Stun;
  }
  if (status.confused) {
    return battle::StatusEffect::Confusion;
  }
  return status.poisoned ? battle::StatusEffect::Poison : battle::StatusEffect::None;
}

std::string_view stanceName(battle::Stance stance) {
  switch (stance) {
  case battle::Stance::Aggressive:
    break;
  case battle::Stance::Hold:
    return "hold";
  case battle::Stance::Distance:
    return "distance";
  case battle::Stance::Guard:
    return "guard";
  }
  return "aggressive";
}

std::string_view orderPhaseName(battle::OrderPhase phase) {
  switch (phase) {
  case battle::OrderPhase::Idle:
    break;
  case battle::OrderPhase::Processing:
    return "processing";
  case battle::OrderPhase::Positioning:
    return "positioning";
  case battle::OrderPhase::Preparing:
    return "preparing";
  case battle::OrderPhase::Executing:
    return "executing";
  case battle::OrderPhase::Recovering:
    return "recovering";
  }
  return {};
}

std::string orderProblemKey(battle::OrderProblem problem) {
  switch (problem) {
  case battle::OrderProblem::None:
  case battle::OrderProblem::ByTrainer:
    break;
  case battle::OrderProblem::EmptySlot:
    return "battle.folder.problem.empty_slot";
  case battle::OrderProblem::NotEnoughMp:
    return "battle.folder.problem.not_enough_mp";
  case battle::OrderProblem::FinisherNotReady:
    return "battle.folder.problem.finisher_not_ready";
  case battle::OrderProblem::NoTarget:
    return "battle.folder.problem.no_target";
  case battle::OrderProblem::TargetGone:
    return "battle.folder.problem.target_gone";
  case battle::OrderProblem::Unreachable:
    return "battle.folder.problem.unreachable";
  case battle::OrderProblem::Stunned:
    return "battle.folder.problem.stunned";
  }
  return {};
}

std::string orderEndKey(battle::OrderEnd end, battle::OrderProblem problem) {
  switch (end) {
  case battle::OrderEnd::Done:
    break;
  case battle::OrderEnd::Interrupted:
    return "battle.folder.end.interrupted";
  case battle::OrderEnd::Invalid:
    return "battle.folder.end.invalid";
  case battle::OrderEnd::Cancelled:
    return problem == battle::OrderProblem::ByTrainer ? "battle.folder.end.annulled"
                                                      : "battle.folder.end.cancelled";
  case battle::OrderEnd::Replaced:
    return "battle.folder.end.replaced";
  }
  return {};
}

} // namespace dwe::screens
