#pragma once

#include <CoopMessages.hpp>

namespace dwe::game::coop {

// The rules between fields that netplay.yaml cannot say; the codec checks them after its own.
[[nodiscard]] bool valid(const Welcome& welcome);
[[nodiscard]] bool valid(const ViewState& view);
[[nodiscard]] bool valid(const ProfileChunk& chunk);
[[nodiscard]] bool valid(const BattleBegin& begin);
[[nodiscard]] bool valid(const BattleAction& action);
[[nodiscard]] bool valid(const Roster& roster);
[[nodiscard]] bool valid(const WorldEdit& edit);
[[nodiscard]] bool valid(const LeadNpcs& npcs);
[[nodiscard]] bool valid(const WorldSync& sync);
[[nodiscard]] bool valid(const ItemClaim& claim);
[[nodiscard]] bool valid(const PoopPiles& piles);
[[nodiscard]] bool valid(const PileAsk& ask);
[[nodiscard]] bool valid(const PileAnswer& answer);
[[nodiscard]] bool valid(const DuelAnswer& answer);
[[nodiscard]] bool valid(const Lobby& lobby);

} // namespace dwe::game::coop
