#include "story_map_edits.hpp"

#include <dwe/assets/map_document.hpp>
#include <dwe/session/story_game_orders.hpp>
#include <dwe/session/story_map_edits.hpp>

#include <cstdint>
#include <utility>
#include <variant>

#include "field/FieldFeature.hpp"
#include "field/scene/FieldParts.hpp"

namespace dwe::app {

std::vector<game::coop::WorldEdit> applyStoryMapEdits(FieldFeature& scene,
                                                      session::StoryGameOrders* orders) {
  std::vector<game::coop::WorldEdit> applied;
  if (orders == nullptr) {
    return applied;
  }
  for (const session::StoryMapEdit& edit : orders->takeMapEdits()) {
    if (const auto* flag = std::get_if<session::StoryObjectFlag>(&edit)) {
      scene.parts().maps.mapObjectModels.setMapObjectFlag(flag->object, flag->flag);
      if (flag->object >= 0) {
        applied.push_back({.kind = game::coop::WorldEditKind::MapObject,
                           .key = flag->object,
                           .value = flag->flag});
      }
    } else if (const auto* rect = std::get_if<session::StoryBlockedRect>(&edit)) {
      scene.parts().maps.mapObjectModels.blockCells({.column = rect->column, .row = rect->row},
                                                    rect->width, rect->height);
      if (rect->column >= 0 && rect->width > 0 && rect->height > 0 &&
          std::in_range<std::int16_t>(rect->width) && std::in_range<std::int16_t>(rect->height)) {
        applied.push_back({.kind = game::coop::WorldEditKind::MapBlock,
                           .key = rect->column,
                           .value = rect->row,
                           .width = static_cast<std::int16_t>(rect->width),
                           .height = static_cast<std::int16_t>(rect->height)});
      }
    }
  }
  return applied;
}

} // namespace dwe::app
