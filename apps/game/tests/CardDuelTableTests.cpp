#include <CardDuelLoader.hpp>
#include <CardDuelRules.hpp>
#include <UiContractKeys.hpp>
#include <UiContractLookup.hpp>
#include <UiContractTypes.hpp>
#include <UiContractValue.hpp>

#include <doctest/doctest.h>
#include <dwe_ui_contract.h>

#include <algorithm>
#include <format>
#include <string>
#include <string_view>
#include <variant>

#include "card_duel/CardDuelLook.hpp"
#include "card_duel/CardDuelPresenter.hpp"
#include "card_duel/CardDuelTable.hpp"
#include "packages/game/card_duel/tests/support/CardPackFixture.hpp"
#include "packages/screens/tests/ScreensTestFixture.hpp"
#include "packages/session/tests/CardPackRig.hpp"

namespace {

namespace card_duel = dwe::game::card_duel;
using dwe::app::CardDuelAsk;
using dwe::app::CardDuelLook;
using dwe::app::CardDuelNoteKind;
using dwe::app::CardDuelSpotKind;
using dwe::app::CardDuelTable;
using dwe::app::CardDuelView;

card_duel::CardDuelData fixtureData() {
  auto cards = card_duel::parseDuelCards(card_duel::test::fixtureCardsYaml());
  auto decks = card_duel::parseDuelDecks(card_duel::test::fixtureDecksYaml(4));
  auto ai = card_duel::parseDuelAiLists(card_duel::test::fixtureAiYaml());
  REQUIRE(cards);
  REQUIRE(decks);
  REQUIRE(ai);
  return card_duel::CardDuelData{std::move(*cards), std::move(*decks), std::move(*ai)};
}

card_duel::MatchSetup setupOf(const card_duel::CardDuelData& data, std::uint64_t seed) {
  card_duel::MatchSetup setup;
  setup.duel.seed = seed;
  setup.duel.sides = {card_duel::sideOf(*data.deck(0)), card_duel::sideOf(*data.deck(1))};
  setup.human = 0;
  setup.skill = card_duel::skillTier(1);
  return setup;
}

using screens_test::valueNamed;

double numberOf(const dwe::screens::ScreenSettings& settings, std::string_view name) {
  const auto* value = valueNamed(settings, name);
  REQUIRE_MESSAGE(value != nullptr, name);
  return std::get<double>(*value);
}

std::string textOf(const dwe::screens::ScreenSettings& settings, std::string_view name) {
  const auto* value = valueNamed(settings, name);
  REQUIRE_MESSAGE(value != nullptr, name);
  return std::get<std::string>(*value);
}

// The pictures of a duel against that deck.
CardDuelLook lookAgainst(const dwe::session::testing::CardPack& pack, std::uint16_t deck) {
  const card_duel::CardDuelData data = fixtureData();
  card_duel::MatchSetup setup = setupOf(data, 1);
  setup.duel.sides[1] = card_duel::sideOf(*data.deck(deck));
  return dwe::app::cardDuelLook(pack.files(), data, setup);
}

// Each value reaches a backend as its kind in the contract, unless it is an empty name, and goes
// back to what the game gave.
void checkTyped(const dwe::ui::ContractKeys& keys, dwe::ui::ContractTypes& types,
                const dwe::screens::ScreenSettings& settings) {
  for (const auto& [name, value] : settings) {
    CAPTURE(name);
    const auto key = keys.key(DWE_UI_K_SETTING, name);
    REQUIRE(key.has_value());
    const dwe::ui::ContractKind kind = dwe::ui::kindOf(keys.table(), key->entry);
    const dwe_ui_value typed = types.typed(kind, dwe::ui::cValueOf(value));
    const auto* text = std::get_if<std::string>(&value);
    CHECK((typed.kind == kind.value || (text != nullptr && text->empty())));
    CHECK(types.plain(kind, typed) == value);
  }
}

void skipNotes(CardDuelTable& table) {
  while (table.play().pages().first() != nullptr) {
    table.act("confirm");
  }
}

} // namespace

TEST_CASE("confirming the first choice each time plays a card duel to its end") {
  const card_duel::CardDuelData data = fixtureData();
  CardDuelTable table;
  REQUIRE(table.start(data, setupOf(data, 7)));
  CHECK(table.view() == CardDuelView::Duel);
  bool struck = false;
  int presses = 0;
  while (table.view() == CardDuelView::Duel && presses < 5000) {
    if (table.play().pages().first() != nullptr) {
      struck = struck || table.play().pages().first()->kind == CardDuelNoteKind::Strike;
    } else if (table.play().result() == card_duel::MatchResult::Playing) {
      REQUIRE_FALSE(table.play().choices().spots().empty());
    }
    table.act("confirm");
    ++presses;
  }
  CHECK(table.view() == CardDuelView::Closed);
  CHECK(table.play().result() != card_duel::MatchResult::Playing);
  CHECK(struck);
}

TEST_CASE("a whole duel's settings cross to a backend as their kinds and back") {
  const card_duel::CardDuelData data = fixtureData();
  const dwe::ui::ContractKeys keys{&dwe_ui_contract_table};
  dwe::ui::ContractTypes types{nullptr};
  CardDuelTable table;
  REQUIRE(table.start(data, setupOf(data, 7)));
  CardDuelLook look;
  look.art = "/duel/art/large/";
  look.table = "/duel/table/city";
  look.seats[1] = {.back = "fire", .portrait = "/duel/face/007"};
  for (int presses = 0; table.view() == CardDuelView::Duel && presses < 5000; ++presses) {
    checkTyped(keys, types, dwe::app::cardDuelSettings(table, look));
    table.act("confirm");
  }
  CHECK(table.view() == CardDuelView::Closed);
}

TEST_CASE("the screen's settings show the board, the hand and what can be done with it") {
  const card_duel::CardDuelData data = fixtureData();
  CardDuelTable table;
  REQUIRE(table.start(data, setupOf(data, 3)));
  skipNotes(table);
  CardDuelLook look;
  look.art = "/duel/art/large/";
  look.illustrated = {1};
  look.table = "/duel/table/city";
  const auto settings = dwe::app::cardDuelSettings(table, look);
  CHECK(textOf(settings, "card_duel.view") == "duel");
  CHECK(textOf(settings, "card_duel.table") == "/duel/table/city");
  CHECK(textOf(settings, "card_duel.stage") == "prepare");
  CHECK(numberOf(settings, "card_duel.choosing") == 1);
  CHECK(numberOf(settings, "card_duel.side.1.deck_id") == 1);
  CHECK(numberOf(settings, "card_duel.side.1.hand") <= 4);
  CHECK(numberOf(settings, "card_duel.side.0.deck") > 20);
  const auto card = static_cast<int>(numberOf(settings, "card_duel.hand.0.card"));
  CHECK(textOf(settings, "card_duel.hand.0.picture") ==
        (card == 1 ? "/duel/art/full/001" : std::format("/duel/art/large/{:03}", card)));
}

TEST_CASE("the first turn asks for a creature: it can be placed, and the button waits for it") {
  const card_duel::CardDuelData data = fixtureData();
  CardDuelTable table;
  auto setup = setupOf(data, 11);
  setup.duel.firstPlayer = 0;
  REQUIRE(table.start(data, setup));
  skipNotes(table);
  auto settings = dwe::app::cardDuelSettings(table, {});
  CHECK(textOf(settings, "card_duel.button") == "blocked");
  CHECK(numberOf(settings, "card_duel.can_redraw") == 1);
  REQUIRE(textOf(settings, "card_duel.spot") == "hand");
  const auto slot = static_cast<std::size_t>(numberOf(settings, "card_duel.spot.slot"));
  const std::string card = std::format("card_duel.hand.{}", slot);
  CHECK(textOf(settings, card + ".use") == "place");
  const double level = numberOf(settings, card + ".level");
  CHECK(numberOf(settings, card + ".divisor") == (level < 2 ? 1 : (level < 3 ? 2 : 4)));
  const double hp = numberOf(settings, card + ".hp");
  table.act("confirm");
  skipNotes(table);
  settings = dwe::app::cardDuelSettings(table, {});
  CHECK(numberOf(settings, "card_duel.side.0.hp") <= hp);
  CHECK(numberOf(settings, "card_duel.side.0.hp") ==
        numberOf(settings, "card_duel.side.0.hp_full"));
  CHECK(numberOf(settings, "card_duel.side.0.active.card") >= 0);
}

TEST_CASE("charging a card moves it to the points, whose total and cards show") {
  const card_duel::CardDuelData data = fixtureData();
  CardDuelTable table;
  REQUIRE(table.start(data, setupOf(data, 7)));
  bool charged = false;
  for (int presses = 0; presses < 400 && !charged && table.view() == CardDuelView::Duel;
       ++presses) {
    const auto spot = table.play().choices().spot();
    if (table.play().choosing() && table.play().choices().plan().canCharge() && spot &&
        spot->kind == CardDuelSpotKind::Hand) {
      const auto& card =
          table.play().choices().plan().hand.at(static_cast<std::size_t>(spot->slot));
      if (card.charge.empty()) {
        table.act("right");
        continue;
      }
      table.act("charge");
      charged = true;
    } else {
      table.act("confirm");
    }
  }
  REQUIRE(charged);
  const auto settings = dwe::app::cardDuelSettings(table, {});
  CHECK(numberOf(settings, "card_duel.side.0.points_card.count") == 1);
  CHECK(numberOf(settings, "card_duel.side.0.points") ==
        numberOf(settings, "card_duel.side.0.points_card.0.points"));
}

TEST_CASE("a battle's pages take each strike's HP and never go past the board after it") {
  const card_duel::CardDuelData data = fixtureData();
  CardDuelTable table;
  REQUIRE(table.start(data, setupOf(data, 7)));
  int strikes = 0;
  for (int presses = 0; presses < 5000 && table.view() == CardDuelView::Duel; ++presses) {
    const dwe::app::CardDuelNote* note = table.play().pages().first();
    if (note != nullptr && note->kind == CardDuelNoteKind::Strike) {
      ++strikes;
      CHECK(note->first >= 0);
      const auto struck = static_cast<std::uint8_t>(note->side ^ 1U);
      CHECK(note->lost.at(struck) <= note->value);
      CHECK(note->lost.at(note->side) == 0);
      const card_duel::PlayerState& player = note->board.player(struck);
      CHECK(player.active() != card_duel::NoCard);
      CHECK(player.fighter.shownAttacks.size() == 3);
      CHECK(player.fighter.hp + note->lost.at(struck) >= player.fighter.hpBeforeBattle);
    }
    table.act("confirm");
  }
  CHECK(strikes > 3);
}

TEST_CASE("the computer's attack stays hidden until the battle, past both supports") {
  const card_duel::CardDuelData data = fixtureData();
  CardDuelTable table;
  REQUIRE(table.start(data, setupOf(data, 7)));
  int supports = 0;
  int strikes = 0;
  for (int presses = 0; presses < 5000 && table.view() == CardDuelView::Duel; ++presses) {
    const auto settings = dwe::app::cardDuelSettings(table, {});
    const auto shown = numberOf(settings, "card_duel.side.1.choice");
    const dwe::app::CardDuelNote* note = table.play().pages().first();
    if (note != nullptr && note->kind == CardDuelNoteKind::Strike) {
      ++strikes;
      CHECK(shown >= 0);
    } else if (note == nullptr || note->kind == CardDuelNoteKind::RivalSupport) {
      supports += table.play().board()->phase == card_duel::Phase::DefenderSupport ? 1 : 0;
      CHECK(shown == -1);
    }
    table.act("confirm");
  }
  CHECK(supports > 0);
  CHECK(strikes > 0);
}

TEST_CASE("ending a stage with something left to do asks first, and no keeps the stage") {
  const card_duel::CardDuelData data = fixtureData();
  CardDuelTable table;
  REQUIRE(table.start(data, setupOf(data, 7)));
  for (int presses = 0; presses < 400 && table.play().question().asked == CardDuelAsk::None;
       ++presses) {
    table.act("confirm");
  }
  REQUIRE(table.play().question().asked == CardDuelAsk::EndStage);
  CHECK(table.play().question().yes);
  const auto before = table.play().match()->duel().moves().size();
  table.act("right");
  table.act("confirm");
  CHECK(table.play().question().asked == CardDuelAsk::None);
  CHECK(table.play().match()->duel().moves().size() == before);
  table.act("next");
  table.act("confirm");
  CHECK(table.play().match()->duel().moves().size() > before);
}

TEST_CASE("cancel opens the duel's menu; leaving asks, and loses the duel") {
  const card_duel::CardDuelData data = fixtureData();
  CardDuelTable table;
  REQUIRE(table.start(data, setupOf(data, 5)));
  skipNotes(table);
  CHECK(table.tableHasKeys());
  table.act("cancel");
  CHECK(table.menu().open);
  CHECK_FALSE(table.tableHasKeys());
  table.act("cancel");
  CHECK_FALSE(table.menu().open);
  table.act("cancel");
  table.act("up");
  table.act("confirm");
  CHECK(table.play().question().asked == CardDuelAsk::Leave);
  CHECK_FALSE(table.tableHasKeys());
  table.act("confirm");
  CHECK(table.view() == CardDuelView::Duel);
  table.act("cancel");
  table.act("entry:2");
  table.act("yes");
  CHECK(table.view() == CardDuelView::Closed);
  CHECK(table.play().result() == card_duel::MatchResult::Lost);
}

TEST_CASE("the card panel turns through the cards in view and changes nothing") {
  const card_duel::CardDuelData data = fixtureData();
  CardDuelTable table;
  REQUIRE(table.start(data, setupOf(data, 5)));
  skipNotes(table);
  const auto moves = table.play().match()->duel().moves().size();
  table.act("view");
  REQUIRE(table.panel().isOpen());
  CHECK_FALSE(table.tableHasKeys());
  const std::int32_t first = table.panel().card();
  CHECK(first >= 0);
  for (std::size_t i = 0; i < table.panel().count(); ++i) {
    table.act("right");
    CHECK(table.panel().card() >= 0);
  }
  CHECK(table.panel().card() == first);
  table.act("look:active:1");
  table.act("cancel");
  CHECK_FALSE(table.panel().isOpen());
  CHECK_FALSE(table.menu().open);
  CHECK(table.play().match()->duel().moves().size() == moves);
}

TEST_CASE("the deck view walks thirty cards in rows of ten and shows the details of one") {
  const card_duel::CardDuelData data = fixtureData();
  CardDuelTable table;
  table.showDeck(data, data.deck(2)->cards);
  CHECK(table.view() == CardDuelView::Deck);
  table.act("down");
  table.act("right");
  CHECK(table.deck().cursor == 11);
  table.act("up");
  table.act("up");
  CHECK(table.deck().cursor == 21);
  table.act("confirm");
  CHECK(table.panel().isOpen());
  CHECK(table.panel().card() == data.deck(2)->cards.at(21));
  const auto settings = dwe::app::cardDuelSettings(table, {});
  CHECK(std::get<double>(*valueNamed(settings, "card_duel.deck.29.card")) ==
        data.deck(2)->cards.at(29));
  table.act("cancel");
  CHECK_FALSE(table.panel().isOpen());
  CHECK(table.view() == CardDuelView::Deck);
  table.act("cancel");
  CHECK(table.view() == CardDuelView::Closed);
}

TEST_CASE("the rival's deck picks the table; one whose picture is missing plays on the usual one") {
  const dwe::session::testing::CardPack pack{true, [](dwe::assets::MemoryFileSystem& files) {
                                               files.addFile("duel_base/duel/seats.yaml",
                                                             "player: {}\n"
                                                             "rival: {theme: city}\n"
                                                             "decks:\n"
                                                             "- {id: 1, theme: lava}\n"
                                                             "- {id: 2, theme: ice}\n");
                                               files.addFile("duel_base/duel/table/city.png", "");
                                               files.addFile("duel_base/duel/table/lava.png", "");
                                             }};
  CHECK(lookAgainst(pack, 1).table == "/duel/table/lava");
  CHECK(lookAgainst(pack, 2).table == "/duel/table/city");
  CHECK(lookAgainst(pack, 3).table == "/duel/table/city");
}

TEST_CASE(
    "a pack straight from the disc has no table picture and no portraits, but the cards have a back") {
  const dwe::session::testing::CardPack pack{true};
  const CardDuelLook look = lookAgainst(pack, 1);
  CHECK(look.table.empty());
  for (const auto& seat : look.seats) {
    CHECK(seat.portrait.empty());
    CHECK_FALSE(seat.back.empty());
  }
}

TEST_CASE("a rival without a portrait shows the face of its card, and nothing until it exists") {
  const dwe::session::testing::CardPack pack{true, [](dwe::assets::MemoryFileSystem& files) {
                                               files.addFile("duel_base/duel/seats.yaml",
                                                             "player: {}\n"
                                                             "rival: {}\n"
                                                             "decks:\n"
                                                             "- {id: 1, face: 7}\n"
                                                             "- {id: 2, face: 8}\n");
                                               files.addFile("duel_base/duel/face/007.png", "");
                                             }};
  CHECK(lookAgainst(pack, 1).seats[1].portrait == "/duel/face/007");
  CHECK(lookAgainst(pack, 2).seats[1].portrait.empty());
}
