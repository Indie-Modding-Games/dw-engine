#include <CardDeckShelf.hpp>

#include <utility>

namespace dwe::game::card_duel {

namespace {

std::string_view trimmed(std::string_view text) {
  constexpr std::string_view Spaces = " \t\r\n";
  const auto first = text.find_first_not_of(Spaces);
  if (first == std::string_view::npos) {
    return {};
  }
  return text.substr(first, text.find_last_not_of(Spaces) - first + 1);
}

} // namespace

std::string_view firstLetters(std::string_view text, std::size_t count) {
  constexpr unsigned char ContinuationMask = 0xC0;
  constexpr unsigned char Continuation = 0x80;
  std::size_t letters = 0;
  for (std::size_t at = 0; at < text.size(); ++at) {
    if ((static_cast<unsigned char>(text[at]) & ContinuationMask) != Continuation &&
        letters++ == count) {
      return text.substr(0, at);
    }
  }
  return text;
}

DeckShelf::DeckShelf(std::vector<NamedDeck> decks, std::size_t inUse)
    : decks_{std::move(decks)}, inUse_{inUse < decks_.size() ? inUse : 0} {}

CardCounts* DeckShelf::cards(std::size_t deck) {
  return deck < decks_.size() ? &decks_[deck].cards : nullptr;
}

std::optional<std::size_t> DeckShelf::add(NamedDeck deck, const CardDeckRules& rules) {
  if (decks_.size() >= rules.decks) {
    return std::nullopt;
  }
  decks_.push_back(std::move(deck));
  return decks_.size() - 1;
}

std::optional<std::size_t> DeckShelf::copy(std::size_t deck, const CardDeckRules& rules) {
  return deck < decks_.size() ? add(NamedDeck{decks_[deck]}, rules) : std::nullopt;
}

ShelfFault DeckShelf::remove(std::size_t deck) {
  if (deck >= decks_.size()) {
    return ShelfFault::NoDeck;
  }
  if (deck == inUse_) {
    return ShelfFault::InUse;
  }
  decks_.erase(decks_.begin() + static_cast<std::ptrdiff_t>(deck));
  inUse_ -= deck < inUse_ ? 1 : 0;
  return ShelfFault::None;
}

ShelfFault DeckShelf::rename(std::size_t deck, std::string_view name, const CardDeckRules& rules) {
  if (deck >= decks_.size()) {
    return ShelfFault::NoDeck;
  }
  decks_[deck].name = trimmed(firstLetters(trimmed(name), rules.nameLength));
  return ShelfFault::None;
}

ShelfFault DeckShelf::use(std::size_t deck) {
  if (deck >= decks_.size()) {
    return ShelfFault::NoDeck;
  }
  inUse_ = deck;
  return ShelfFault::None;
}

} // namespace dwe::game::card_duel
