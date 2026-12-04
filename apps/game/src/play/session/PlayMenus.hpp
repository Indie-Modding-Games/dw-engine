#pragma once

#include "dev/tools/DevMenuScreen.hpp"
#include "gym/training/GymScreen.hpp"
#include "inventory/bag/DiscardScreen.hpp"
#include "inventory/field_items/ItemKeeperScreen.hpp"
#include "jukebox/music/JukeboxScreen.hpp"
#include "shop/shops/ShopHaggleScreen.hpp"
#include "shop/shops/ShopScreen.hpp"
#include "shop_job/job/ShopJobRulesPanel.hpp"

namespace dwe::app {

struct PlayCore;

// The menus the story and the field open: the shops, the shop job, the gym, the item keeper, the
// discard menu, the jukebox and the developer menu.
struct PlayMenus {
  explicit PlayMenus(PlayCore& core);

  // The improved shop job's rules panel and counter (game::shop_job).
  ShopJobRulesPanel shopJobRules;
  ShopHaggleScreen shopHaggleScreen;
  GymScreen gymScreen;
  ShopScreen shopScreen;
  DevMenuScreen devMenu;
  ItemKeeperScreen itemKeeperScreen;
  DiscardScreen discardScreen;
  JukeboxScreen jukeboxScreen;
};

} // namespace dwe::app
