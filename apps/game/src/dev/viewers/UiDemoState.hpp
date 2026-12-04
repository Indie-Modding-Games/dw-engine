#pragma once

#include <BattleRules.hpp>
#include <DigimonTable.hpp>
#include <Inventory.hpp>
#include <ItemTable.hpp>
#include <Ui.hpp>
#include <dwe/screens/partner_status_view.hpp>
#include <dwe/session/partner_moves.hpp>

namespace dwe::app {

struct DemoDisplaySettings {
  bool fullscreen = false;
  double uiScale = 1.0;
};

// The preview owns this state; it is never loaded from or written to a player's save.
struct DemoBag {
  assets::ItemTable items;
  game::inventory::Inventory inventory;

  void publish(ui::Ui& ui) const;
};

// The editor's isolated state; it uses the same operations as BattleAdapter, without a session or
// saves.
struct DemoTechniques {
  assets::DigimonRow species;
  game::battle::MoveCatalog catalog;
  session::PartnerMoves moves;
  screens::PartnerStatusView status;

  void publish(ui::Ui& ui);
  void toggle(ui::Ui& ui, session::MoveSlot slot);
};

} // namespace dwe::app
