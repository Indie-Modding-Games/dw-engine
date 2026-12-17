#include "ItemKeeperScreen.hpp"

#include <CoreLog.hpp>
#include <ScreenSettings.hpp>

#include <algorithm>
#include <cstddef>
#include <string>
#include <vector>

#include "ItemKeeperPresenter.hpp"
#include "common.hpp"

namespace dwe::app {
namespace {

using session::KeeperAmount;
using session::KeeperRow;
using session::KeeperSide;

constexpr std::string_view KeeperRevision = "item_keeper.revision";
// showMapheadSelection: yes and no.
constexpr std::int32_t KeeperChoiceCount = 2;

std::optional<std::int32_t> indexOf(const std::vector<KeeperRow>& rows, assets::ItemHandle item) {
  const auto found = std::ranges::find(rows, item, &KeeperRow::item);
  if (found == rows.end()) {
    return std::nullopt;
  }
  return static_cast<std::int32_t>(found - rows.begin());
}

std::optional<std::int32_t> indexOf(const std::vector<std::optional<KeeperRow>>& rows,
                                    assets::ItemHandle item) {
  for (std::size_t i = 0; i < rows.size(); ++i) {
    if (rows[i] && rows[i]->item == item) {
      return static_cast<std::int32_t>(i);
    }
  }
  return std::nullopt;
}

} // namespace

ItemKeeperScreen::ItemKeeperScreen(ItemKeeperScreenDesc desc) : desc_(desc) {}

void ItemKeeperScreen::update() {
  if (desc_.keeper == nullptr) {
    return;
  }
  if (visit_.phase == ItemKeeperPhase::Closed && desc_.keeper->visit()) {
    // tickItemKeeper state 0: the question.
    visit_.side = KeeperSide::Kept;
    visit_.kept = {};
    visit_.bag = {};
    visit_.choice = 0;
    visit_.described.reset();
    visit_.phase = ItemKeeperPhase::Ask;
    desc_.ui->show(ItemKeeperDocument, true);
    core::logDebug("[port:keeper] tickItemKeeper (shop/script_menu.c:892): state 0, {} kept",
                   desc_.keeper->store().keptRows().size());
  }
  if (visit_.phase != ItemKeeperPhase::Closed) {
    screens::publish(*desc_.ui, itemKeeperSettings(*desc_.keeper, species_, visit_),
                     KeeperRevision);
  }
}

void ItemKeeperScreen::press(const input::InputState& input) {
  if (visit_.phase == ItemKeeperPhase::Closed) {
    return;
  }
  visit_.jumpHeld = input.isDown("walk");
  // The keyboard's Escape leaves too, as the one key players try first.
  if (input.wasPressed("settings") && visit_.phase != ItemKeeperPhase::Ask) {
    act("cancel");
    visit_.confirm.stop();
    return;
  }
  if (visit_.phase == ItemKeeperPhase::Description) {
    if (input.wasPressed("pause") || input.wasPressed("menu") || input.wasPressed("alt") ||
        input.wasPressed("extra")) {
      act("cancel");
    }
    visit_.confirm.stop();
    return;
  }
  if (visit_.phase != ItemKeeperPhase::Windows) {
    visit_.confirm.stop();
    return;
  }
  // The confirm's hold: one item on the press, more as the button stays down, quickening. Done
  // before the empty-list guard so a hold that runs out of rows stops cleanly on the next tick.
  const int moves =
      visit_.confirm.tick(input.isDown("confirm"), input.wasPressed("confirm"), TickSeconds);
  // tickItemKeeperWindow: the alternative button moves ten, square the whole stack and Start opens
  // the item's description (here alt, extra and pause).
  if (keeperRowCount(*desc_.keeper, visit_.side) == 0) {
    visit_.confirm.stop();
    return;
  }
  if (input.wasPressed("alt")) {
    moveRow(KeeperAmount::Ten);
    return;
  }
  if (input.wasPressed("extra")) {
    moveRow(KeeperAmount::Stack);
    return;
  }
  if (input.wasPressed("pause")) {
    openDescription();
    visit_.confirm.stop();
    return;
  }
  for (int moved = 0; moved < moves; ++moved) {
    moveRow(KeeperAmount::One);
  }
}

void ItemKeeperScreen::act(std::string_view action) {
  switch (visit_.phase) {
  case ItemKeeperPhase::Closed:
    return;
  case ItemKeeperPhase::Ask:
    if (action == "confirm") {
      // State 3: the yes-or-no choice.
      visit_.phase = ItemKeeperPhase::Choice;
      visit_.choice = 0;
    }
    return;
  case ItemKeeperPhase::Choice:
    if (action == "up" || action == "down") {
      visit_.choice =
          std::clamp(visit_.choice + (action == "up" ? -1 : 1), 0, KeeperChoiceCount - 1);
    } else if (action == "confirm" && visit_.choice == 0) {
      // State 4: the windows, with what each holds.
      visit_.phase = ItemKeeperPhase::Windows;
    } else if (action == "confirm" || action == "cancel") {
      visit_.phase = ItemKeeperPhase::Farewell;
    }
    return;
  case ItemKeeperPhase::Windows:
    actInWindows(action);
    return;
  case ItemKeeperPhase::Description:
    // tickItemMenuDescriptionBox: any button closes it. The document also turns pause into "menu"
    // in the tick that opened the box; press() closes it on pause and menu instead.
    if (action == "menu") {
      return;
    }
    visit_.described.reset();
    visit_.phase = ItemKeeperPhase::Windows;
    return;
  case ItemKeeperPhase::Farewell:
    if (action == "confirm" || action == "cancel") {
      finish();
    }
    return;
  }
}

void ItemKeeperScreen::actInWindows(std::string_view action) {
  if (action == "cancel") {
    // State 6 then 5: the windows close and the keeper says goodbye.
    visit_.phase = ItemKeeperPhase::Farewell;
    return;
  }
  if (action == "left") {
    visit_.side = KeeperSide::Kept;
    return;
  }
  if (action == "right") {
    visit_.side = KeeperSide::Bag;
    return;
  }
  const std::int32_t count = keeperRowCount(*desc_.keeper, visit_.side);
  if (count == 0) {
    return;
  }
  KeeperListView& shown = visit_.list(visit_.side);
  if (action == "confirm") {
    // The confirm's move is the screen's press(), which also repeats while the button is held; the
    // "confirm" the document forwards does nothing here, so a tap moves once, not twice.
    return;
  }
  if (action == "up") {
    visit_.jumpHeld ? shown.toTop() : static_cast<void>(shown.up());
  } else if (action == "down") {
    visit_.jumpHeld ? shown.toBottom(count) : static_cast<void>(shown.down(count));
  }
}

void ItemKeeperScreen::moveRow(KeeperAmount amount) {
  session::ItemKeeper& keeper = *desc_.keeper;
  const std::optional<KeeperRow> row =
      keeperRowAt(*desc_.keeper, visit_.side, visit_.list(visit_.side).index());
  if (!row || !keeper.store().move(visit_.side, *row, amount)) {
    return;
  }
  // keeperScrollLeftToItem and keeperScrollRightToItem: both windows show the item moved.
  const std::vector<KeeperRow> kept = keeper.store().keptRows();
  const std::vector<std::optional<KeeperRow>> bag = keeper.store().bagRows();
  visit_.kept.scrollTo(indexOf(kept, row->item), static_cast<std::int32_t>(kept.size()), true);
  visit_.bag.scrollTo(indexOf(bag, row->item), static_cast<std::int32_t>(bag.size()), false);
}

void ItemKeeperScreen::openDescription() {
  const std::optional<KeeperRow> row =
      keeperRowAt(*desc_.keeper, visit_.side, visit_.list(visit_.side).index());
  if (!row) {
    return;
  }
  visit_.described = row->item;
  visit_.phase = ItemKeeperPhase::Description;
}

void ItemKeeperScreen::finish() {
  desc_.ui->hide(ItemKeeperDocument);
  desc_.keeper->close();
  visit_.phase = ItemKeeperPhase::Closed;
}

} // namespace dwe::app
