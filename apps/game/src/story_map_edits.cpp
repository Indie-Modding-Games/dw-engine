#include "story_map_edits.hpp"

#include <CoreLog.hpp>
#include <FieldFeature.hpp>
#include <FieldParts.hpp>
#include <MapDocument.hpp>
#include <SessionStoryMapEdits.hpp>
#include <StoryGameOrders.hpp>

#include <cstdint>
#include <utility>
#include <variant>

#include "coop/world/CoopFigures.hpp"

namespace dwe::app {

namespace {

using WorldEdits = std::vector<game::coop::WorldEdit>;

// Applies one kind of edit each, and notes it for the other players.
struct StoryMapEditor {
  FieldFeature& scene;
  bool asks = false;
  WorldEdits& applied;

  void operator()(const session::StoryObjectFlag& flag) const {
    scene.parts().maps.mapObjectModels.setMapObjectFlag(flag.object, flag.flag);
    if (flag.object >= 0) {
      applied.push_back(
          {.kind = game::coop::WorldEditKind::MapObject, .key = flag.object, .value = flag.flag});
    }
  }

  void operator()(const session::StoryBlockedRect& rect) const {
    scene.parts().maps.mapObjectModels.blockCells({.column = rect.column, .row = rect.row},
                                                  rect.width, rect.height);
    if (rect.column >= 0 && rect.width > 0 && rect.height > 0 &&
        std::in_range<std::int16_t>(rect.width) && std::in_range<std::int16_t>(rect.height)) {
      applied.push_back({.kind = game::coop::WorldEditKind::MapBlock,
                         .key = rect.column,
                         .value = rect.row,
                         .width = static_cast<std::int16_t>(rect.width),
                         .height = static_cast<std::int16_t>(rect.height)});
    }
  }

  void operator()(const session::StoryFigureMove& move) const {
    const glm::ivec2 point{move.x, move.z};
    game::field::Figures& figures = scene.field().stage().figures();
    if (!asks &&
        !(move.slide ? figures.slideTo(move.figure, point) : figures.put(move.figure, point))) {
      core::logDebug("story: figure {} of {} cannot go to ({}, {})", move.figure,
                     scene.field().terrain().mapId(), move.x, move.z);
      return;
    }
    applied.push_back(coopFigureMove(move.figure, point));
  }

  void operator()(const session::StoryFiguresHome& /*home*/) const {
    if (!asks) {
      scene.field().stage().figures().sendHome();
    }
    applied.push_back(coopFiguresHome());
  }

  void operator()(const session::StoryWholeView& view) const {
    scene.field().stage().camera().whole() = view.on;
  }

  // The player's own: the others hear of it with his place, and the host may take him off again.
  void operator()(const session::StoryFigureRide& order) const {
    game::field::FigureRide& ride = scene.field().stage().ride();
    if (!(order.figure ? ride.mount(*order.figure) : ride.dismount())) {
      core::logDebug("story: nobody gets {} a figure of {}", order.figure ? "on" : "off",
                     scene.field().terrain().mapId());
    }
  }
};

} // namespace

WorldEdits applyStoryMapEdits(FieldFeature& scene, session::StoryGameOrders* orders, bool asks) {
  WorldEdits applied;
  const StoryMapEditor editor{.scene = scene, .asks = asks, .applied = applied};
  if (orders != nullptr) {
    for (const session::StoryMapEdit& edit : orders->takeMapEdits()) {
      std::visit(editor, edit);
    }
  }
  if (const auto push = scene.field().stage().pushes().takeAsked()) {
    editor(
        session::StoryFigureMove{.figure = push->figure, .x = push->point.x, .z = push->point.y});
  }
  return applied;
}

} // namespace dwe::app
