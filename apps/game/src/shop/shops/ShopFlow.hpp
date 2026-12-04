#pragma once

#include <dwe/assets/digimon_table.hpp>
#include <dwe/session/game_session.hpp>
#include <dwe/session/inventory_adapter.hpp>
#include <dwe/session/shop_counter.hpp>
#include <dwe/ui/ui.hpp>

#include <cstdint>
#include <string_view>

#include "ShopVisit.hpp"

namespace dwe::app {

inline constexpr std::string_view ShopMenuDocument = "shop_menu";

struct ShopScreenDesc {
  // They must outlive the screen; without a shop the screen never opens.
  session::GameSession* session = nullptr;
  session::ShopCounter* shop = nullptr;
  ui::Ui* ui = nullptr;
  // The bag's rules, for the partner's favourite food the list marks; none marks nothing.
  const session::InventoryAdapter* inventory = nullptr;
  // The species table, for the descriptions that name a species.
  const assets::DigimonTable* species = nullptr;
};

// The steps of a shop visit (script_common.c: openShop): the keeper's lines, the choice, the
// lists and the amount box, over the session's ShopCounter.
class ShopFlow {
public:
  explicit ShopFlow(ShopScreenDesc desc) : desc_(desc) {}

  [[nodiscard]] const ShopScreenDesc& desc() const { return desc_; }
  void setSpecies(const assets::DigimonTable* species) { desc_.species = species; }
  [[nodiscard]] const ShopVisit& visit() const { return visit_; }
  [[nodiscard]] bool active() const { return visit_.phase != ShopPhase::Closed; }

  void start();
  // The player read the keeper's line.
  void next();
  void choose(std::int32_t choice);
  void setCursor(std::int32_t row) { visit_.cursor = row; }
  void pick(std::int32_t row);
  void moveAmount(std::int32_t delta);
  void takeMostAmount();
  void confirm();
  void back();
  // Pause opens and closes the description box, the menu button backs out (tickItemMenu).
  void press(bool pause, bool menu);

private:
  void showList(ShopMode mode);
  void leave();
  void finish();

  ShopScreenDesc desc_;
  ShopVisit visit_;
};

} // namespace dwe::app
