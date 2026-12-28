#include "scene/FieldQueriesView.hpp"

#include <NameKeys.hpp>

#include <string>
#include <string_view>

#include "scene/FieldCore.hpp"

namespace dwe::app {

const scene::World& FieldQueriesView::world() const {
  return core_.world;
}

const assets::MapDocument& FieldQueriesView::map() const {
  return core_.map.document;
}

const assets::Image& FieldQueriesView::smallPicture() const {
  return core_.map.smallPicture;
}

const std::string& FieldQueriesView::mapNameKey() const {
  return core_.shown.mapNameKey;
}

std::string FieldQueriesView::nameKeyOf(std::string_view mapId) const {
  return core_.mapTable ? screens::mapNameKeyOf(*core_.mapTable, mapId) : std::string{};
}

std::uint32_t FieldQueriesView::mapSerial() const {
  return core_.shown.mapSerial;
}

const features::field::MapArrival& FieldQueriesView::mapArrival() const {
  return core_.shown.arrival;
}

const std::optional<features::field::MapChangeTiming>& FieldQueriesView::lastMapChange() const {
  return core_.shown.lastChange;
}

const assets::MapTable* FieldQueriesView::mapTable() const {
  return core_.mapTable ? &*core_.mapTable : nullptr;
}

const FieldStage& FieldQueriesView::stage() const {
  return core_.stage;
}

} // namespace dwe::app
