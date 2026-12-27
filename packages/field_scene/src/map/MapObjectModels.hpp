#pragma once

#include <MapDocument.hpp>
#include <MapTable.hpp>
#include <ModelRenderer.hpp>

#include <cstdint>
#include <map>

#include "map/MapEntry.hpp"

namespace dwe::render {
struct MapSceneData;
} // namespace dwe::render

namespace dwe::app {

struct FieldCore;
class TimeOfDayLight;

class MapObjectModels {
public:
  MapObjectModels(FieldCore& core, TimeOfDayLight& timeOfDayLight)
      : core_(core), timeOfDayLight_(timeOfDayLight) {}
  // The story's edits of the map shown, until a map is entered again (story_map_edits.cpp): an
  // object's flag (overworld.c: setMapObjectsFlag) and a rectangle of cells that stop movement
  // (map_collision.c: setImpassableRect).
  void setMapObjectFlag(std::int32_t object, std::int32_t flag);
  void blockCells(assets::CollisionCell from, std::int32_t width, std::int32_t height);
  // Places the map's 3D objects in the field and loads their models (map.c: loadMap, loadDoors),
  // the renewed art's on a map drawn with it.
  void placeMapObjects(const assets::MapEntry* entry, const render::MapSceneData& scene);
  // Draws them (map_object.c: renderDoors).
  void submitMapObjects();

private:
  FieldCore& core_;
  TimeOfDayLight& timeOfDayLight_;
  // The models of the map's 3D objects, by door model id.
  std::map<std::int32_t, render::ModelHandle> mapObjectModels_;
};

} // namespace dwe::app
