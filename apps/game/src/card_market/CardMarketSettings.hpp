#pragma once

#include <CardMarketPacks.hpp>
#include <DigimonTable.hpp>
#include <ScreenSettings.hpp>

#include <string>
#include <string_view>
#include <vector>

#include "card_duel/CardDuelLook.hpp"

namespace dwe::session {
class CardShop;
}

namespace dwe::game::card_duel {
class CardDuelData;
class DeckShelf;
} // namespace dwe::game::card_duel

namespace dwe::app {

class CardMarketMenu;

inline constexpr std::string_view CardMarketRevision = "card_market.revision";

// What the menu's settings read besides the menu itself, gathered when a shop opens.
struct CardMarketSources {
  const game::card_duel::CardDuelData* data = nullptr;
  const session::CardShop* originals = nullptr;
  // The save's decks; none when a deck cannot be built.
  const game::card_duel::DeckShelf* decks = nullptr;
  const assets::DigimonTable* species = nullptr;
  CardDuelLook look;
  // The text key of the name of the shop's map; empty without one.
  std::string place;
  // The folder of the packs' pictures; empty without one.
  std::string packArt;
  // By roll.
  std::vector<game::card_market::LongRunOdds> odds;
};

// The menu as the card_market document reads it
// (packages/content/packs/ui/contract/card_market.yaml).
[[nodiscard]] screens::ScreenSettings cardMarketSettings(const CardMarketMenu& menu,
                                                         const CardMarketSources& sources);

} // namespace dwe::app
