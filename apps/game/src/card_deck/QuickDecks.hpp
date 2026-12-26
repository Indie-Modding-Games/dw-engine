#pragma once

#include <CardDeck.hpp>
#include <CardDeckShelf.hpp>
#include <CardDecks.hpp>
#include <CardDuelCards.hpp>

#include <array>
#include <filesystem>
#include <optional>
#include <span>

namespace dwe::app {

// The decks of the card mode, which has no save: every card of the pack is there to build with, and
// they stay in a file next to the user's settings. The first deck is the starter one.
class QuickDecks final : public session::DeckDesk {
public:
  using Deck = std::array<game::card_duel::CardId, game::card_duel::DeckSize>;

  // The card pack must outlive it. Without a file the decks last as long as the run.
  QuickDecks(const game::card_duel::CardDuelData& data, game::card_duel::CardDeckRules rules,
             std::span<const game::card_duel::CardId> starter,
             std::optional<std::filesystem::path> file);

  [[nodiscard]] std::optional<game::card_duel::DeckRulebook> rulebook() override;
  game::card_duel::DeckShelf& shelf() override { return shelf_; }
  void keep() override;

  // The deck a quick duel plays: the one in use as it last was when it could duel.
  [[nodiscard]] Deck playing() const { return game::card_duel::cardList(playing_); }

private:
  void read();
  void write() const;

  const game::card_duel::CardDuelData& data_;
  game::card_duel::CardDeckRules rules_;
  std::optional<std::filesystem::path> file_;
  game::card_duel::CardCounts owned_;
  game::card_duel::DeckShelf shelf_;
  game::card_duel::CardCounts playing_;
};

} // namespace dwe::app
