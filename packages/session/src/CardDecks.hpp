#pragma once

#include <CardDeck.hpp>
#include <CardDeckShelf.hpp>
#include <CoreError.hpp>
#include <CoreYaml.hpp>
#include <SaveSections.hpp>
#include <SectionRules.hpp>

#include <optional>
#include <string_view>

namespace dwe::session {

class CardDuelAdapter;

// The decks as a screen changes them: a save's, or the ones of the card mode, which has no save.
class DeckDesk {
public:
  DeckDesk() = default;
  DeckDesk(const DeckDesk&) = delete;
  DeckDesk& operator=(const DeckDesk&) = delete;
  virtual ~DeckDesk() = default;

  // What a deck may hold; nothing without the card pack or the rules, and then no deck is built.
  [[nodiscard]] virtual std::optional<game::card_duel::DeckRulebook> rulebook() = 0;
  // The decks, at least one while there is a rulebook.
  virtual game::card_duel::DeckShelf& shelf() = 0;
  // Keeps the changes. The deck in use is the one the duels play from now on when it can duel;
  // while it cannot, they go on with the cards it last had when it could.
  virtual void keep() = 0;
};

// Decks as a save section or a file holds them.
[[nodiscard]] core::YamlNode writeShelf(const game::card_duel::DeckShelf& shelf);
[[nodiscard]] core::Result<game::card_duel::DeckShelf> readShelf(const core::YamlNode& node,
                                                                 std::string_view name);

// A save's own decks (save section card_decks, apps/docs/modules/game/card_duel.md). The card_duel
// section keeps the cards the duels play, so a game from before the decks reads the save as it
// always did.
class CardDecks final : public SectionSystem<game::card_duel::CardDeckRules>, public DeckDesk {
public:
  static constexpr std::string_view SaveName = "card_decks";

  // The duels must outlive it.
  explicit CardDecks(CardDuelAdapter* duels);

  core::Result<void> addSaveSections(game::save::SaveSections& sections) override;
  core::Result<void> startNewGame(GameSession& session) override;

  [[nodiscard]] std::optional<game::card_duel::DeckRulebook> rulebook() override;
  // A save from before the decks has one: the deck its duels play.
  game::card_duel::DeckShelf& shelf() override;
  void keep() override;

private:
  class Record final : public game::save::SectionSerializer {
  public:
    [[nodiscard]] core::Result<core::YamlNode> write() const override;
    core::Result<void> read(const core::YamlNode& node) override;
    core::Result<void> readMissing() override;

    game::card_duel::DeckShelf shelf;
  };

  CardDuelAdapter* duels_;
  Record record_;
};

} // namespace dwe::session
