#include "QuickDecks.hpp"

#include <CoreLog.hpp>
#include <CoreYaml.hpp>
#include <FileSystem.hpp>

#include <fstream>
#include <iterator>
#include <string>
#include <string_view>
#include <utility>

namespace dwe::app {

namespace {

namespace duel = game::card_duel;

constexpr std::string_view ShelfKey = "shelf";
constexpr std::string_view PlayingKey = "playing";

core::Result<duel::DeckShelf> shelfAt(const core::YamlNode& root, std::string_view key) {
  const core::YamlNode* node = root.isMapping() ? root.find(key) : nullptr;
  return node != nullptr ? session::readShelf(*node, key) : core::Result<duel::DeckShelf>{};
}

} // namespace

QuickDecks::QuickDecks(const duel::CardDuelData& data, duel::CardDeckRules rules,
                       std::span<const duel::CardId> starter,
                       std::optional<std::filesystem::path> file)
    : data_{data}, rules_{std::move(rules)}, file_{std::move(file)},
      playing_{duel::countCards(starter)} {
  for (const duel::CardDef& card : data.cards()) {
    owned_[card.id] = static_cast<std::uint8_t>(rules_.maxCopies);
  }
  read();
  if (shelf_.empty()) {
    shelf_.add({.name = {}, .cards = playing_}, rules_);
  }
}

std::optional<duel::DeckRulebook> QuickDecks::rulebook() {
  return duel::DeckRulebook{data_, rules_, owned_};
}

void QuickDecks::keep() {
  const duel::CardCounts& inUse = shelf_.decks()[shelf_.inUse()].cards;
  if (rulebook()->check(inUse).ok()) {
    playing_ = inUse;
  }
  write();
}

void QuickDecks::read() {
  if (!file_ || !std::filesystem::exists(*file_)) {
    return;
  }
  std::ifstream stream{*file_, std::ios::binary};
  const std::string text{std::istreambuf_iterator<char>{stream}, {}};
  const auto kept = core::parseYaml(text).and_then([&](const core::YamlNode& root) {
    return shelfAt(root, ShelfKey).and_then([&](duel::DeckShelf shelf) {
      shelf_ = std::move(shelf);
      return shelfAt(root, PlayingKey);
    });
  });
  if (!kept) {
    core::logWarning("[card_deck] {}: {}", assets::pathText(*file_), kept.error().message);
    return;
  }
  // A card pack that changed leaves the starter deck to play with.
  if (!kept->empty() && rulebook()->check(kept->decks().front().cards).ok()) {
    playing_ = kept->decks().front().cards;
  }
}

void QuickDecks::write() const {
  if (!file_) {
    return;
  }
  duel::DeckShelf playing;
  playing.add({.name = {}, .cards = playing_}, rules_);
  core::YamlNode root = core::YamlNode::mapping();
  root.set(std::string{ShelfKey}, session::writeShelf(shelf_));
  root.set(std::string{PlayingKey}, session::writeShelf(playing));
  const auto text = core::emitYaml(root);
  std::ofstream stream{*file_, std::ios::binary | std::ios::trunc};
  stream << text.value_or(std::string{});
  if (!text || !stream) {
    core::logWarning("[card_deck] cannot write {}", assets::pathText(*file_));
  }
}

} // namespace dwe::app
