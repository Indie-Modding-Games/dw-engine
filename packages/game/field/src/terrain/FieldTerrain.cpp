#include <CoreLog.hpp>
#include <FieldTerrain.hpp>

#include <utility>

namespace dwe::game::field {

namespace {

template <typename Visit>
void forEachCell(assets::CollisionCell from, std::int32_t width, std::int32_t height, Visit visit) {
  for (std::int32_t row = from.row; row < from.row + height; ++row) {
    for (std::int32_t column = from.column; column < from.column + width; ++column) {
      visit(assets::CollisionCell{.column = column, .row = row});
    }
  }
}

} // namespace

void FieldTerrain::enter(const assets::MapDocument& map) {
  mapId_ = map.id;
  collision_ = map.collision;
  fixMapCollision(collision_, mapId_, collisionFixes_);
  mapCollision_ = collision_;
  toilets_.placeOnNew();
  regions_ = map.regions;
  warps_ = map.warps;
}

void FieldTerrain::blockCells(assets::CollisionCell from, std::int32_t width, std::int32_t height) {
  // map_collision.c:190 writes the blocked value over whatever each cell held, triggers included.
  forEachCell(from, width, height, [&](assets::CollisionCell cell) {
    collision_.setValue(cell, assets::MapCollision::BlockedBit);
  });
  core::logDebug("[port:field] setImpassableRect (map_collision.c:190): {} x {} cells from ({}, "
                 "{}) on {}",
                 width, height, from.column, from.row, mapId_);
}

void FieldTerrain::openCells(assets::CollisionCell from, std::int32_t width, std::int32_t height) {
  forEachCell(from, width, height, [&](assets::CollisionCell cell) {
    if (assets::MapCollision::contains(cell)) {
      collision_.setValue(cell, mapCollision_.value(cell));
    }
  });
}

void FieldTerrain::setCollision(const assets::MapCollision& collision) {
  collision_ = collision;
  applyCollisionFixes(collision_, mapId_, collisionFixes_);
  mapCollision_ = collision_;
  toilets_.placeOnNew();
  if (replaced_) {
    replaced_();
  }
  core::logDebug("field: the collision of {} replaced in place", mapId_);
}

void FieldTerrain::setCollisionFixes(std::vector<CollisionFix> fixes) {
  collisionFixes_ = std::move(fixes);
}

} // namespace dwe::game::field
