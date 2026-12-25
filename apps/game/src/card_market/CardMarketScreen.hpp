#pragma once

#include <CardDecks.hpp>
#include <CardDuelAdapter.hpp>
#include <CardMarket.hpp>
#include <CardShop.hpp>
#include <InputState.hpp>
#include <Ui.hpp>

#include <string_view>

#include "CardMarketMenu.hpp"
#include "CardMarketSettings.hpp"
#include "core/ui/ActionMenuRoutes.hpp"
#include "shop/shops/StoryShopScreen.hpp"

namespace dwe::assets {
class VirtualFileSystem;
}

namespace dwe::app {

class CardDeckScreen;

inline constexpr std::string_view CardMarketDocument = "card_market";

struct CardMarketScreenDesc {
  // They must outlive the screen; without a market the story's shops of packs close at once.
  session::CardMarket* market = nullptr;
  session::CardShop* originals = nullptr;
  session::CardDuelAdapter* duels = nullptr;
  // The save's decks and their builder, for the cards of an opened pack; optional.
  session::DeckDesk* decks = nullptr;
  CardDeckScreen* builder = nullptr;
  const assets::VirtualFileSystem* files = nullptr;
  ui::Ui* ui = nullptr;
};

// The shop of card packs the story opens (routine 267), on the card_market document. The operand is
// the shop's number, or UnnamedCardMarket for the one of the map.
class CardMarketScreen
    : public StoryShopScreen,
      public ActionMenuRoutes<CardMarketScreen, contract::CommandId::CardMarketAction> {
public:
  explicit CardMarketScreen(CardMarketScreenDesc desc);

  [[nodiscard]] bool active() const override { return menu_.page().view != MarketView::Closed; }
  void act(std::string_view action);
  // Once per engine tick: holding the confirm button opens the packs one after another.
  void press(const input::InputState& input) override;

private:
  void open(const StoryShopKeeper& keeper) override;
  void publish() const override;
  // The chosen card of what was opened goes into the deck in use; one that does not fit opens the
  // builder on it.
  void putInDeck();

  CardMarketScreenDesc desc_;
  CardMarketMenu menu_;
  CardMarketSources sources_;
};

} // namespace dwe::app
