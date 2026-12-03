#pragma once

#include <dwe/assets/digimon_table.hpp>
#include <dwe/assets/item_table.hpp>
#include <dwe/game/battle/rules.hpp>
#include <dwe/game/inventory/inventory.hpp>
#include <dwe/platform/window.hpp>
#include <dwe/screens/partner_status_view.hpp>
#include <dwe/session/partner_moves.hpp>
#include <dwe/ui/ui.hpp>

#include <cstddef>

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
  // The bag's commands; false for the others.
  bool handle(const ui::UiCommand& command, ui::Ui& ui);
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

// Applies a menu command and publishes the resulting state. Returns false for quit.
bool applyDemoCommand(const ui::UiCommand& command, ui::Ui& ui, platform::Window& window,
                      DemoDisplaySettings& settings, DemoBag* bag, DemoTechniques* techniques);

// Logs where the entries of the menu's page are, for scripted clicks.
void logMenuLayout(const ui::Ui& ui);

// What the UI costs the CPU each frame (markers, layout and recording its draws), logged every few
// seconds.
class UiCost {
public:
  void add(double seconds, std::size_t draws);

private:
  static constexpr int ReportFrames = 300;
  double total_ = 0.0;
  double worst_ = 0.0;
  std::size_t draws_ = 0;
  int frames_ = 0;
};

} // namespace dwe::app
