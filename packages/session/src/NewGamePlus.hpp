#pragma once

#include <CoreError.hpp>
#include <GameSession.hpp>
#include <GameSystems.hpp>
#include <InventoryCards.hpp>
#include <SaveFile.hpp>
#include <SaveSlots.hpp>
#include <SessionRecords.hpp>
#include <SessionRules.hpp>

#include <cstdint>
#include <optional>
#include <set>
#include <string>
#include <vector>

namespace dwe::session {

// What a New Game+ keeps from a cleared playthrough (apps/docs/modules/apps/game.md, «New Game+»).
struct NewGamePlusCarry {
  std::set<std::int32_t> raised;
  std::vector<std::int32_t> medals;
  std::optional<game::inventory::CardCollection> cards;
  std::vector<std::string> learned;
  std::int32_t tamerLevel = 0;
  TamerLook look;
};

// Whether a save was written after the ending.
[[nodiscard]] bool savedCleared(const game::save::SaveFile& file);
// The learned moves of both, sorted and without repeats.
[[nodiscard]] std::vector<std::string> mergedLearned(std::vector<std::string> kept,
                                                     const std::vector<std::string>& carried);

[[nodiscard]] NewGamePlusCarry captureCarry(const GameSession& session, const GameSystems& systems);
// The carry without what the ruleset's plus_keeps leaves out.
[[nodiscard]] NewGamePlusCarry keptCarry(NewGamePlusCarry carry, const NewGamePlusKeeps& keeps);
core::Result<void> applyCarry(GameSession& session, const GameSystems& systems,
                              const NewGamePlusCarry& carry);
// Loads the cleared save `from`, keeps its carry, then starts the new game with it.
core::Result<void> startNewGamePlus(GameSession& session, const GameSystems& systems,
                                    game::save::SlotId from, const NewGameChoice& choice);

} // namespace dwe::session
