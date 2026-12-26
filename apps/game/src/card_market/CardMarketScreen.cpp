#include "CardMarketScreen.hpp"

#include <AssetId.hpp>
#include <CoreLog.hpp>
#include <MapTable.hpp>
#include <NameKeys.hpp>
#include <VirtualFileSystem.hpp>

#include <algorithm>
#include <iterator>
#include <string>
#include <vector>

#include "MarketCards.hpp"
#include "card_deck/CardDeckScreen.hpp"
#include "common.hpp"

namespace dwe::app {
namespace {

constexpr std::string_view PackArtFolder = "duel/pack/";
constexpr std::string_view PackArtSample = "duel/pack/fire_front";

} // namespace

CardMarketScreen::CardMarketScreen(CardMarketScreenDesc desc)
    : StoryShopScreen({session::StoryScreen::CardMarket}), desc_{desc},
      menu_{desc.market, desc.originals} {}

void CardMarketScreen::open(const StoryShopKeeper& keeper) {
  session::CardMarket* market = desc_.market;
  if (market == nullptr || !market->active()) {
    return;
  }
  const bool found = keeper.scriptId == session::UnnamedCardMarket
                         ? market->openAt(keeper.mapId) || market->open(0)
                         : market->open(static_cast<std::int32_t>(keeper.scriptId));
  if (!found) {
    core::logWarning("[card_market] no shop {} on map '{}'", keeper.scriptId, keeper.mapId);
    return;
  }
  const bool builds = desc_.decks != nullptr && desc_.decks->rulebook().has_value();
  const game::card_duel::DeckShelf* decks = builds ? &desc_.decks->shelf() : nullptr;
  sources_ = {.data = desc_.duels->data(),
              .originals = desc_.originals,
              .decks = decks,
              .species = species(),
              .look = cardDuelLook(*desc_.files, *desc_.duels->data()),
              .place = {},
              .packArt = {},
              .odds = {}};
  if (const auto sample = assets::AssetId::parse(PackArtSample);
      sample && desc_.files->resolve(*sample) != nullptr) {
    sources_.packArt = "/" + std::string{PackArtFolder};
  }
  if (const auto maps = assets::loadMapTable(*desc_.files); maps) {
    sources_.place = screens::mapNameKeyOf(*maps, keeper.mapId);
  }
  std::ranges::transform(market->rules().rolls, std::back_inserter(sources_.odds),
                         game::card_market::longRunOdds);
  menu_.open(static_cast<session::CardMarketTab>(keeper.second));
  core::logInfo("[card_market] shop {} opened on map '{}'", market->shop()->id, keeper.mapId);
  publish();
  desc_.ui->show(CardMarketDocument, true);
}

void CardMarketScreen::press(const input::InputState& input) {
  if (active()) {
    menu_.tick(TickSeconds, input.isDown("confirm"));
  }
}

void CardMarketScreen::act(std::string_view action) {
  // The builder, open over the shop, has the buttons.
  if (!active() || (desc_.builder != nullptr && desc_.builder->active())) {
    return;
  }
  if (action == "deck") {
    putInDeck();
    return;
  }
  menu_.act(action);
  if (!active()) {
    desc_.ui->hide(CardMarketDocument);
    desc_.market->close();
  }
}

void CardMarketScreen::putInDeck() {
  const MarketView listed = menu_.page().listed();
  if (sources_.decks == nullptr || (listed != MarketView::Opened && listed != MarketView::Haul)) {
    return;
  }
  const std::vector<ShownCard> cards = listedCards(menu_);
  const std::size_t chosen = menu_.page().card;
  if (chosen >= cards.size() || cards[chosen].original || cards[chosen].card < 0) {
    return;
  }
  const auto card = static_cast<game::card_duel::CardId>(cards[chosen].card);
  game::card_duel::DeckShelf& shelf = desc_.decks->shelf();
  game::card_duel::CardCounts& deck = *shelf.cards(shelf.inUse());
  if (const auto book = desc_.decks->rulebook(); book && book->checkAdd(deck, card).ok()) {
    ++deck[card];
    desc_.decks->keep();
    menu_.tell(MarketNote::InDeck);
  } else if (desc_.builder != nullptr) {
    desc_.builder->open(*desc_.decks, *desc_.files, card);
  }
}

void CardMarketScreen::publish() const {
  screens::publish(*desc_.ui, cardMarketSettings(menu_, sources_), CardMarketRevision);
}

} // namespace dwe::app
