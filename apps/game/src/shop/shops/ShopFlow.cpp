#include "ShopFlow.hpp"

#include <CoreLog.hpp>

#include <algorithm>
#include <cstddef>
#include <vector>

#include "ShopPresenter.hpp"

namespace dwe::app {
namespace {

// The choice line's options, in the order of openShop's states 4 to 6.
enum class Choice : std::uint8_t { Buy, Sell, Leave };

} // namespace

void ShopFlow::start() {
  visit_.restart();
  desc_.ui->show(ShopMenuDocument, true);
  // openShop state 0: a keeper with nothing in stock says so and the visit ends.
  const auto stock = desc_.shop->trade().stock();
  const session::ShopLines& lines = desc_.shop->rules().lines;
  core::logDebug("[port:shop] openShop (script_common.c:1618): state 0, {} items in stock",
                 stock.size());
  if (desc_.shop->atStall()) {
    // A stall opens on its list with the money up, and leaving the list leaves the stall.
    visit_.bitsShown = true;
    showList(ShopMode::Buy);
  } else if (stock.empty()) {
    visit_.talk(lines.nothingToSell, ShopAfter::Close);
  } else {
    visit_.talk(lines.greeting, ShopAfter::Choice);
  }
}

void ShopFlow::next() {
  if (visit_.phase != ShopPhase::Talk) {
    return;
  }
  switch (visit_.after) {
  case ShopAfter::Close:
    finish();
    break;
  case ShopAfter::SoldOut:
    // openRecycleShop state 9: it has nothing left, and the farewell follows.
    visit_.talk(desc_.shop->rules().lines.soldOut, ShopAfter::Leave);
    break;
  case ShopAfter::Leave:
    leave();
    break;
  case ShopAfter::Choice:
    visit_.setPhase(ShopPhase::Choice);
    break;
  }
}

void ShopFlow::choose(std::int32_t choice) {
  if (visit_.phase != ShopPhase::Choice || choice < 0 ||
      choice > static_cast<std::int32_t>(Choice::Leave)) {
    return;
  }
  // openRecycleShop: its choice is buy or leave.
  if (desc_.shop->recycling() && choice == static_cast<std::int32_t>(Choice::Sell)) {
    choice = static_cast<std::int32_t>(Choice::Leave);
  }
  switch (static_cast<Choice>(choice)) {
  case Choice::Buy:
    showList(ShopMode::Buy);
    break;
  case Choice::Sell:
    showList(ShopMode::Sell);
    break;
  case Choice::Leave:
    leave();
    break;
  }
}

void ShopFlow::showList(ShopMode mode) {
  // openShop states 4 and 5: shopFillBuyItemList, shopFillSellItemList. The keeper's line comes
  // with the list and needs no press (SCRIPT_TEXTBOX_MODE 3: script_textbox.c:
  // tickBackgroundDialogue goes on once the page is out; the engine prints it whole at once).
  visit_.mode = mode;
  const session::ShopLines& lines = desc_.shop->rules().lines;
  visit_.line = mode == ShopMode::Buy ? lines.buyPrompt : lines.sellPrompt;
  visit_.setPhase(ShopPhase::List);
}

void ShopFlow::pick(std::int32_t row) {
  if (visit_.phase != ShopPhase::List) {
    return;
  }
  const std::vector<ShopRow> shown = shopRows(*desc_.shop, visit_.mode);
  if (row < 0 || static_cast<std::size_t>(row) >= shown.size() ||
      !shown[static_cast<std::size_t>(row)].enabled) {
    return;
  }
  visit_.picked = shown[static_cast<std::size_t>(row)].item;
  if (shopMostAmount(desc_, visit_) < 1) {
    visit_.picked.reset();
    return;
  }
  // createItemMenuAmountBox (script_common.c:1964): the box starts at one.
  visit_.amount = 1;
  visit_.setPhase(ShopPhase::Amount);
}

void ShopFlow::moveAmount(std::int32_t delta) {
  if (visit_.phase != ShopPhase::Amount) {
    return;
  }
  // tickItemMenuAmountBox: up and down move by one, the other buttons by the step; the amount stays
  // between one and the most.
  visit_.amount = std::clamp(visit_.amount + delta, 1, std::max(1, shopMostAmount(desc_, visit_)));
}

void ShopFlow::takeMostAmount() {
  if (visit_.phase == ShopPhase::Amount) {
    visit_.amount = shopMostAmount(desc_, visit_);
  }
}

void ShopFlow::confirm() {
  if (visit_.phase != ShopPhase::Amount || !visit_.picked) {
    return;
  }
  session::GameSession& session = *desc_.session;
  const session::ShopLines& lines = desc_.shop->rules().lines;
  std::int32_t line = lines.thanks;
  if (visit_.mode == ShopMode::Buy) {
    auto bought = desc_.shop->trade().buy(session, *visit_.picked, visit_.amount);
    if (!bought) {
      core::logWarning("[port:shop] tickItemMenuAmountBox: {}", bought.error().message);
      visit_.setPhase(ShopPhase::List);
      return;
    }
    // openShop state 7: a baby partner's purchase says what the discount saved.
    visit_.saved = bought->saved;
    if (bought->saved > 0) {
      line = lines.discount;
    }
  } else if (auto sold = desc_.shop->trade().sell(session, *visit_.picked, visit_.amount); !sold) {
    core::logWarning("[port:shop] tickItemMenuAmountBox: {}", sold.error().message);
    visit_.setPhase(ShopPhase::List);
    return;
  }
  visit_.traded = true;
  visit_.picked.reset();
  if (desc_.shop->atStall()) {
    visit_.setPhase(ShopPhase::List);
    return;
  }
  // openRecycleShop state 7: once the recycle shop has nothing left it says so and the visit ends.
  const bool soldOut = desc_.shop->recycling() && desc_.shop->trade().stock().empty();
  visit_.talk(line, soldOut ? ShopAfter::SoldOut : ShopAfter::Choice);
}

void ShopFlow::back() {
  switch (visit_.phase) {
  case ShopPhase::Amount:
    visit_.picked.reset();
    visit_.setPhase(ShopPhase::List);
    break;
  case ShopPhase::Description:
    // tickItemMenuDescriptionBox: the box closes and the list takes the buttons again.
    visit_.setPhase(ShopPhase::List);
    break;
  case ShopPhase::List:
    if (desc_.shop->atStall()) {
      finish();
      break;
    }
    // openShop state 8: "anything else?" and the choice again.
    visit_.talk(desc_.shop->rules().lines.anythingElse, ShopAfter::Choice);
    break;
  case ShopPhase::Choice:
    leave();
    break;
  case ShopPhase::Talk:
  case ShopPhase::Closed:
    break;
  }
}

void ShopFlow::press(bool pause, bool menu) {
  if (visit_.phase == ShopPhase::Description && (pause || menu)) {
    // tickItemMenuDescriptionBox: confirm, cancel or Start closes it (the document takes the
    // first two).
    visit_.setPhase(ShopPhase::List);
  } else if (visit_.phase == ShopPhase::List && menu) {
    back();
  } else if (visit_.phase == ShopPhase::List && pause) {
    // tickItemMenu: Start opens the description of the item under the cursor
    // (createItemMenuDescriptionBox), none on an empty row.
    const std::vector<ShopRow> shown = shopRows(*desc_.shop, visit_.mode);
    if (visit_.cursor >= 0 && static_cast<std::size_t>(visit_.cursor) < shown.size()) {
      visit_.setPhase(ShopPhase::Description);
    }
  }
}

void ShopFlow::leave() {
  // openShop state 6: the money box closes (triggerBoxCloseFlag(2)) and the farewell says whether
  // the player traded.
  visit_.bitsShown = false;
  const session::ShopLines& lines = desc_.shop->rules().lines;
  visit_.talk(visit_.traded ? lines.farewellAfterTrade : lines.farewell, ShopAfter::Close);
}

void ShopFlow::finish() {
  visit_.bitsShown = false;
  desc_.ui->hide(ShopMenuDocument);
  desc_.shop->close();
  visit_.setPhase(ShopPhase::Closed);
}

} // namespace dwe::app
