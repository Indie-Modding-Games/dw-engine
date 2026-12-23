#include "MarketCards.hpp"

#include <CardMarketAlbum.hpp>

#include <algorithm>
#include <cstddef>
#include <iterator>
#include <optional>

#include "CardMarketMenu.hpp"

namespace dwe::app {
namespace {

namespace market = game::card_market;
using market::CardId;
using market::Rarity;

ShownCard duelCard(const session::CardMarket& shop, CardId card) {
  const auto rarity = shop.rules().rarityOf(card);
  const auto& shiny = shop.collection().state().shiny;
  return {.card = card,
          .original = false,
          .rarity = rarity.value_or(Rarity::C),
          .copies = market::copiesOf(shop.collection().owned(), card),
          .count = 0,
          .bits = 0,
          .isNew = false,
          .shiny = shiny.contains(card),
          .featured = false,
          .marked = false};
}

ShownCard openedCard(const session::MarketCard& card, bool original) {
  return {.card = card.card,
          .original = original,
          .rarity = card.rarity,
          .copies = card.copies,
          .count = 1,
          .bits = 0,
          .isNew = card.isNew,
          .shiny = card.shiny,
          .featured = card.featured,
          .marked = true};
}

bool isOriginal(const CardMarketMenu& menu) {
  return menu.market().rules().packs.at(menu.page().purchase->pack).original;
}

std::vector<ShownCard> featuredCard(const CardMarketMenu& menu) {
  const session::CardMarket& shop = menu.market();
  const market::PackDef& pack = shop.rules().packs.at(shop.shop()->packs.at(menu.page().pack).pack);
  if (pack.sets.size() != 1) {
    return {};
  }
  const std::size_t set = pack.sets.front();
  const auto card = shop.roller().featured(set, shop.collection().setRecord(set).counters);
  return card ? std::vector{duelCard(shop, *card)} : std::vector<ShownCard>{};
}

// The cards still face down say only their rarity's light.
std::vector<ShownCard> openingCards(const CardMarketMenu& menu) {
  std::vector<ShownCard> cards;
  const CardPackOpening& opening = menu.opening();
  for (std::size_t index = 0; index < opening.cards().size(); ++index) {
    ShownCard card = openedCard(opening.cards()[index], isOriginal(menu));
    if (!opening.show().turned.at(index)) {
      card = {.card = -1, .rarity = card.rarity};
    }
    cards.push_back(card);
  }
  return cards;
}

// The different cards of an order, the best first, and the box's own at the end.
std::vector<ShownCard> haulCards(const CardMarketMenu& menu) {
  std::vector<ShownCard> cards;
  const bool original = isOriginal(menu);
  for (const auto& pack : menu.page().purchase->packs) {
    for (const session::MarketCard& card : pack) {
      const auto found = std::ranges::find(cards, card.card, &ShownCard::card);
      if (found == cards.end()) {
        cards.push_back(openedCard(card, original));
        continue;
      }
      ++found->count;
      found->copies = std::max(found->copies, card.copies);
      found->shiny = found->shiny || card.shiny;
      found->featured = found->featured || card.featured;
    }
  }
  std::ranges::stable_sort(cards, std::ranges::greater{}, &ShownCard::rarity);
  if (menu.page().purchase->boxCard) {
    cards.push_back(openedCard(*menu.page().purchase->boxCard, false));
  }
  return cards;
}

std::vector<ShownCard> spareCards(const CardMarketMenu& menu) {
  std::vector<ShownCard> cards;
  const CardSpares& spares = menu.spares();
  const auto& rows = spares.rows();
  for (std::size_t row = spares.top();
       row < std::min(rows.size(), spares.top() + CardSpares::Shown); ++row) {
    const SpareRow& spare = rows[row];
    cards.push_back({.card = spare.card,
                     .original = spare.original,
                     .rarity = spare.rarity,
                     .copies = spare.copies,
                     .count = spare.count,
                     .bits = spare.bits,
                     .isNew = false,
                     .shiny = false,
                     .featured = false,
                     .marked = spare.marked});
  }
  return cards;
}

std::vector<ShownCard> albumCards(const CardMarketMenu& menu) {
  std::vector<ShownCard> cards;
  const session::CardMarket& shop = menu.market();
  const market::CardSet& set = shop.rules().sets.at(menu.page().album.set);
  for (std::size_t rarity = market::Rarities; rarity-- > 0;) {
    for (const CardId card : set.cards.at(rarity)) {
      ShownCard shown = duelCard(shop, card);
      if (!menu.page().album.missing || shown.copies == 0) {
        cards.push_back(shown);
      }
    }
  }
  return cards;
}

} // namespace

std::vector<ShownCard> listedCards(const CardMarketMenu& menu) {
  switch (menu.page().listed()) {
  case MarketView::Buy:
  case MarketView::Pack:
  case MarketView::Odds:
    return featuredCard(menu);
  case MarketView::Opening:
    return openingCards(menu);
  case MarketView::Opened: {
    std::vector<ShownCard> cards;
    std::ranges::transform(
        menu.page().purchase->packs.front(), std::back_inserter(cards),
        [&menu](const session::MarketCard& card) { return openedCard(card, isOriginal(menu)); });
    return cards;
  }
  case MarketView::Haul:
    return haulCards(menu);
  case MarketView::Sell:
    return spareCards(menu);
  case MarketView::Album:
    return albumCards(menu);
  case MarketView::Closed:
  case MarketView::Card:
  case MarketView::Complete:
    return {};
  }
  return {};
}

std::vector<ShownCard> shownCards(const CardMarketMenu& menu) {
  std::vector<ShownCard> cards = listedCards(menu);
  if (menu.page().view != MarketView::Card) {
    return cards;
  }
  return menu.page().card < cards.size() ? std::vector{cards[menu.page().card]}
                                         : std::vector<ShownCard>{};
}

} // namespace dwe::app
