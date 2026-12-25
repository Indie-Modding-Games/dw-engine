#include <AssetsReadById.hpp>
#include <CardDuelCards.hpp>
#include <CardDuelEffects.hpp>
#include <CardDuelLoader.hpp>
#include <FileSystem.hpp>
#include <LocalizationCatalog.hpp>
#include <VirtualFileSystem.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <filesystem>
#include <ostream>
#include <string>
#include <string_view>
#include <vector>

#include "card_duel/CardEffectTexts.hpp"
#include "packages/game/card_duel/tests/support/CardPackFixture.hpp"

namespace {

using namespace dwe;
using namespace dwe::game::card_duel;

constexpr CardId Card = 7;

// 300 more in every attack and 100 more HP, for two cards of the deck or for nothing.
CardDuelData oneCard(bool priced = true) {
  const auto own = [](EffectSource source) {
    return EffectOperand{.source = static_cast<std::uint8_t>(source), .value = 0};
  };
  const auto action = [](ActionKind kind, std::int16_t value, EffectOperand base) {
    return EffectAction{.kind = static_cast<std::uint8_t>(kind),
                        .operands = {EffectOperand{.source = 0, .value = value}, base, {}},
                        .ops = {}};
  };
  EffectCondition room{.operands = {own(EffectSource::OwnDeckCount), {}, {}, {.value = 2}, {}, {}},
                       .ops = {},
                       .compare = static_cast<std::uint8_t>(EffectCompare::GreaterEqual)};
  CardDef card;
  card.id = Card;
  card.kind = CardKind::Option;
  card.support = {
      .priority = 2,
      .conditions = {room},
      .actions = {action(ActionKind::SetOwnAttacks, 300, own(EffectSource::OwnAttackEach)),
                  action(ActionKind::SetOwnHp, 100, own(EffectSource::OwnHp)),
                  action(ActionKind::MillOwnDeck, 2, {})}};
  if (!priced) {
    card.support.conditions.clear();
    card.support.actions.pop_back();
  }
  return CardDuelData{{card}, {}, {}};
}

assets::TextTable spanish() {
  return {{"card_effect.join.cost", "{cost}: {effect}"},
          {"card_effect.join.next", "{first}. {second}"},
          {"card_effect.join.and", "{first} y {second}"},
          {"card_effect.join.end", "{text}."},
          {"card_effect.deck.own.discard", "descarta {count} {count:carta|cartas}"},
          {"card_effect.attack.own.plus", "ataque +{value}"},
          {"card_effect.hp.own.plus", "\u00fanete {value}"}};
}

} // namespace

TEST_CASE("a card's effect is written from the phrases of the language") {
  const assets::TextTable texts = app::cardEffectTexts(oneCard(), spanish(), "es");
  REQUIRE(texts.size() == 1);
  CHECK(texts.begin()->first == "duel_cards.card_text.0007");
  CHECK(texts.begin()->second == "Descarta 2 cartas: ataque +300 y \u00fanete 100.");
}

TEST_CASE("effects with no condition are sentences of their own") {
  const assets::TextTable texts = app::cardEffectTexts(oneCard(false), spanish(), "es");
  REQUIRE(texts.size() == 1);
  CHECK(texts.begin()->second == "Ataque +300. \u00danete 100.");
}

TEST_CASE("a card with one phrase missing has no text at all, so it shows whole in English") {
  for (const auto& [key, phrase] : spanish()) {
    CAPTURE(key);
    assets::TextTable texts = spanish();
    texts.erase(key);
    const bool priced = key != "card_effect.join.next";
    CHECK(app::cardEffectTexts(oneCard(priced), texts, "es").empty());
  }
}

TEST_CASE("in English only the listed cards leave the pack's text for the game's") {
  // The fixture's evolve cards of the rules that need no word: free, and to the same level.
  constexpr std::string_view Listed = "duel_cards.card_text.0018";
  constexpr std::string_view Unlisted = "duel_cards.card_text.0019";
  assets::MemoryFileSystem memory;
  test::addFixtureCardPack(memory, "cards");
  memory.addFile("cards/text/en/duel_cards.yaml",
                 "card_text.0018: Pack 18\ncard_text.0019: Pack 19\n");
  memory.addFile("game/pack.yaml", "id: game\nversion: 0.1.0\nlayer: base\npriority: 1\n");
  memory.addFile("game/duel/texts.yaml", "own_english: [18]\n");
  const std::string phrases = "join.end: \"{text}.\"\nevolve.same_level: same\n";
  memory.addFile("game/localization/en/card_effect.yaml", phrases + "evolve.free: free\n");
  memory.addFile("game/localization/es/card_effect.yaml", phrases);
  const std::vector<std::filesystem::path> roots{"cards", "game"};
  auto files = assets::VirtualFileSystem::mount(memory, roots);
  REQUIRE(files.has_value());
  auto catalog = localization::Catalog::load(*files, "es");
  REQUIRE(catalog.has_value());
  app::writeCardEffects(*catalog, *files);

  CHECK(catalog->text(Listed) == "Free."); // no phrase in Spanish
  CHECK(catalog->text(Unlisted) == "Same.");
  REQUIRE(catalog->setLanguage("en").has_value());
  CHECK(catalog->text(Listed) == "Free.");
  CHECK(catalog->text(Unlisted) == "Pack 19");
}

TEST_CASE("the game pack's list of cards with an English text of its own reads") {
  const auto bytes = assets::DiskFileSystem{}.readFile(std::filesystem::path{DWE_GAME_PACK} /
                                                       "duel" / "texts.yaml");
  REQUIRE(bytes.has_value());
  const auto cards = parseOwnEnglishCards(
      std::string_view{reinterpret_cast<const char*>(bytes->data()), bytes->size()});
  REQUIRE(cards.has_value());
  CHECK_FALSE(cards->empty());
  CHECK(std::ranges::is_sorted(*cards));
  CHECK(std::ranges::adjacent_find(*cards) == cards->end());
}
