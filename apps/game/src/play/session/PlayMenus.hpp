#pragma once

#include <ShopJobRulesPanel.hpp>

#include "calendar/CalendarPage.hpp"
#include "collections/CollectionViews.hpp"
#include "dev/tools/DevMenuScreen.hpp"
#include "gym/training/GymScreen.hpp"
#include "inventory/bag/DiscardScreen.hpp"
#include "inventory/field_items/ItemKeeperScreen.hpp"
#include "jukebox/music/JukeboxScreen.hpp"
#include "shop/shops/ShopHaggleScreen.hpp"
#include "shop/shops/ShopScreen.hpp"

namespace dwe::app {

struct PlayCore;

// The menus the story and the field open: the shops, the shop job, the gym, the item keeper, the
// discard menu, the jukebox, the developer menu, the collections screen and the calendar.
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
  CollectionViews collectionViews;
  CalendarPage calendarPage;
};

} // namespace dwe::app
