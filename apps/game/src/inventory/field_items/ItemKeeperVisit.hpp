#pragma once

#include <dwe/assets/item_table.hpp>
#include <dwe/session/item_keeper.hpp>

#include <cstdint>
#include <optional>

#include "KeeperListView.hpp"
#include "confirm_repeat.hpp"

namespace dwe::app {

enum class ItemKeeperPhase : std::uint8_t { Closed, Ask, Choice, Windows, Description, Farewell };

// Where an open keeper visit stands.
struct ItemKeeperVisit {
  ItemKeeperPhase phase = ItemKeeperPhase::Closed;
  // MAIN_D_80134F90: the window the player works in.
  session::KeeperSide side = session::KeeperSide::Kept;
  KeeperListView kept;
  KeeperListView bag;
  // The choice's row: 0 yes, 1 no.
  std::int32_t choice = 0;
  // R1 (here the walk button) held: up and down jump to the ends.
  bool jumpHeld = false;
  // The item whose description is open.
  std::optional<assets::ItemHandle> described;
  // The confirm held: moves one at once and then, while held, moves more, slow to quick.
  ConfirmRepeat confirm;

  [[nodiscard]] KeeperListView& list(session::KeeperSide of) {
    return of == session::KeeperSide::Kept ? kept : bag;
  }
};

} // namespace dwe::app
