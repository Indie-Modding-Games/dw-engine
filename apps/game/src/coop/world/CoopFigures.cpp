#include "coop/world/CoopFigures.hpp"

#include <MapDocument.hpp>

#include <algorithm>

#include "coop/world/CoopWorldState.hpp"

namespace dwe::app {

namespace {

namespace coop = game::coop;

} // namespace

coop::WorldEdit coopFigureMove(std::int32_t figure, glm::ivec2 point) {
  const auto x = static_cast<std::uint32_t>(static_cast<std::uint16_t>(point.x));
  const auto z = static_cast<std::uint32_t>(static_cast<std::uint16_t>(point.y));
  return {.kind = coop::WorldEditKind::MapFigure,
          .key = figure,
          .value = static_cast<std::int32_t>((x << 16U) | z)};
}

coop::WorldEdit coopFiguresHome() {
  return {.kind = coop::WorldEditKind::MapFiguresHome, .key = 0, .value = 0};
}

glm::ivec2 coopFigurePoint(const coop::WorldEdit& edit) {
  const auto packed = static_cast<std::uint32_t>(edit.value);
  return {static_cast<std::int16_t>(packed >> 16U), static_cast<std::int16_t>(packed & 0xFFFFU)};
}

bool isCoopFigureEdit(const coop::WorldEdit& edit) {
  return edit.kind == coop::WorldEditKind::MapFigure ||
         edit.kind == coop::WorldEditKind::MapFiguresHome;
}

const std::string& coopFiguresMap(const CoopWorldView& view) {
  return view.figuresMap.empty() ? view.mapId : view.figuresMap;
}

const std::string& coopMapOf(const CoopWorldView& view, const coop::WorldEdit& edit) {
  return isCoopFigureEdit(edit) ? coopFiguresMap(view) : view.mapId;
}

CoopSplitEdits splitCoopEdits(std::span<const coop::WorldEdit> edits) {
  CoopSplitEdits split;
  for (const coop::WorldEdit& edit : edits) {
    (isCoopFigureEdit(edit) ? split.figures : split.others).push_back(edit);
  }
  return split;
}

coop::WorldEdit coopFiguresAsk(std::string_view standingOn) {
  return {.kind = coop::WorldEditKind::MapFiguresAsk,
          .key = assets::figureKeyOf(standingOn),
          .value = 0};
}

std::vector<coop::WorldEdit> coopFiguresNow(const game::field::Figures& figures) {
  std::vector<coop::WorldEdit> edits{coopFiguresHome()};
  for (const game::field::FigureOnMap& each : figures.all()) {
    if (each.target != each.home()) {
      edits.push_back(coopFigureMove(each.key, each.point()));
    }
  }
  return edits;
}

bool coopFigureMayMove(const game::field::Figures& figures, const coop::WorldEdit& edit) {
  if (edit.kind == coop::WorldEditKind::MapFiguresHome) {
    return true;
  }
  const game::field::FigureOnMap* figure = figures.find(edit.key);
  return figure != nullptr && !figure->sliding() && figure->point() != coopFigurePoint(edit) &&
         figures.fits(*figure, coopFigurePoint(edit));
}

bool coopFigureMayMove(std::span<const coop::WorldEdit> live, const coop::WorldEdit& edit) {
  return edit.kind == coop::WorldEditKind::MapFiguresHome ||
         std::ranges::none_of(live, [&](const coop::WorldEdit& other) {
           return other.kind == coop::WorldEditKind::MapFigure && other.value == edit.value;
         });
}

void applyCoopFigureEdit(game::field::Figures& figures, const coop::WorldEdit& edit, bool atOnce) {
  if (edit.kind == coop::WorldEditKind::MapFiguresHome) {
    figures.sendHome();
    return;
  }
  const glm::ivec2 point = coopFigurePoint(edit);
  if (atOnce || !figures.slideTo(edit.key, point)) {
    figures.put(edit.key, point);
  }
}

void keepCoopFigureEdits(game::field::FigureStore* store, std::string_view mapId,
                         std::span<const coop::WorldEdit> edits) {
  if (store == nullptr) {
    return;
  }
  for (const coop::WorldEdit& edit : edits) {
    if (edit.kind == coop::WorldEditKind::MapFiguresHome) {
      store->forget(mapId);
    } else if (edit.kind == coop::WorldEditKind::MapFigure) {
      store->put(mapId, edit.key, coopFigurePoint(edit));
    }
  }
}

} // namespace dwe::app
