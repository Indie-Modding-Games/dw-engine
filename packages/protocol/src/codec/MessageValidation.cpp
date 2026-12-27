#include "codec/MessageValidation.hpp"

#include <CoopProtocol.hpp>

#include <algorithm>
#include <utility>

namespace dwe::game::coop {

namespace {

bool hasHost(const auto& entries) {
  return std::ranges::any_of(entries, [](const auto& entry) { return entry.id == HostPlayerId; });
}

bool validDuel(const BattleBegin& begin, PlayerId rival) {
  return validPlayer(rival) && rival != begin.starter && begin.allies.empty() &&
         begin.enemyNpcs == std::vector{allyFigureSlot(rival)};
}

bool validValue(const BattleAction& action) {
  switch (action.kind) {
  case BattleActionKind::Command:
    return action.value > 0 && action.value <= LastBattleCommand;
  case BattleActionKind::ThrowItem:
    return !action.item.empty() && action.item.size() <= MaxBattleText && action.value >= 0 &&
           std::cmp_less_equal(action.value, MaxBattleFighters);
  case BattleActionKind::Order:
    return action.value >= 0 &&
           action.value < battleOrderValue(0, static_cast<std::int32_t>(MaxBattleFighters) + 1);
  case BattleActionKind::Stance:
    return action.value >= 0 && action.value <= LastStance;
  default:
    return true;
  }
}

} // namespace

bool valid(const Welcome& welcome) {
  return welcome.accepted
             ? validGuest(welcome.assignedPlayer) && welcome.reason == RejectReason::None
             : welcome.reason != RejectReason::None;
}

bool valid(const ViewState& view) {
  return view.left < view.right && view.top < view.bottom &&
         view.right - view.left <= MaxViewCoordinate && view.bottom - view.top <= MaxViewCoordinate;
}

bool valid(const ProfileChunk& chunk) {
  return chunk.index < chunk.count;
}

bool valid(const BattleBegin& begin) {
  const bool slotsFit =
      begin.duelRival
          ? validDuel(begin, *begin.duelRival)
          : std::ranges::all_of(begin.enemyNpcs, [](std::int16_t slot) { return slot >= 0; });
  return slotsFit && begin.species.size() == begin.enemyNpcs.size() + 1 + begin.allies.size() &&
         (begin.moves.empty() || begin.moves.size() == begin.species.size()) &&
         (begin.starter != HostPlayerId) == (begin.ask != 0) &&
         std::ranges::none_of(begin.allies, [&](PlayerId ally) { return ally == begin.starter; });
}

bool valid(const BattleAction& action) {
  return validValue(action);
}

bool valid(const Roster& roster) {
  return hasHost(roster.players);
}

bool valid(const WorldEdit& edit) {
  switch (edit.kind) {
  case WorldEditKind::Trigger:
    return edit.key >= 0 && (edit.value == 0 || edit.value == 1);
  case WorldEditKind::MapBlock:
    return edit.width > 0 && edit.height > 0;
  case WorldEditKind::MapFigure:
  case WorldEditKind::MapFiguresAsk:
    return true;
  default:
    return edit.key >= 0;
  }
}

bool valid(const LeadNpcs& npcs) {
  return std::ranges::all_of(npcs.npcs, [](const EntityState& npc) {
    return npc.role == EntityRole::Npc && npc.networkId >= NpcNetworkBase;
  });
}

bool valid(const WorldSync& sync) {
  return sync.part < sync.parts;
}

bool valid(const ItemClaim& claim) {
  return claim.kind != ClaimKind::GroundItem || claim.id != 0;
}

bool valid(const PoopPiles& piles) {
  return !piles.mapId.empty() || (piles.restart && piles.piles.empty());
}

bool valid(const PileAsk& ask) {
  return ask.action != PileAction::Leave || ask.size > 0;
}

bool valid(const PileAnswer& answer) {
  return !answer.granted || answer.size > 0;
}

bool valid(const DuelAnswer& answer) {
  return answer.reason == DuelOutcome::Refused ||
         (answer.reason >= DuelOutcome::Battling && answer.reason <= DuelOutcome::Species);
}

bool valid(const Lobby& lobby) {
  return lobby.seats.size() <= lobby.capacity && hasHost(lobby.seats);
}

} // namespace dwe::game::coop
