#include <BattleAdapter.hpp>
#include <CardsAdapter.hpp>
#include <CoreError.hpp>
#include <DigimonTable.hpp>
#include <EvolutionAdapter.hpp>
#include <FieldNpcSpawns.hpp>
#include <InventoryAdapter.hpp>
#include <MapDocument.hpp>
#include <RaiseTable.hpp>
#include <ScreenSettings.hpp>
#include <SessionFieldFacts.hpp>
#include <SessionMapHeadLines.hpp>
#include <ShopJobAdapter.hpp>
#include <StoryAdapter.hpp>
#include <StoryGameOrders.hpp>
#include <StoryScenes.hpp>
#include <VirtualFileSystem.hpp>

#include <cstddef>

#include "coop/trades/BulkTrades.hpp"
#include "coop/world/CoopContacts.hpp"
#include "field_care.hpp"
#include "fishing/fishing/FishingScreen.hpp"
#include "gym/training/GymScreen.hpp"
#include "inventory/field_items/ItemKeeperScreen.hpp"
#include "partner/PartnerMenuController.hpp"
#include "partner/menu/PartnerMenu.hpp"
#include "play/PlayRoutes.hpp"
#include "play/RulesetSpecies.hpp"
#include "play/session/PlayChoices.hpp"
#include "play/session/PlayHudMarks.hpp"
#include "play/session/PlayParts.hpp"
#include "play/session/PlayQueries.hpp"
#include "play/session/PlayViews.hpp"
#include "session_start.hpp"
#include "shop/shops/ShopHaggleScreen.hpp"
#include "shop/shops/ShopScreen.hpp"
#include "story/scenes/StoryFieldLink.hpp"
#include "story_set_command.hpp"
#include "tournament/bracket/TournamentScheduleScreen.hpp"

namespace dwe::app {

screens::ScreenSettings PlayView::partnerStatus() const {
  return parts_.hud.partnerMenu.statusSettings();
}

const game::story::StoryState* PlayView::storyState() const {
  return parts_.core.game.systems.world.story != nullptr ? &parts_.core.game.systems.world.story->state()
                                                   : nullptr;
}

core::Result<assets::RaiseTable>
PlayView::raiseTable(const assets::VirtualFileSystem& files) const {
  return parts_.core.species.raiseTable(files);
}

bool PlayHolds::holdsMenu() const {
  // The item keeper, the discard menu and the shop's list read pause (P) for an item's
  // description.
  return playing::takesText(parts_) || parts_.menus.gymScreen.active() ||
         parts_.menus.itemKeeperScreen.active() || parts_.menus.discardScreen.active() ||
         parts_.venues.scheduleScreen.active() || parts_.menus.shopScreen.holdsPause();
}

} // namespace dwe::app
