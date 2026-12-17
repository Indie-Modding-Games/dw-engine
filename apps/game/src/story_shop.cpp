#include "story_shop.hpp"

#include <CoreLog.hpp>

#include <cstddef>
#include <cstdint>
#include <string>

namespace dwe::app {

namespace {

// getShopkeeperLine (script_common.c:1174): operand 0xFF is a shop without an owner.
constexpr std::int64_t StoryShopNoOwner = 0xFF;

} // namespace

bool StoryShop::take(const session::StoryScreenRequest& request, const FieldFeature& scene) {
  if (request.screen == session::StoryScreen::Stall) {
    openStall(request);
    return true;
  }
  const bool recycle = request.screen == session::StoryScreen::RecycleShop;
  if (request.screen != session::StoryScreen::Shop && !recycle) {
    return false;
  }
  session::ShopVisit visit{.ownerless = request.first == StoryShopNoOwner,
                           .keeperSpecies = {},
                           .recycle = recycle,
                           .stall = {}};
  // scriptIdToEntityId: the keeper is the map's NPC with that script id, by its species.
  for (const auto& npc : scene.queries().map().npcs) {
    if (!visit.ownerless && npc.scriptId == request.first && npc.digimon) {
      visit.keeperSpecies = *npc.digimon;
    }
  }
  core::logDebug("[port:shop] call_routine 8 (script_interp.c:430): {}shop of script id {}, "
                 "keeper '{}'",
                 recycle ? "recycle " : "", request.first, visit.keeperSpecies);
  if (shop_ != nullptr) {
    shop_->open(visit);
  }
  waiting_ = request.waits;
  return true;
}

void StoryShop::openStall(const session::StoryScreenRequest& request) {
  core::logDebug("[mod:story] call_routine {}: stall {}", request.routine, request.first);
  if (shop_ != nullptr && request.first >= 0) {
    shop_->open({.ownerless = true,
                 .keeperSpecies = {},
                 .recycle = false,
                 .stall = static_cast<std::size_t>(request.first)});
  }
  waiting_ = request.waits;
}

void StoryShop::update(session::StoryScenes& scenes) {
  // A visit that did not open (no shop section, the recycle shop) is over at once.
  if (waiting_ && (shop_ == nullptr || !shop_->visit())) {
    waiting_ = false;
    scenes.screenClosed();
  }
}

} // namespace dwe::app
