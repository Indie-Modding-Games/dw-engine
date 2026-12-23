#include "StoryShopScreen.hpp"

#include <algorithm>
#include <utility>

namespace dwe::app {

bool StoryShopScreen::take(const session::StoryScreenRequest& request,
                           const features::field::FieldQueries& field) {
  if (!std::ranges::contains(serves_, request.screen)) {
    return false;
  }
  waiting_ = request.waits;
  StoryShopKeeper keeper{.screen = request.screen,
                         .scriptId = request.first,
                         .second = request.second,
                         .species = {},
                         .mapId = field.map().id};
  for (const auto& npc : field.map().npcs) {
    if (npc.scriptId == request.first && npc.digimon) {
      keeper.species = *npc.digimon;
    }
  }
  open(keeper);
  return true;
}

void StoryShopScreen::update(session::StoryScenes& scenes) {
  if (active()) {
    publish();
    return;
  }
  if (std::exchange(waiting_, false)) {
    scenes.screenClosed();
  }
}

} // namespace dwe::app
