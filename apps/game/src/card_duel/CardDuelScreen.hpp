#pragma once

#include <CardDuelCards.hpp>
#include <CardDuelMatch.hpp>
#include <CommandId.hpp>
#include <CoreError.hpp>
#include <Ui.hpp>

#include <cstdint>
#include <optional>
#include <string_view>

#include "CardDuelActing.hpp"
#include "CardDuelLook.hpp"
#include "CardDuelTable.hpp"
#include "core/ui/ActionMenuRoutes.hpp"

namespace dwe::app {

struct UserConfig;

inline constexpr std::string_view CardDuelDocument = "card_duel";
// Sent by a UI that draws How to play as a duel shows.
inline constexpr std::string_view GuideReadyAction = "guide_ready";

struct CardDuelShown {
  CardDuelLook look;
  // The duels started so far.
  std::uint32_t duels = 0;
  CardDuelActing acting;
};

// The card duel's screen for the whole run (Composition::cardDuel): the card mode's hub and the
// card dispenser of the island both open it. It shows a duel against the computer, a deck or How to
// play on the card_duel document, every button of which comes back as card_duel_action; once it
// closes the opener takes the duel's result.
class CardDuelScreen
    : public ActionMenuRoutes<CardDuelScreen, contract::CommandId::CardDuelAction> {
public:
  explicit CardDuelScreen(ui::Ui& ui) : ui_{ui} {}

  // The player's settings, where it is kept that How to play was shown: it opens by itself over the
  // first duel, once the UI says that it draws it (GuideReadyAction). Without them, or in a run
  // that keeps no settings, it never does. `actors` draws the creatures of a table live.
  void keepIn(UserConfig* config, CardDuelActors* actors = nullptr);
  [[nodiscard]] bool guideDue() const;

  // The data must outlive the screen's view.
  core::Result<void> startDuel(const game::card_duel::CardDuelData& data,
                               const game::card_duel::MatchSetup& setup, CardDuelLook look,
                               const game::card_duel::CardLesson* lesson = nullptr);
  void showDeck(const game::card_duel::CardDuelData& data, const CardDuelCards& deck,
                CardDuelLook look);
  void showGuide(const game::card_duel::CardDuelData& data, CardDuelLook look);
  [[nodiscard]] bool active() const { return table_.view() != CardDuelView::Closed; }
  void act(std::string_view action);
  // The result of the duel that closed since the last call (a deck shown gives none).
  [[nodiscard]] std::optional<game::card_duel::MatchResult> takeFinished();
  [[nodiscard]] const CardDuelTable& table() const { return table_; }
  [[nodiscard]] const CardDuelShown& shown() const { return shown_; }

private:
  void open();
  void publish();
  void offerGuide();
  void guideShown();

  ui::Ui& ui_;
  UserConfig* config_ = nullptr;
  CardDuelTable table_;
  CardDuelShown shown_;
  std::optional<game::card_duel::MatchResult> finished_;
};

} // namespace dwe::app
