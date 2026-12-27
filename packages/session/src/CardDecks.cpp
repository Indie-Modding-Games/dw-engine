#include <CardDecks.hpp>
#include <CardDuelAdapter.hpp>
#include <CoreLog.hpp>
#include <YamlReader.hpp>

#include <format>
#include <string>
#include <utility>
#include <vector>

namespace dwe::session {

namespace {

namespace duel = game::card_duel;
using assets::YamlReader;
using core::YamlNode;

constexpr std::string_view DecksKey = "decks";
constexpr std::string_view InUseKey = "in_use";
constexpr std::string_view DeckNameKey = "name";
constexpr std::string_view CardsKey = "cards";

YamlNode countNode(std::uint64_t value) {
  return YamlNode::scalar(std::format("{}", value));
}

duel::CardCounts readCards(YamlReader& reader, const YamlNode& deck) {
  duel::CardCounts cards;
  for (const YamlNode& pair : reader.sequence(reader.field(deck, CardsKey), CardsKey)) {
    const auto items = reader.sequence(pair, CardsKey, 2);
    if (items.size() != 2) {
      continue;
    }
    const auto card = reader.integer<duel::CardId>(items[0]);
    if (const auto copies = reader.integer<std::uint8_t>(items[1]); copies > 0) {
      cards[card] = copies;
    }
  }
  return cards;
}

} // namespace

YamlNode writeShelf(const duel::DeckShelf& shelf) {
  YamlNode decks = YamlNode::sequence();
  for (const duel::NamedDeck& deck : shelf.decks()) {
    YamlNode cards = YamlNode::sequence();
    for (const auto& [card, copies] : deck.cards) {
      YamlNode pair = YamlNode::sequence();
      pair.append(countNode(card));
      pair.append(countNode(copies));
      cards.append(std::move(pair));
    }
    YamlNode row = YamlNode::mapping();
    row.set(std::string{DeckNameKey}, YamlNode::scalar(deck.name));
    row.set(std::string{CardsKey}, std::move(cards));
    decks.append(std::move(row));
  }
  YamlNode root = YamlNode::mapping();
  root.set(std::string{DecksKey}, std::move(decks));
  root.set(std::string{InUseKey}, countNode(shelf.inUse()));
  return root;
}

core::Result<duel::DeckShelf> readShelf(const YamlNode& node, std::string_view name) {
  YamlReader reader;
  std::vector<duel::NamedDeck> decks;
  std::size_t inUse = 0;
  if (reader.expectKeys(node, name, {DecksKey, InUseKey})) {
    for (const YamlNode& row : reader.sequence(reader.field(node, DecksKey), DecksKey)) {
      if (reader.expectKeys(row, DecksKey, {DeckNameKey, CardsKey})) {
        decks.push_back(
            {.name = reader.text(reader.field(row, DeckNameKey)), .cards = readCards(reader, row)});
      }
    }
    inUse = reader.integer<std::uint32_t>(reader.field(node, InUseKey));
  }
  return reader.finish(duel::DeckShelf{std::move(decks), inUse}, std::string{name});
}

core::Result<YamlNode> CardDecks::Record::write() const {
  return writeShelf(shelf);
}

core::Result<void> CardDecks::Record::read(const YamlNode& node) {
  auto kept = readShelf(node, SaveName);
  if (!kept) {
    return std::unexpected{kept.error()};
  }
  shelf = std::move(*kept);
  return {};
}

core::Result<void> CardDecks::Record::readMissing() {
  shelf = {};
  return {};
}

CardDecks::CardDecks(CardDuelAdapter* duels)
    : SectionSystem({.section = duel::CardDeckSectionName, .read = &duel::parseCardDeckRules}),
      duels_{duels} {}

core::Result<void> CardDecks::addSaveSections(game::save::SaveSections& sections) {
  return sections.add(std::string{SaveName}, record_, game::save::MigrationChain{});
}

core::Result<void> CardDecks::startNewGame(GameSession& /*session*/) {
  record_.shelf = {};
  return {};
}

std::optional<duel::DeckRulebook> CardDecks::rulebook() {
  const duel::CardDuelData* pack = duels_->data();
  if (pack == nullptr || !sectionRules()) {
    return std::nullopt;
  }
  return duel::DeckRulebook{*pack, *sectionRules(), duels_->record().collection()};
}

duel::DeckShelf& CardDecks::shelf() {
  if (!record_.shelf.empty() || !rulebook()) {
    return record_.shelf;
  }
  // The deck the save holds, even with cards the pack lacks; a save with none takes the lent one.
  auto lent = duels_->playerDeck();
  const auto& kept = duels_->record().deck();
  if (!kept) {
    core::logWarning("[card_decks] no deck to start from: {}",
                     lent ? "the save has none" : lent.error().message);
  }
  record_.shelf.add({.name = {}, .cards = kept ? duel::countCards(*kept) : duel::CardCounts{}},
                    *sectionRules());
  return record_.shelf;
}

void CardDecks::keep() {
  const auto book = rulebook();
  if (!book || record_.shelf.empty()) {
    return;
  }
  const duel::NamedDeck& deck = record_.shelf.decks()[record_.shelf.inUse()];
  if (book->check(deck.cards).ok()) {
    duels_->record().setDeck(duel::cardList(deck.cards));
  }
}

} // namespace dwe::session
