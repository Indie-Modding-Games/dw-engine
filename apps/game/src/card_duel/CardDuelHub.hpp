#pragma once

#include <CardDuelCards.hpp>
#include <CardDuelRules.hpp>
#include <CommandId.hpp>
#include <RouteTable.hpp>
#include <Ui.hpp>
#include <UiValue.hpp>

#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>

#include "card_deck/QuickDecks.hpp"

namespace dwe::assets {
class VirtualFileSystem;
}

namespace dwe::app {

class CardDeckScreen;
class CardDuelScreen;

inline constexpr std::string_view CardDuelHubCardsSetting = "card_duel_hub.cards";

struct CardDuelHubDeps {
  ui::Ui& ui;
  const assets::VirtualFileSystem& files;
  CardDuelScreen& screen;
  CardDeckScreen& builder;
  // The ruleset whose card_duel section gives the decks (the mode's).
  std::string ruleset;
  // The first quick duel's seed (--seed), so that a route plays the same every run; else the
  // clock's.
  std::optional<std::uint64_t> seed;
  // Where the mode's decks are kept; nothing for runs that must not touch the user's.
  std::optional<std::filesystem::path> decksFile;
};

// The card mode's hub (card_duel_hub, --mode cards), with no game: a quick duel of the deck in
// use against one of the training decks, the deck builder, or quitting. The card
// pack and the rules are read on the first button.
class CardDuelHub {
public:
  static constexpr std::string_view Name = "card_duel_hub";
  static constexpr auto routes() {
    return routing::commands(
        routing::on<contract::CommandId::CardDuelHubAction>(&CardDuelHub::onAction));
  }

  explicit CardDuelHub(CardDuelHubDeps deps) : deps_{std::move(deps)} {}

  // Tells the hub's document whether the card pack is there.
  void publish();
  void onAction(const ui::UiValue& value);
  // duel or deck.
  void act(std::string_view action);

private:
  [[nodiscard]] bool load();
  void startDuel();
  void openDecks();

  CardDuelHubDeps deps_;
  std::optional<game::card_duel::CardDuelData> data_;
  std::optional<game::card_duel::CardDuelRules> rules_;
  std::optional<QuickDecks> decks_;
  bool loaded_ = false;
  std::uint64_t duels_ = 0;
};

} // namespace dwe::app
