#pragma once

#include <dwe/assets/digimon_table.hpp>
#include <dwe/input/input_state.hpp>
#include <dwe/session/item_keeper.hpp>
#include <dwe/ui/ui.hpp>

#include <string_view>

#include "ItemKeeperVisit.hpp"
#include "KeeperListView.hpp"
#include "core/ui/ActionMenuRoutes.hpp"

namespace dwe::app {

inline constexpr std::string_view ItemKeeperDocument = "item_keeper";

struct ItemKeeperScreenDesc {
  // They must outlive the screen; without a keeper the screen never opens.
  session::ItemKeeper* keeper = nullptr;
  ui::Ui* ui = nullptr;
};

// The item keeper the story opens (shop/script_menu.c: tickItemKeeper, createItemKeepWindow,
// tickItemKeeperWindow), on the item_keeper document: the keeper asks, the player says yes or no,
// and on yes moves items between the keeper's window (left) and the bag's (right) until cancel;
// the farewell closes the visit. The field and the game time wait meanwhile.
class ItemKeeperScreen
    : public ActionMenuRoutes<ItemKeeperScreen, contract::CommandId::ItemKeeperAction> {
public:
  explicit ItemKeeperScreen(ItemKeeperScreenDesc desc);

  void setSpecies(const assets::DigimonTable* species) { species_ = species; }
  // Whether a visit is open: the field, the game time and the game's menu wait meanwhile.
  [[nodiscard]] bool active() const { return visit_.phase != ItemKeeperPhase::Closed; }
  // One item_keeper_action of the document (up, down, left, right, confirm, cancel, menu).
  void act(std::string_view action);
  // Once per engine tick: the buttons the menus do not navigate with (move by tens, move all,
  // the item's description, the jump to the ends).
  void press(const input::InputState& input);
  // Once per frame: opens the document when the story opened a visit, and publishes the screen.
  void update();

private:
  void actInWindows(std::string_view action);
  void moveRow(session::KeeperAmount amount);
  void openDescription();
  void finish();

  ItemKeeperScreenDesc desc_;
  const assets::DigimonTable* species_ = nullptr;
  ItemKeeperVisit visit_;
};

} // namespace dwe::app
