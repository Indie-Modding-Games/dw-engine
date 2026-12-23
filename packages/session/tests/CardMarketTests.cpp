#include <CardDuelAdapter.hpp>
#include <CardMarket.hpp>
#include <CardShop.hpp>
#include <CardTable.hpp>
#include <CardsAdapter.hpp>
#include <GameSession.hpp>
#include <InventoryAdapter.hpp>
#include <StoryAdapter.hpp>
#include <StoryScenes.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <format>
#include <map>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "CardMarketRig.hpp"
#include "CardMarketScenes.hpp"
#include "SessionRig.hpp"
#include "adapter_fixture.hpp"
#include "packages/session/src/story_routines/routines.hpp"
#include "packages/session/src/story_scenes_context.hpp"
#include "session_fixture.hpp"

namespace {

namespace market = dwe::game::card_market;
namespace session = dwe::session;
using session::PackAmount;
using session::testing::CardPack;
using session::testing::errorOf;
using session::testing::ListedCards;
using session::testing::marketScenes;
using session::testing::TestPacks;

constexpr std::int32_t AnswerVariable = session::testing::CardMarketAnswer;
constexpr std::int64_t ImprovementOn = 1;
using Market = session::testing::CardMarketRig;

void load(const Market& into, const dwe::game::save::SaveFile& file) {
  const auto read =
      into.session->saves().loadFile(session::testing::session_rig::throughText(file));
  REQUIRE_MESSAGE(read.has_value(), errorOf(read));
}

} // namespace

TEST_CASE("without the card pack, or with the option off, the shops sell no packs") {
  const Market none{false};
  CHECK_FALSE(none.market->active());
  CHECK_FALSE(none.market->open(0));
  CHECK(none.market->alwaysNewOriginals() == 0);

  const Market off;
  REQUIRE(off.market->active());
  CHECK(off.market->alwaysNewOriginals() == 1);
  off.market->setEnabled(false);
  CHECK_FALSE(off.market->active());
  CHECK_FALSE(off.market->openAt("gias06b"));
  CHECK(off.market->alwaysNewOriginals() == 0);
}

TEST_CASE("a pack, five and a box cost what the shop says and give five cards each") {
  const Market shop;
  const market::ShopPack fire = shop.offer(0, 0);
  auto& counter = shop.market->counter();
  CHECK(counter.price(fire, PackAmount::One) == 300);
  CHECK(counter.price(fire, PackAmount::Five) == 1500);
  CHECK(counter.price(fire, PackAmount::Box) == 2700);

  const auto one = counter.buy(fire, PackAmount::One);
  REQUIRE(one.has_value());
  CHECK(shop.money() == 99700);
  CHECK(one->packs.size() == 1);
  CHECK(one->packs.front().size() == 5);
  CHECK_FALSE(one->boxCard.has_value());
  CHECK(shop.copiesOwned() == 5);

  REQUIRE(counter.buy(fire, PackAmount::Five).has_value());
  CHECK(shop.copiesOwned() == 30);
  shop.restock();
  const auto box = counter.buy(fire, PackAmount::Box);
  REQUIRE(box.has_value());
  CHECK(box->packs.size() == 10);
  REQUIRE(box->boxCard.has_value());
  CHECK(box->boxCard->shiny);
  CHECK(box->boxCard->rarity == market::Rarity::S);
  CHECK(shop.copiesOwned() == 81);
  CHECK(shop.money() == 100000 - 300 - 1500 - 2700);
  CHECK(shop.market->collection().setRecord(0).counters.opened == 16);
  CHECK(shop.market->collection().setRecord(0).last.size() == 10);
  CHECK(box->after.owned > one->before.owned);
}

TEST_CASE("an order that cannot be paid changes nothing") {
  const Market shop;
  shop.setMoney(299);
  CHECK_FALSE(shop.market->counter().buy(shop.offer(0, 0), PackAmount::One).has_value());
  CHECK(shop.money() == 299);
  CHECK(shop.copiesOwned() == 0);
  // The champion pack is only won.
  CHECK_FALSE(shop.market->counter().price(shop.offer(0, 5), PackAmount::One).has_value());
}

TEST_CASE("each shop sells its own packs, some of them cheaper") {
  const Market shop;
  REQUIRE(shop.market->openAt("gcan11"));
  REQUIRE(shop.market->shop()->packs.size() == 1);
  CHECK(shop.market->shop()->packs.front().price == 270);
  CHECK_FALSE(shop.market->openAt("nowhere"));
  CHECK(shop.market->shop() == nullptr);
}

TEST_CASE("the original's pack always has a card the player never had while one is left") {
  const Market shop;
  const market::ShopPack classic = shop.offer(0, 6);
  shop.setMoney(999999);
  std::int32_t packs = 0;
  while (shop.market->collection().originalProgress().owned < ListedCards) {
    shop.restock();
    const auto opened = shop.market->counter().buy(classic, PackAmount::One);
    REQUIRE(opened.has_value());
    CHECK(opened->packs.front().size() == 3);
    CHECK(opened->after.owned > opened->before.owned);
    CHECK(opened->after.total == ListedCards);
    REQUIRE(++packs <= ListedCards);
  }
  CHECK(shop.copiesOwned() == 0);
}

TEST_CASE("a card handed in is not the pack's new one again, in an older save too") {
  const Market saving;
  const market::ShopPack classic = saving.offer(0, 6);
  saving.setMoney(999999);
  while (saving.market->collection().originalProgress().owned < ListedCards) {
    saving.restock();
    REQUIRE(saving.market->counter().buy(classic, PackAmount::One).has_value());
  }
  auto& cards = *saving.cards->collection();
  const std::int32_t handedIn = cards.heldCards().front().card;
  auto file = saving.session->saves().saveFile();
  REQUIRE_MESSAGE(file.has_value(), errorOf(file));
  CHECK(file->sections.at("cards").state.find("obtained") == nullptr);

  // A save of before the key: what it holds counts as had.
  const Market older;
  load(older, *file);
  CHECK(older.cards->collection()->state().obtained.contains(handedIn));

  while (cards.copies(handedIn) > 0) {
    REQUIRE(cards.takeCopy(handedIn));
  }
  file = saving.session->saves().saveFile();
  REQUIRE_MESSAGE(file.has_value(), errorOf(file));
  const Market loading;
  load(loading, *file);
  CHECK(loading.cards->collection()->state() == cards.state());
  CHECK(loading.cards->collection()->copies(handedIn) == 0);
  CHECK(loading.cards->collection()->state().obtained.contains(handedIn));
}

TEST_CASE("the original shop's pack gives the original's cards while the packs are off") {
  Market off{true, 11};
  Market never{false, 11};
  off.market->setEnabled(false);
  Market on{true, 11};
  bool differs = false;
  for (std::int32_t pack = 0; pack < 60; ++pack) {
    for (std::int32_t draw = 0; draw < off.cardShop->packs().packDraws(); ++draw) {
      const auto expected = never.cardShop->packs().drawPackCard(draw);
      const auto drawn = off.cardShop->packs().drawPackCard(draw);
      const auto improved = on.cardShop->packs().drawPackCard(draw);
      REQUIRE(expected.has_value());
      REQUIRE(drawn.has_value());
      REQUIRE(improved.has_value());
      CHECK(drawn->card == expected->card);
      differs = differs || improved->card != expected->card;
    }
    CHECK(off.session->random().state() == never.session->random().state());
  }
  CHECK(differs);
}

TEST_CASE("only the copies past a deck's four are taken, for bits or points") {
  const Market shop;
  constexpr market::CardId Super = 0;
  constexpr market::CardId Common = 20;
  auto& record = shop.systems.duels->record();
  for (int copy = 0; copy < 6; ++copy) {
    record.addCard(Common);
  }
  for (int copy = 0; copy < 5; ++copy) {
    record.addCard(Super);
  }
  auto& counter = shop.market->counter();
  shop.setMoney(0);
  CHECK_FALSE(counter.trade({{Common, 3}}, session::SpareTrade::Bits));
  CHECK_FALSE(counter.trade({}, session::SpareTrade::Bits));
  CHECK(counter.worth({{Common, 2}, {Super, 1}}, session::SpareTrade::Bits) == 260);
  REQUIRE(counter.trade({{Common, 2}}, session::SpareTrade::Bits));
  CHECK(shop.money() == 10);
  REQUIRE(counter.trade({{Super, 1}}, session::SpareTrade::Points));
  CHECK(shop.market->collection().state().points == 80);
  CHECK(record.collection().at(Common) == 4);
  CHECK(record.collection().at(Super) == 4);
}

TEST_CASE("a whole set gives its step once, with packs of another set") {
  const Market shop;
  const market::CardMarketRules& rules = shop.market->rules();
  for (const auto& cards : rules.sets.front().cards) {
    for (const market::CardId card : cards) {
      shop.systems.duels->record().addCard(card);
    }
  }
  CHECK(shop.market->collection().giveSteps().size() == 1);
  CHECK(shop.market->collection().giveSteps().empty());
  std::int32_t won = 0;
  std::size_t pack = 0;
  for (std::size_t number = 0; number < rules.packs.size(); ++number) {
    if (const std::int32_t free = shop.market->counter().freePacks(number); free > 0) {
      won += free;
      pack = number;
    }
  }
  CHECK(won >= 5);
  CHECK(pack != 0);
  const std::int32_t before = shop.money();
  const std::int32_t left = shop.market->counter().freePacks(pack);
  REQUIRE(shop.market->counter().openFree(pack).has_value());
  CHECK(shop.money() == before);
  CHECK(shop.market->counter().freePacks(pack) == left - 1);
}

TEST_CASE("the save keeps the luck, the spares' points and the steps, with the packs off too") {
  const Market saving;
  REQUIRE(saving.market->counter().buy(saving.offer(0, 2), PackAmount::Box).has_value());
  saving.market->setEnabled(false);
  const auto file = saving.session->saves().saveFile();
  REQUIRE_MESSAGE(file.has_value(), errorOf(file));
  REQUIRE(file->sections.contains(std::string{session::CardMarketRecord::SaveName}));

  const Market loading;
  load(loading, *file);
  CHECK(loading.market->collection().state() == saving.market->collection().state());
  CHECK(loading.market->collection().owned() == saving.market->collection().owned());
  CHECK_FALSE(loading.market->collection().state().shiny.empty());

  auto old = *file;
  old.sections.erase(std::string{session::CardMarketRecord::SaveName});
  const Market before;
  load(before, old);
  CHECK(before.market->collection().state() == session::CardMarketState{});
  CHECK(before.market->collection().owned() == saving.market->collection().owned());
}

TEST_CASE("two games with the same seed open the same cards") {
  const Market first{true, 29};
  const Market second{true, 29};
  const auto one = first.market->counter().buy(first.offer(0, 1), PackAmount::Box);
  const auto other = second.market->counter().buy(second.offer(0, 1), PackAmount::Box);
  REQUIRE(one.has_value());
  REQUIRE(other.has_value());
  CHECK(one->packs == other->packs);
  CHECK(one->boxCard == other->boxCard);
}

TEST_CASE("a shiny card to choose is taken once, of its rarity") {
  const Market shop;
  CHECK_FALSE(shop.market->collection().chooseShiny(3));
  session::CardMarketRecord record;
  record.state().shinyChoices = {market::Rarity::S};
  const auto written = record.write();
  REQUIRE_MESSAGE(written.has_value(), errorOf(written));
  session::CardMarketRecord read;
  REQUIRE(read.read(*written).has_value());
  CHECK(read.state() == record.state());
}

TEST_CASE("routine 267 opens the shop of the operand, and goes on while no packs are sold") {
  const Market shop;
  {
    auto scenes = marketScenes(shop, 3);
    REQUIRE(scenes->routines.call(session::CardMarketRoutine).has_value());
    REQUIRE(scenes->requests.screenRequests.size() == 1);
    CHECK(scenes->requests.screenRequests.front().screen == session::StoryScreen::CardMarket);
    CHECK(scenes->requests.screenRequests.front().first == 3);
  }
  shop.market->setEnabled(false);
  auto scenes = marketScenes(shop, 3);
  REQUIRE(scenes->routines.call(session::CardMarketRoutine).has_value());
  CHECK(scenes->requests.screenRequests.empty());
}

TEST_CASE("a story patch asks whether the packs are sold with improvement 4") {
  const Market shop;
  constexpr auto Packs = static_cast<std::int64_t>(session::StoryImprovement::CardMarket);
  REQUIRE(marketScenes(shop, Packs)->routines.call(session::StoryImprovementRoutine).has_value());
  CHECK(shop.systems.story->state().variable(AnswerVariable).value_or(-1) == ImprovementOn);
  shop.market->setEnabled(false);
  REQUIRE(marketScenes(shop, Packs)->routines.call(session::StoryImprovementRoutine).has_value());
  CHECK(shop.systems.story->state().variable(AnswerVariable).value_or(-1) == 0);
}
