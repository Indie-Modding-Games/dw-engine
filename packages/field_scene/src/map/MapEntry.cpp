#include "map/MapEntry.hpp"

#include <AssetsMapPatch.hpp>
#include <AssetsMapWarps.hpp>
#include <CoreError.hpp>
#include <CoreLog.hpp>
#include <CoreMath.hpp>
#include <CoreMessage.hpp>
#include <Field.hpp>
#include <FieldCollisionFixes.hpp>
#include <FieldExtraToilets.hpp>
#include <FieldSceneMessages.hpp>
#include <FieldScriptWarps.hpp>
#include <LocalizationCatalog.hpp>
#include <MapDocument.hpp>
#include <MapLiving.hpp>
#include <MapRenderer.hpp>
#include <MapShown.hpp>
#include <MapTable.hpp>
#include <ModelRenderer.hpp>
#include <RenderMapScene.hpp>
#include <SavedSpot.hpp>
#include <VirtualFileSystem.hpp>

#include <glm/vec3.hpp>

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <format>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>

#include "actors/SpeciesModels.hpp"
#include "actors/SpriteStandIns.hpp"
#include "camera/FieldCamera.hpp"
#include "effects/FieldFx.hpp"
#include "light/FieldGraphics.hpp"
#include "light/TimeOfDayLight.hpp"
#include "map/FieldRules.hpp"
#include "map/FieldSigns.hpp"
#include "map/MapObjectModels.hpp"
#include "scene/FieldCore.hpp"
#include "scene/FieldQueriesView.hpp"
#include "sprites/StoryOverlay.hpp"
#include "weather/FieldMistLayer.hpp"
#include "weather/FieldWeather.hpp"

namespace dwe::app {

namespace {

using Clock = std::chrono::steady_clock;
using Milliseconds = std::chrono::duration<double, std::milli>;
// The map's data read with the preview's patch, if any; a preview of another map is dropped.
core::Result<render::MapSceneData> loadScene(FieldCore& core, const std::string& mapId) {
  if (core.shown.preview && core.shown.preview->map != mapId) {
    core::logInfo("field: the preview of {} dropped on leaving it", core.shown.preview->map);
    core.shown.preview.reset();
  }
  std::span<const assets::MapPatchText> extra;
  if (core.shown.preview) {
    extra = std::span{&core.shown.preview->patch, 1};
  }
  auto read = core.readAhead.take(mapId, core.shown.art);
  if (!extra.empty()) {
    read.reset();
  }
  if (!read) {
    core.mapRenderer->living().coming.release();
  }
  const auto detail =
      core.shown.shortOfMemory ? assets::LayerDetail::Half : assets::LayerDetail::Whole;
  auto scene = read ? std::move(*read)
                    : render::loadMapSceneData(*core.files, mapId, extra, core.shown.art, detail);
  if (!scene) {
    return core::fail(std::format("map {}: {}", mapId, scene.error().message));
  }
  const assets::MapEntry* entry = core.mapTable ? core.mapTable->find(mapId) : nullptr;
  if (entry != nullptr && entry->finishedPicture && !scene->images.replacement && !scene->layers) {
    scene->images.finished = *entry->finishedPicture;
    scene->lightGround();
  }
  return scene;
}

// Where each warp leads: a warp with a problem is named in the log, and disabled unless it still
// leads to a map of the original.
void logWarpIssues(const FieldCore& core, const std::string& mapId, assets::MapDocument& map) {
  if (!core.mapTable) {
    return;
  }
  const bool basePack = assets::isBaseMapData(*core.files, mapId);
  for (const assets::WarpIssue& issue : assets::resolveWarpTargets(map, *core.mapTable, basePack)) {
    const std::string_view message =
        assets::disablesWarp(issue.problem) ? messages::WarpDisabled : messages::WarpProblem;
    core::logWarning("{}", core::formatMessage(message, assets::warpIssueMessage(mapId, issue)));
  }
}

// The map entered, said in the log: its name, where the player stands, the packs its data came
// from and how long it took.
void logEntry(const FieldCore& core, const render::MapSceneData& scene,
              const MapChangeTiming& timing, std::int32_t exit, const std::string& nameKey) {
  const auto dataId = assets::mapDataId(timing.to);
  const assets::AssetSource* source = dataId ? core.files->resolve(*dataId) : nullptr;
  const glm::vec3 spawn = core.field->actors().host().state().position;
  // The packs whose map patches changed the data, bottom to top.
  std::string patchedBy;
  for (const std::string& pack : scene.document.patches) {
    patchedBy += std::format("{}{}", patchedBy.empty() ? ", patched by " : ", ", pack);
  }
  core::logInfo(
      "field: entered {} ({}) at exit {} ({:.0f}, {:.0f}) from {}; data from pack {}{}; loaded in "
      "{:.2f} ms, ready in {:.2f} ms",
      timing.to, nameKey.empty() ? timing.to : localization::tr(nameKey), exit, spawn.x, spawn.z,
      timing.from.empty() ? "-" : timing.from, source != nullptr ? source->packId : "?", patchedBy,
      timing.loadMilliseconds, timing.totalMilliseconds);
}

} // namespace

void MapEntry::setArt(assets::MapArt art) {
  core_.shown.art = art;
}

core::Result<void> MapEntry::enterOriginalMap(std::int32_t index, std::int32_t exit) {
  const assets::MapEntry* entry =
      core_.mapTable ? core_.mapTable->findByOriginalIndex(index) : nullptr;
  if (entry == nullptr) {
    return core::fail(std::format("no map of the original with index {}", index));
  }
  return enterMap(entry->id, exit);
}

core::Result<void> MapEntry::reloadMap(std::optional<std::int32_t> exit) {
  core_.readAhead.drop();
  const std::string mapId = core_.field->terrain().mapId();
  if (mapId.empty()) {
    return core::fail("no map is shown");
  }
  if (core_.field->transition().mapChangePending()) {
    return core::fail("a map change is under way");
  }
  auto document = assets::loadMapDocument(*core_.files, mapId);
  if (!document) {
    return core::fail(std::format("map {}: {}", mapId, document.error().message));
  }
  if (exit && document->warp(*exit) == nullptr) {
    return core::fail(std::format("map '{}' has no exit {}", mapId, *exit));
  }
  auto rules = game::field::loadFieldRules(*core_.files);
  if (!rules) {
    return core::fail(std::format("field/rules: {}", rules.error().message));
  }
  auto scriptWarps = game::field::loadScriptWarps(*core_.files);
  if (!scriptWarps) {
    return core::fail(std::format("field/script_warps: {}", scriptWarps.error().message));
  }
  if (auto table = assets::loadMapTable(*core_.files)) {
    core_.mapTable = std::move(*table);
  } else {
    core::logWarning("field: the map table did not reload ({}); the last one stays",
                     table.error().message);
  }
  core_.field->reloadData(std::move(*rules), std::move(*scriptWarps));
  loadFieldExtrasInto(*core_.field, *core_.files);
  timeOfDayLight_.setSchedule(scheduleOf(core_.field->rules().timeOfDay));
  // The packs are what is shown from now on.
  if (core_.shown.preview) {
    core::logInfo("field: the preview of {} dropped by the reload", core_.shown.preview->map);
    core_.shown.preview.reset();
  }
  core::logInfo("field: reloading {} from the packs", mapId);
  if (exit) {
    return enterMap(mapId, *exit);
  }
  return enterWhereTheyStand(mapId);
}

core::Result<void> MapEntry::enterMap(const std::string& mapId, std::int32_t exit,
                                      std::optional<assets::SpawnPoint> at,
                                      std::optional<assets::SpawnPoint> partnerAt) {
  const auto start = Clock::now();
  auto scene = loadScene(core_, mapId);
  if (!scene) {
    return std::unexpected{scene.error()};
  }
  if (speciesModelsState_.mapNpcs) {
    speciesModelsState_.mapNpcs(mapId, scene->document.npcs);
  }
  logWarpIssues(core_, mapId, scene->document);
  fieldSigns_.enterSigns(mapId, *scene);
  const auto loaded = Clock::now();
  if (at) {
    if (!core_.field->triggers().exploration().explores()) {
      at->position = game::field::savedPlayerSpot(scene->document.collision, at->position,
                                                  core_.field->rules().player.radius);
    }
    core_.field->enterMapAt(scene->document, *at, partnerAt);
  } else if (auto entered = core_.field->enterMap(scene->document, exit); !entered) {
    return core::fail(std::format("map {}: {}", mapId, entered.error().message));
  }
  const assets::MapEntry* entry = core_.mapTable ? core_.mapTable->find(mapId) : nullptr;
  mapObjectModels_.placeMapObjects(entry, *scene);
  const bool fixedTime = entry != nullptr && entry->fixedTimeOfDay;
  // The weather, unlike the light, goes by the map table whatever art is shown.
  const bool oneLight = scene->keepsTime(fixedTime);
  std::string nameKey = fieldQueriesView_.nameKeyOf(mapId);
  const render::TimeOfDay time = timeOfDayLight_.enterTime(oneLight, scene->relights());
  fieldGraphicsState_.outdoor = !oneLight && scene->images.backgroundPalettes.size() > 1;
  fieldWeather_.enterWeatherArea(mapId, fixedTime,
                                 scene->layers ? scene->layers->layers.falling : 1.0F);
  core_.mapRenderer->scenery().setQuality(
      sceneryQualityOn(core_.graphics.sceneryQuality, scene->images.finished));
  if (auto set = core_.mapRenderer->setMap(*scene, scene->backgroundVariant(time, oneLight));
      !set) {
    return core::fail(std::format("map {}: {}", mapId, set.error().message));
  }
  // The renderer has them now.
  scene->layers.reset();
  scene->shore = {};
  spriteStandIns_.standInSpriteCharacters(mapId);
  fieldCameraState_.cameraFocus.reset();
  fieldCameraState_.cameraPixel.reset();
  fieldCameraState_.cameraFollow.reset();
  fieldCameraState_.whole.reset();
  fieldCameraState_.rideLook.reset();
  storyOverlayState_.minigamePrims.clear();
  timeOfDayLight_.lightMap(scene->document, !scene->ground.empty());
  timeOfDayLight_.followDaylight(fieldGraphicsState_.outdoor);
  const auto done = Clock::now();
  MapChangeTiming timing{.from = core_.map.document.id,
                         .to = mapId,
                         .loadMilliseconds = Milliseconds{loaded - start}.count(),
                         .totalMilliseconds = Milliseconds{done - start}.count()};
  logEntry(core_, *scene, timing, exit, nameKey);
  if (!timing.from.empty()) {
    core_.shown.lastChange = std::move(timing);
  }
  core_.map = std::move(*scene);
  fieldMistLayer_.leaveMap();
  core_.shown.mapNameKey = std::move(nameKey);
  ++core_.shown.mapSerial;
  core_.shown.arrival = {.exit = at ? std::nullopt : std::optional<std::int32_t>{exit},
                         .trigger = 0,
                         .section = std::nullopt};
  // The map's objects go with it, the effects' too.
  fieldFxState_.fieldEffects.clear();
  fieldFxState_.objectSmoke.stop();
  return {};
}

core::Result<void> MapEntry::enterWhereTheyStand(const std::string& mapId) {
  const game::field::CharacterState player = core_.field->actors().host().state();
  const game::field::CharacterState partner = core_.field->actors().partner().state();
  return enterMap(mapId, 0, assets::SpawnPoint{.position = player.position, .yaw = player.yaw},
                  assets::SpawnPoint{.position = partner.position, .yaw = partner.yaw});
}

core::Result<void> MapEntry::swapCollision(const std::string& mapId) {
  std::span<const assets::MapPatchText> extra;
  if (core_.shown.preview) {
    extra = std::span{&core_.shown.preview->patch, 1};
  }
  auto document = assets::loadMapDocument(*core_.files, mapId, extra);
  if (!document) {
    return core::fail(std::format("map {}: {}", mapId, document.error().message));
  }
  core_.field->terrain().setCollision(document->collision);
  core_.map.document.collision = std::move(document->collision);
  return {};
}

} // namespace dwe::app
