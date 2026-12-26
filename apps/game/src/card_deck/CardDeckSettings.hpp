#pragma once

#include <ScreenSettings.hpp>

#include <string_view>

#include "card_duel/CardDuelLook.hpp"

namespace dwe::app {

class CardDeckMenu;

inline constexpr std::string_view CardDeckRevision = "card_deck.revision";

// The deck builder as the card_deck document reads it
// (packages/content/packs/ui/contract/card_deck.yaml).
[[nodiscard]] screens::ScreenSettings cardDeckSettings(const CardDeckMenu& menu,
                                                       const CardDuelLook& look);

} // namespace dwe::app
