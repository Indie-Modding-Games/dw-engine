#pragma once

#include <CommandRouter.hpp>
#include <dwe/assets/digimon_table.hpp>
#include <dwe/core/error.hpp>
#include <dwe/input/input_state.hpp>

#include "ShopController.hpp"
#include "ShopFlow.hpp"

namespace dwe::app {

// The shop the story opens (script_common.c: openShop), on the shop_menu document: the keeper
// greets, the player buys or sells with the amount box (createItemMenuAmountBox,
// tickItemMenuAmountBox) and leaves; the field and the game time wait meanwhile. In the list, pause
// (Start) opens the description of the item under the cursor (tickItemMenu,
// createItemMenuDescriptionBox). The visit is the session's ShopCounter's; this screen closes it
// when the player leaves. It also publishes what shop extras show (an engine improvement, off
// unless turned on, which the document applies by itself: the shop_extras setting): the focused
// item's description under the list, how many of each the bag holds and the money a trade leaves.
class ShopScreen {
public:
  explicit ShopScreen(ShopScreenDesc desc) : flow_(desc) {}
  ShopScreen(const ShopScreen&) = delete;
  ShopScreen& operator=(const ShopScreen&) = delete;
  ShopScreen(ShopScreen&&) = delete;
  ShopScreen& operator=(ShopScreen&&) = delete;
  ~ShopScreen() = default;

  // The species table, for the descriptions that name a species.
  void setSpecies(const assets::DigimonTable* species) { flow_.setSpecies(species); }

  // Whether a visit is open: the field and the game time wait meanwhile.
  [[nodiscard]] bool active() const { return flow_.active(); }
  // Whether pause belongs to the shop: in the list (it opens an item's description) and while the
  // description is up (it closes it), so the game's pause box does not open over it.
  [[nodiscard]] bool holdsPause() const;
  // Adds the shop menu's routes (ShopController); the screen lives as long as the router.
  core::Result<void> addRoutes(routing::CommandRouter& router) { return router.add(controller_); }
  // Once per engine tick: pause opens and closes the description box.
  void press(const input::InputState& input);
  // Once per frame: opens the document when the story opened a visit, and publishes the screen.
  void update();

private:
  ShopFlow flow_;
  ShopController controller_{flow_};
};

} // namespace dwe::app
