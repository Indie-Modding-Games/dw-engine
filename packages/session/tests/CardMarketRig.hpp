#pragma once

#include <CardDecks.hpp>
#include <CardMarket.hpp>
#include <CardShop.hpp>
#include <CardTable.hpp>
#include <CardsAdapter.hpp>
#include <GameSession.hpp>
#include <InventoryAdapter.hpp>

#include <doctest/doctest.h>

#include <cstddef>
#include <cstdint>
#include <format>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "CardPackRig.hpp"
#include "adapter_fixture.hpp"
#include "session_fixture.hpp"

namespace dwe::session::testing {

inline constexpr std::int32_t CardMarketAnswer = 254;
inline constexpr std::int32_t CardMarketTown = 0;
inline constexpr std::int32_t ListedCards = 64;

// Sixty-six made-up cards in the shape of the original's table: the first and the last are rarity
// 5, which no pack gives, and the rest go from rarity 0 to rarity 4.
inline std::string originalLikeTable() {
  std::string text = "prices: [500, 300, 200, 100, 50, 10]\ncards:\n";
  for (std::int32_t card = 0; card < ListedCards + 2; ++card) {
    const std::int32_t rarity = card == 0 || card > ListedCards ? 5 : (card - 1) * 5 / ListedCards;
    text += std::format("- {{index: {}, digimon: \"kabu\", sprite_id: {}, merit_value: 1}}\n", card,
                        rarity);
  }
  return text;
}

struct CardMarketRig {
  TestPacks packs{{"data/cards.yaml", originalLikeTable()}};
  CardPack cardPack;
  CardSystems systems;
  CardsAdapter* cards = nullptr;
  CardShop* cardShop = nullptr;
  CardDecks* decks = nullptr;
  CardMarket* market = nullptr;
  std::unique_ptr<GameSession> session;

  explicit CardMarketRig(bool withCardPack = true, std::uint64_t seed = 3, bool withDecks = false)
      : cardPack{withCardPack} {
    std::vector<std::unique_ptr<SessionSystem>> playing;
    systems = addCardSystems(playing, packs, cardPack);
    auto table = assets::parseCardTable(originalLikeTable());
    REQUIRE_MESSAGE(table.has_value(), errorOf(table));
    cards =
        adopt(playing, std::make_unique<CardsAdapter>(*systems.story, std::move(*table), nullptr));
    cardShop = adopt(playing,
                     std::make_unique<CardShop>(CardShopDesc{
                         .files = &packs.files(), .cards = cards, .inventory = systems.inventory}));
    if (withDecks) {
      decks = adopt(playing, std::make_unique<CardDecks>(systems.duels));
    }
    market =
        adopt(playing, std::make_unique<CardMarket>(CardMarketDesc{.duels = systems.duels,
                                                                   .cards = cards,
                                                                   .inventory = systems.inventory,
                                                                   .decks = decks}));
    cardShop->packs().setAlwaysNew([shops = market] { return shops->alwaysNewOriginals(); });
    session = newGameWith(packs, std::move(playing), nullptr, seed);
    setMoney(100000);
  }

  void setMoney(std::int32_t money) const {
    auto& bag = systems.inventory->inventory();
    bag.spendMoney(bag.money());
    bag.addMoney(money);
  }
  [[nodiscard]] std::int32_t money() const { return market->counter().money(); }
  [[nodiscard]] game::card_market::ShopPack offer(std::int32_t shop, std::size_t slot) const {
    REQUIRE(market->open(shop));
    return market->shop()->packs.at(slot);
  }
  // Enough days for every shelf to be full again.
  void restock() const { market->shelves().startNewDays(market->rules().shelf.value().size); }
  [[nodiscard]] std::int32_t copiesOwned() const {
    std::int32_t copies = 0;
    for (const auto& [card, count] : market->collection().owned()) {
      copies += count;
    }
    return copies;
  }
};

} // namespace dwe::session::testing
