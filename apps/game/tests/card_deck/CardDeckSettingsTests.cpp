#include <UiContract.hpp>
#include <UiContractEntry.hpp>

#include <doctest/doctest.h>

#include <string>
#include <string_view>

#include "DeckDeskFixture.hpp"
#include "SettingValues.hpp"
#include "card_deck/CardDeckSettings.hpp"

using namespace dwe::app;
using namespace dwe::app::test;

namespace {

dwe::screens::ScreenSettings settingsOf(const OpenDesk& open) {
  return cardDeckSettings(open.menu, {});
}

void checkContract(const dwe::screens::ScreenSettings& settings) {
  for (const auto& [name, value] : settings) {
    const auto* entry = dwe::ui::findContractEntry(dwe::contract::gameUiContract(), "card_deck",
                                                   dwe::ui::UiContractKind::Setting, name);
    CHECK_MESSAGE(entry != nullptr, name);
  }
}

} // namespace

TEST_CASE("all the deck builder publishes is in its contract, in every dialog") {
  OpenDesk open{{{0, 2}, {4, 1}, {100, 1}, {900, 2}}};
  checkContract(settingsOf(open));
  for (const std::string_view dialog : {"menu", "rename"}) {
    open.act({dialog});
    checkContract(settingsOf(open));
    open.act({"cancel"});
  }
}

TEST_CASE("the builder tells a deck's count, its levels and types, and what it lacks") {
  const OpenDesk open{{{0, 2}, {4, 1}, {5, 1}, {100, 1}}};
  const auto settings = settingsOf(open);
  CHECK(numberOf(settings, "card_deck.total") == 5);
  CHECK(numberOf(settings, "card_deck.creatures") == 4);
  CHECK(numberOf(settings, "card_deck.support") == 1);
  CHECK(numberOf(settings, "card_deck.level.0") == 2);
  CHECK(numberOf(settings, "card_deck.level.2") == 2);
  CHECK(numberOf(settings, "card_deck.type.0") == 3);
  CHECK(numberOf(settings, "card_deck.type.1") == 1);
  CHECK(textOf(settings, "card_deck.fault") == "too_few");
  CHECK(numberOf(settings, "card_deck.fault.count") == 25);
  CHECK(numberOf(settings, "card_deck.cards.shown") == 10);
  CHECK(numberOf(settings, "card_deck.card.0.copies") == 2);
  CHECK(numberOf(settings, "card_deck.card.0.usable") == 3);
}

TEST_CASE("a card the pack lacks keeps its place with no face") {
  const OpenDesk open{{{0, 2}, {900, 2}}};
  const auto settings = settingsOf(open);
  CHECK(numberOf(settings, "card_deck.stack.1.card") == -1);
  CHECK(numberOf(settings, "card_deck.stack.1.id") == 900);
  CHECK(numberOf(settings, "card_deck.stack.1.missing") == 2);
}
