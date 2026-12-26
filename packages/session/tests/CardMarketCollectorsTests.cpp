#include <CardDecks.hpp>
#include <CardDuelAdapter.hpp>
#include <CardMarket.hpp>
#include <CoreYaml.hpp>
#include <GameSession.hpp>
#include <StoryAdapter.hpp>
#include <StoryScenes.hpp>

#include <doctest/doctest.h>

#include <array>
#include <cstddef>
#include <cstdint>

#include "CardMarketRig.hpp"
#include "CardMarketScenes.hpp"
#include "SessionRig.hpp"
#include "session_fixture.hpp"

namespace {

namespace market = dwe::game::card_market;
namespace session = dwe::session;
using session::CollectorOffer;
using session::testing::errorOf;
using session::testing::marketScenes;
using session::testing::session_rig::throughText;
using Market = session::testing::CardMarketRig;

// The collectors of the original's rules, by the number of their script.
constexpr std::int32_t Buyer = 121;
constexpr std::int32_t Trio = 138;
constexpr std::int32_t Swapper = 159;
constexpr market::CardId BuyersCard = 18;
constexpr std::array<market::CardId, 3> TriosCards{166, 167, 115};
constexpr market::CardId SwapperTakes = 154;
constexpr market::CardId SwapperGives = 150;
constexpr std::uint64_t Seed = 3;

void give(const Market& game, market::CardId card, int copies) {
  for (int copy = 0; copy < copies; ++copy) {
    REQUIRE(game.systems.duels->record().addCard(card));
  }
}

std::int32_t held(const Market& game, market::CardId card) {
  return market::copiesOf(game.market->collection().owned(), card);
}

CollectorOffer offerOf(const Market& game, std::int32_t collector) {
  return game.market->collectors().offer(collector);
}

std::int64_t answered(const Market& game, std::int64_t routine, std::int32_t collector) {
  auto scenes = marketScenes(game, collector);
  REQUIRE(scenes->routines.call(routine).has_value());
  return game.systems.story->state()
      .variable(session::testing::CardMarketAnswer)
      .value_or(std::int64_t{-1});
}

} // namespace

TEST_CASE("a collector pays for a spare duel card, never for the last copy, and once a day") {
  const Market game;
  auto& collectors = game.market->collectors();
  const std::int32_t money = game.money();
  CHECK(offerOf(game, Buyer) == CollectorOffer::Nothing);
  give(game, BuyersCard, 1);
  CHECK(offerOf(game, Buyer) == CollectorOffer::Needed);
  CHECK_FALSE(collectors.trade(Buyer));
  CHECK(held(game, BuyersCard) == 1);
  CHECK(game.money() == money);

  give(game, BuyersCard, 2);
  CHECK(offerOf(game, Buyer) == CollectorOffer::Ready);
  CHECK(collectors.trade(Buyer));
  CHECK(held(game, BuyersCard) == 2);
  CHECK(game.money() == money + 1500);

  CHECK(offerOf(game, Buyer) == CollectorOffer::Later);
  CHECK_FALSE(collectors.trade(Buyer));
  CHECK(game.money() == money + 1500);
  collectors.startNewDays(1);
  CHECK(collectors.trade(Buyer));
  CHECK(held(game, BuyersCard) == 1);
}

TEST_CASE("a collector leaves the copies of the deck that has the most") {
  const Market game{true, Seed, true};
  auto& shelf = game.decks->shelf();
  const auto book = game.decks->rulebook();
  REQUIRE(book.has_value());
  const auto spareDeck = shelf.add({}, book->rules());
  REQUIRE(spareDeck.has_value());
  REQUIRE(spareDeck != shelf.inUse());
  (*shelf.cards(*spareDeck))[BuyersCard] = 3;
  give(game, BuyersCard, 3 - held(game, BuyersCard));
  CHECK(offerOf(game, Buyer) == CollectorOffer::Needed);
  give(game, BuyersCard, 1);
  CHECK(offerOf(game, Buyer) == CollectorOffer::Ready);
  CHECK(game.market->collectors().trade(Buyer));
  CHECK(held(game, BuyersCard) == 3);
}

TEST_CASE("a collector leaves the copies of the deck the duels play") {
  const Market game;
  auto& duels = game.systems.duels->record();
  session::CardDuelDeck deck{};
  deck.at(0) = BuyersCard;
  deck.at(1) = BuyersCard;
  duels.setDeck(deck);
  give(game, BuyersCard, 2);
  CHECK(offerOf(game, Buyer) == CollectorOffer::Needed);
  give(game, BuyersCard, 1);
  CHECK(offerOf(game, Buyer) == CollectorOffer::Ready);
}

TEST_CASE("the collector of three cards takes one of each and waits a week") {
  const Market game;
  auto& collectors = game.market->collectors();
  const std::int32_t money = game.money();
  give(game, TriosCards[0], 3);
  give(game, TriosCards[1], 3);
  CHECK(offerOf(game, Trio) == CollectorOffer::Nothing);
  give(game, TriosCards[2], 1);
  CHECK(offerOf(game, Trio) == CollectorOffer::Needed);
  give(game, TriosCards[2], 2);
  REQUIRE(collectors.trade(Trio));
  for (const market::CardId card : TriosCards) {
    CHECK(held(game, card) == 2);
  }
  // The script gives the prize.
  CHECK(game.money() == money);
  collectors.startNewDays(6);
  CHECK(offerOf(game, Trio) == CollectorOffer::Later);
  collectors.startNewDays(1);
  CHECK(offerOf(game, Trio) == CollectorOffer::Ready);
}

TEST_CASE("the collector who swaps gives its card, as often as the player likes") {
  const Market game;
  auto& collectors = game.market->collectors();
  give(game, SwapperTakes, 4);
  REQUIRE(collectors.trade(Swapper));
  REQUIRE(collectors.trade(Swapper));
  CHECK(held(game, SwapperTakes) == 2);
  CHECK(held(game, SwapperGives) == 2);
  give(game, SwapperGives, session::CardDuelRecord::MaxCopies - 2);
  CHECK(offerOf(game, Swapper) == CollectorOffer::Full);
  CHECK_FALSE(collectors.trade(Swapper));
  CHECK(held(game, SwapperTakes) == 2);
}

TEST_CASE("no collector takes duel cards without the card pack or with the shops off") {
  const Market none{false};
  const Market off;
  give(off, BuyersCard, 5);
  off.market->setEnabled(false);
  for (const Market* game : {&none, &off}) {
    CHECK(offerOf(*game, Buyer) == CollectorOffer::Nothing);
    CHECK_FALSE(game->market->collectors().trade(Buyer));
  }
  CHECK(held(off, BuyersCard) == 5);
  const Market on;
  CHECK(offerOf(on, 1) == CollectorOffer::Nothing);
}

TEST_CASE("a collector's wait goes through a save, and a save from before has none") {
  const Market game;
  give(game, BuyersCard, 4);
  const auto before = game.session->saves().saveFile();
  REQUIRE_MESSAGE(before.has_value(), errorOf(before));
  REQUIRE(game.market->collectors().trade(Buyer));
  const auto after = game.session->saves().saveFile();
  REQUIRE_MESSAGE(after.has_value(), errorOf(after));

  const Market loaded;
  REQUIRE(loaded.session->saves().loadFile(throughText(*after)).has_value());
  CHECK(offerOf(loaded, Buyer) == CollectorOffer::Later);
  CHECK(held(loaded, BuyersCard) == 3);
  REQUIRE(loaded.session->saves().loadFile(throughText(*before)).has_value());
  CHECK(offerOf(loaded, Buyer) == CollectorOffer::Ready);
}

TEST_CASE("the story asks what can be handed in with routine 268 and hands it in with 269") {
  const Market game;
  CHECK(answered(game, session::CollectorOfferRoutine, Buyer) == 1);
  CHECK(answered(game, session::CollectorTradeRoutine, Buyer) == 0);
  give(game, BuyersCard, 1);
  CHECK(answered(game, session::CollectorOfferRoutine, Buyer) == 3);
  give(game, BuyersCard, 2);
  CHECK(answered(game, session::CollectorOfferRoutine, Buyer) == 2);
  CHECK(answered(game, session::CollectorTradeRoutine, Buyer) == 1);
  CHECK(held(game, BuyersCard) == 2);
  CHECK(answered(game, session::CollectorOfferRoutine, Buyer) == 4);
}

TEST_CASE("a collector is no way to earn for ever: the ones who pay wait, the swap gains nothing") {
  const Market game;
  const market::CardMarketRules& rules = game.market->rules();
  REQUIRE(rules.collectors.size() == 3);
  for (const market::CollectorDef& collector : rules.collectors) {
    CAPTURE(collector.id);
    if (!collector.card) {
      CHECK(collector.days >= 1);
      continue;
    }
    std::int32_t given = 0;
    for (const market::CardId card : collector.takes) {
      const auto rarity = rules.rarityOf(card);
      REQUIRE(rarity.has_value());
      given += rules.spares.bits.at(static_cast<std::size_t>(*rarity));
    }
    const auto prize = rules.rarityOf(*collector.card);
    REQUIRE(prize.has_value());
    CHECK(rules.spares.bits.at(static_cast<std::size_t>(*prize)) <= given);
  }
}
