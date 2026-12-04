#include "TradeScreen.hpp"

#include <dwe/core/log.hpp>
#include <dwe/screens/screen_settings.hpp>

#include <cstddef>
#include <utility>

#include "TradePresenter.hpp"

namespace dwe::app {
namespace {

constexpr std::string_view Revision = "trade.revision";
// showMapheadSelection(0xc, 0xfd, 2, ...): yes and no.
constexpr std::int32_t ChoiceCount = 2;
constexpr std::int32_t Yes = 0;

} // namespace

TradeScreen::TradeScreen(TradeScreenDesc desc) : desc_(desc) {}

bool TradeScreen::take(const session::StoryScreenRequest& request,
                       const features::field::FieldQueries& field) {
  if (request.screen != session::StoryScreen::TradeShop) {
    return false;
  }
  visit_.waiting = request.waits;
  // openMojyamonShop reads the trader from variable 254 (setupBoxOrigin, showMapHeadTextbox): the
  // map's NPC with that script id, by its species.
  session::ItemTraderVisit visit;
  for (const auto& npc : field.map().npcs) {
    if (npc.scriptId == request.first && npc.digimon) {
      visit.traderSpecies = *npc.digimon;
    }
  }
  if (desc_.trader == nullptr || !desc_.trader->open(std::move(visit))) {
    return true;
  }
  visit_.cursor = {};
  visit_.choice = Yes;
  visit_.count = 1;
  visit_.phase = TradePhase::Greeting;
  // The trade_menu document draws the menu, its rules as script_common.c: renderHorizontalLine (a
  // dark line, a light one, a dark one).
  desc_.ui->show(TradeMenuDocument, true);
  return true;
}

void TradeScreen::press(const input::InputState& input) {
  if (visit_.phase != TradePhase::Closed) {
    visit_.jumpHeld = input.isDown("walk");
  }
  if (visit_.phase == TradePhase::Amount && input.wasPressed("extra")) {
    visit_.amount.act("extra");
  }
}

void TradeScreen::act(std::string_view action) {
  switch (visit_.phase) {
  case TradePhase::Closed:
    return;
  case TradePhase::Greeting:
    // tickConfirmDialogue: only confirm goes on; state 3 opens the menu.
    if (action == "confirm") {
      visit_.phase = TradePhase::List;
    }
    return;
  case TradePhase::List:
    actInList(action);
    return;
  case TradePhase::Amount:
    actInAmount(action);
    return;
  case TradePhase::Confirm:
    if (action == "confirm") {
      // State 4: the yes-or-no, on yes.
      visit_.choice = Yes;
      visit_.phase = TradePhase::Choice;
    }
    return;
  case TradePhase::Choice:
    if (action == "up" || action == "down") {
      // tickSelectionDialogue: the cursor wraps around.
      visit_.choice = (visit_.choice + (action == "up" ? ChoiceCount - 1 : 1)) % ChoiceCount;
    } else if (action == "confirm" && visit_.choice == Yes && visit_.count > 1) {
      // The bulk trade: that many state 5s at once; the first the bag refuses ends them.
      visit_.phase =
          desc_.trader->tradeMany(visit_.count) > 0 ? TradePhase::Thanks : TradePhase::BagFull;
    } else if (action == "confirm" && visit_.choice == Yes) {
      // State 5: the trade; the menu closes.
      visit_.phase = desc_.trader->trade() == session::TradeOutcome::Traded ? TradePhase::Thanks
                                                                            : TradePhase::BagFull;
    } else if (action == "confirm") {
      visit_.phase = TradePhase::Farewell;
    } else if (action == "cancel") {
      // tickSelectionDialogue: cancel answers the last choice, no, unless trigger 0x31 is set.
      if (desc_.trader->choiceCancellable()) {
        visit_.phase = TradePhase::Farewell;
      } else {
        refuse();
      }
    }
    return;
  case TradePhase::Thanks:
  case TradePhase::BagFull:
  case TradePhase::Farewell:
    // State 2: the last line closes the visit.
    if (action == "confirm") {
      close();
    }
    return;
  }
}

void TradeScreen::actInList(std::string_view action) {
  const std::int32_t count = static_cast<std::int32_t>(desc_.trader->rows().size());
  if (action == "cancel") {
    // State 6: the menu closes and the trader says goodbye.
    visit_.phase = TradePhase::Farewell;
  } else if (action == "up") {
    visit_.jumpHeld ? static_cast<void>(visit_.cursor.row = 0) : visit_.cursor.up();
  } else if (action == "down") {
    visit_.jumpHeld ? static_cast<void>(visit_.cursor.row = count > 0 ? count - 1 : 0)
                    : visit_.cursor.down(count);
  } else if (action == "confirm") {
    // tickMojyaTradeMenu: an item the bag holds goes on to the question; one it does not hold
    // only sounds (playSound(0, 0xb)).
    if (desc_.trader->offer(static_cast<std::size_t>(visit_.cursor.row))) {
      visit_.count = 1;
      // The bulk trade: an item the bag could trade more than once asks how many first.
      if (const std::int32_t limit = bulk_ ? desc_.trader->tradeLimit() : 0; limit > 1) {
        visit_.amount.reset(limit);
        visit_.phase = TradePhase::Amount;
        return;
      }
      visit_.phase = TradePhase::Confirm;
    } else {
      refuse();
    }
  }
}

void TradeScreen::actInAmount(std::string_view action) {
  if (visit_.amount.act(action)) {
    return;
  }
  if (action == "confirm") {
    visit_.count = visit_.amount.value;
    visit_.phase = TradePhase::Confirm;
  } else if (action == "cancel") {
    // Back to the list, as before the item was picked.
    visit_.count = 1;
    visit_.phase = TradePhase::List;
  }
}

void TradeScreen::refuse() {
  if (desc_.sound != nullptr) {
    const session::TraderSound& sound = desc_.trader->rules().refuseSound;
    desc_.sound->playSound(sound.slot, sound.sound);
  }
}

void TradeScreen::close() {
  desc_.ui->hide(TradeMenuDocument);
  desc_.trader->close();
  visit_.phase = TradePhase::Closed;
}

void TradeScreen::update(session::StoryScenes& scenes) {
  if (visit_.phase != TradePhase::Closed) {
    screens::publish(
        *desc_.ui,
        tradeSettings({.trader = *desc_.trader, .session = desc_.session, .species = species_},
                      visit_),
        Revision);
    return;
  }
  if (visit_.waiting) {
    visit_.waiting = false;
    scenes.screenClosed();
  }
}

} // namespace dwe::app
