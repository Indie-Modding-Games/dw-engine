#pragma once

#include <ScreenSettings.hpp>

#include <string_view>

#include "CardDuelLook.hpp"
#include "CardDuelTable.hpp"

namespace dwe::app {

inline constexpr std::string_view CardDuelRevision = "card_duel.revision";

// The card_duel document's settings (card_duel.*; apps/docs/modules/game/card_duel.md): the view,
// the board seen from the player's side, the hand with what each card can do, the stage of the
// turn and its button, the page shown, the question, the menu, the card panel and the deck view.
[[nodiscard]] screens::ScreenSettings cardDuelSettings(const CardDuelTable& table,
                                                       const CardDuelLook& look);

[[nodiscard]] std::string_view cardDuelStageName(CardDuelStage stage);
[[nodiscard]] std::string_view cardDuelStepName(game::card_duel::Phase phase);
[[nodiscard]] std::string_view cardDuelNoteName(CardDuelNoteKind kind);
[[nodiscard]] std::string_view cardDuelUseName(CardDuelUse use);
[[nodiscard]] std::string_view cardDuelGoalName(CardDuelGoal goal);

} // namespace dwe::app
