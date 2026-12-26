#pragma once

#include <CardDeck.hpp>
#include <CommandId.hpp>
#include <Ui.hpp>

#include <optional>
#include <string_view>

#include "CardDeckMenu.hpp"
#include "card_duel/CardDuelLook.hpp"
#include "core/ui/ActionMenuRoutes.hpp"

namespace dwe::assets {
class VirtualFileSystem;
}

namespace dwe::app {

inline constexpr std::string_view CardDeckDocument = "card_deck";

// The deck builder for the whole run (GameplayRoutes::cardDeck), on the card_deck document: the
// card mode's hub, the card dispenser and the pack shop open it over their decks' desk.
class CardDeckScreen
    : public ActionMenuRoutes<CardDeckScreen, contract::CommandId::CardDeckAction> {
public:
  explicit CardDeckScreen(ui::Ui& ui) : ui_{ui} {}

  // The desk must outlive the view. False, and nothing opens, without the card pack or its deck
  // rules, or with a UI that has no such screen: the opener then shows what it had before.
  bool open(session::DeckDesk& desk, const assets::VirtualFileSystem& files,
            std::optional<game::card_duel::CardId> pick = std::nullopt);
  [[nodiscard]] bool active() const { return menu_.page().open; }
  void act(std::string_view action);
  // While the name of a deck is open the keyboard's letters are its own.
  [[nodiscard]] bool takesText() const { return menu_.takesText(); }
  void type(std::string_view text, bool enter);
  [[nodiscard]] const CardDeckMenu& menu() const { return menu_; }

private:
  void publish();

  ui::Ui& ui_;
  CardDeckMenu menu_;
  CardDuelLook look_;
};

} // namespace dwe::app
