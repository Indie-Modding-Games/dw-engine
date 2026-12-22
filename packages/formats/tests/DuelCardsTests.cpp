#include <DuelCards.hpp>
#include <DuelTables.hpp>
#include <MemoryImage.hpp>

#include <doctest/doctest.h>

#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>
#include <vector>

#include "DuelFixtures.hpp"

using dwe::formats::duel::CardKind;
using dwe::formats::duel::DeckRecordSize;
using dwe::formats::duel::readCardTable;
using dwe::formats::duel::readDeckTable;
using dwe::formats::duel::taggedText;
using dwe::formats::duel::test::Bytes;
using dwe::formats::duel::test::deckTable;
using dwe::formats::duel::test::TableHeader;

TEST_CASE("a card table gives each kind its fields and ids in order") {
  const Bytes bytes = dwe::formats::duel::test::cardTable();
  const auto table = readCardTable(bytes.span());
  REQUIRE(table.has_value());
  REQUIRE(table->cards.size() == 3);

  const auto& creature = table->cards[0];
  CHECK(creature.id == 0);
  CHECK(creature.kind == CardKind::Creature);
  CHECK(creature.name == "Alpha");
  CHECK(creature.rewardRank == 12);
  CHECK(creature.specialty == 2);
  CHECK(creature.level == 1);
  CHECK(creature.dpCost == 30);
  CHECK(creature.dpBonus == 10);
  CHECK(creature.hp == 900);
  CHECK(creature.attacks[0].power == 500);
  CHECK(creature.attacks[0].name == "Strike");
  CHECK(creature.attacks[1].power == 300);
  CHECK(creature.attacks[2].power == -10);
  CHECK(creature.crossEffect == 5);
  CHECK(creature.supportIcon == 1);
  CHECK(creature.text[0] == "Line one");
  CHECK(creature.text[1] == "Line *a0 two");
  CHECK(creature.text[2].empty());

  REQUIRE(creature.effect.conditions.size() == 1);
  const auto& condition = creature.effect.conditions[0];
  CHECK(condition.operands[0].source == 21);
  CHECK(condition.operands[3].value == 2);
  CHECK(condition.compare == 2);
  REQUIRE(creature.effect.actions.size() == 1);
  const auto& action = creature.effect.actions[0];
  CHECK(action.kind == 10);
  CHECK(action.operands[0].source == 11);
  CHECK(action.operands[1].value == 100);
  CHECK(action.operands[2].source == 23);
  CHECK(action.ops[0] == 0);
  CHECK(action.ops[1] == 2);

  const auto& option = table->cards[1];
  CHECK(option.id == 1);
  CHECK(option.kind == CardKind::Option);
  CHECK(option.rewardRank == 35);
  CHECK(option.supportIcon == 2);
  REQUIRE(option.effect.actions.size() == 1);
  CHECK(option.effect.actions[0].kind == 52);

  const auto& evolve = table->cards[2];
  CHECK(evolve.id == 2);
  CHECK(evolve.kind == CardKind::Evolve);
  CHECK(evolve.evolveEffect == 6);
  CHECK(evolve.text[0] == "Evolve *ea to *e4.");

  // The creature's unknown last byte is set: reported, not lost silently.
  REQUIRE(table->warnings.size() == 1);
  CHECK(table->warnings[0].find("card 0") != std::string::npos);
}

TEST_CASE("a card table whose size does not match its counts is refused") {
  Bytes bytes{TableHeader + 10};
  bytes.text(0, "0ACD");
  bytes.u16(4, 1);
  CHECK_FALSE(readCardTable(bytes.span()).has_value());
  Bytes wrong{TableHeader};
  wrong.text(0, "XXXX");
  CHECK_FALSE(readCardTable(wrong.span()).has_value());
}

TEST_CASE("a deck table gives its decks and reports cards past the table") {
  Bytes bytes = deckTable(2);
  bytes.u16(TableHeader + DeckRecordSize, 400);

  const auto table = readDeckTable(bytes.span(), 301);
  REQUIRE(table.has_value());
  REQUIRE(table->decks.size() == 2);
  const auto& deck = table->decks[0];
  CHECK(deck.cards[29] == 2);
  CHECK(deck.name == "First");
  CHECK(deck.owner == "Owner");
  CHECK(deck.cpuStyle[0] == 1);
  CHECK(deck.cpuStyle[3] == 3);
  CHECK(deck.stage == 32);
  CHECK(deck.stageArg == 0x93);
  CHECK(deck.prizePack == 2);
  CHECK(deck.partnerArmor == 1);
  CHECK(table->decks[1].index == 1);
  CHECK(table->warnings.size() == 1);
}

TEST_CASE("the inline icons of a text become tags and nothing is lost") {
  CHECK(taggedText("Change own Specialty to *a0.") == "Change own Specialty to {specialty:0}.");
  CHECK(taggedText("*b1 Counter") == "{attack:1} Counter");
  CHECK(taggedText("Level *ea to *e4") == "Level {level:a} to {level:4}");
  CHECK(taggedText("*c2red") == "{color:2}red");
  CHECK(taggedText("a {brace} *") == "a {{brace}} *");
  CHECK(taggedText("*x1") == "*x1");
  CHECK(taggedText("\x83R") == "{byte:83}R");
}

TEST_CASE("the tables of a release are read at its layout's addresses") {
  const auto layout = dwe::formats::duel::findDuelLayout("us");
  REQUIRE(layout.has_value());
  CHECK_FALSE(dwe::formats::duel::findDuelLayout("jp").has_value());

  // An overlay that ends with the last list, the revive cards.
  const std::size_t voiding = layout->voidingCards - layout->overlayLoad;
  Bytes overlay{(layout->reviveCards - layout->overlayLoad) + (layout->reviveCount * 2)};
  overlay.u16(voiding, 7);
  overlay.u16(layout->reviveCards - layout->overlayLoad, 9);
  const auto image =
      dwe::formats::exe::MemoryImage::fromOverlay(overlay.span(), layout->overlayLoad);
  const auto tables = dwe::formats::duel::readDuelBattleTables(image, *layout);
  REQUIRE(tables.has_value());
  CHECK(tables->voidingCards.size() == layout->voidingCount);
  CHECK(tables->voidingCards[0] == 7);
  CHECK(tables->reviveCards[0] == 9);
  CHECK(tables->pileEffectCards.size() == layout->pileEffectCount);

  const auto cut = dwe::formats::exe::MemoryImage::fromOverlay(overlay.span().first(voiding),
                                                               layout->overlayLoad);
  CHECK_FALSE(dwe::formats::duel::readDuelBattleTables(cut, *layout).has_value());
}
