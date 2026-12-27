#include "map/MapObjectModels.hpp"

#include <AssetId.hpp>
#include <CoreLog.hpp>
#include <CoreMessage.hpp>
#include <Field.hpp>
#include <FieldSceneMessages.hpp>
#include <MapTable.hpp>
#include <ModelData.hpp>
#include <RenderMapLayers.hpp>
#include <RenderMapScene.hpp>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

#include "light/GroundTint.hpp"
#include "light/TimeOfDayLight.hpp"
#include "map/MapEntry.hpp"
#include "scene/FieldCore.hpp"

namespace dwe::app {

namespace {

constexpr std::string_view NoMapObject = "the story set the flag of object {}, which map {} lacks";

} // namespace

void MapObjectModels::setMapObjectFlag(std::int32_t object, std::int32_t flag) {
  render::MapDepthLayers& layers = core_.mapRenderer->layers();
  if (!core_.mapRenderer->hasMap() || object < 0 ||
      static_cast<std::size_t>(object) >= layers.instanceCount()) {
    // The original writes past the map's objects (overworld.c:935); here nothing changes.
    core::logWarning("{}",
                     core::formatMessage(NoMapObject, object, core_.field->terrain().mapId()));
    return;
  }
  // The renderer draws only the hidden flag of the original's (map_layers.cpp).
  layers.setHidden(static_cast<std::size_t>(object), flag == assets::MapObjectInstance::HiddenFlag);
}

void MapObjectModels::blockCells(assets::CollisionCell from, std::int32_t width,
                                 std::int32_t height) {
  core_.field->terrain().blockCells(from, width, height);
}

void MapObjectModels::placeMapObjects(const assets::MapEntry* entry,
                                      const render::MapSceneData& scene) {
  const assets::MapDoorSet* doors =
      entry != nullptr && core_.mapTable ? core_.mapTable->doorsOf(*entry) : nullptr;
  core_.field->stage().objects().place({.doors = doors,
                                        .turns = scene.document.doorTurns,
                                        .originalMap = entry != nullptr && entry->originalIndex
                                                           ? std::optional{entry->index}
                                                           : std::nullopt});
  for (const auto& [model, handle] : mapObjectModels_) {
    core_.models->remove(handle);
  }
  mapObjectModels_.clear();
  for (const std::optional<game::field::MapObject3D>& object :
       core_.field->stage().objects().slots()) {
    if (!object || mapObjectModels_.contains(object->model)) {
      continue;
    }
    const std::string name = core::formatMessage(messages::DoorModelId, object->model);
    auto id = assets::AssetId::parse(name);
    if (!id) {
      core::logWarning("{}",
                       core::formatMessage(messages::DoorModelMissing, name, id.error().message));
      continue;
    }
    auto model = assets::loadMapModel(*core_.files, *id, scene.renewed);
    if (!model) {
      core::logWarning(
          "{}", core::formatMessage(messages::DoorModelMissing, name, model.error().message));
      continue;
    }
    auto handle = core_.models->add(*model);
    if (!handle) {
      core::logWarning(
          "{}", core::formatMessage(messages::DoorModelMissing, name, handle.error().message));
      continue;
    }
    mapObjectModels_.emplace(object->model, *handle);
  }
}

void MapObjectModels::submitMapObjects() {
  for (const std::optional<game::field::MapObject3D>& object :
       core_.field->stage().objects().slots()) {
    if (!object) {
      continue;
    }
    const auto found = mapObjectModels_.find(object->model);
    if (found == mapObjectModels_.end()) {
      continue;
    }
    for (const auto& leaf : {object, game::field::MapObjects::otherLeaf(*object)}) {
      if (leaf) {
        const glm::mat4 world = leaf->transform();
        const GroundTint ground = groundTint(core_, glm::vec3{world[3]});
        core_.models->submit({.model = found->second,
                              .world = world,
                              .joints = {},
                              .tint = timeOfDayLight_.sceneryTint() * ground.tint,
                              .pale = ground.pale});
      }
    }
  }
}

} // namespace dwe::app
