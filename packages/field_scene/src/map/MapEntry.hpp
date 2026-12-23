#pragma once

#include <CoreError.hpp>
#include <MapDocument.hpp>
#include <MapImages.hpp>

#include <cstdint>
#include <optional>
#include <string>

namespace dwe::app {

struct FieldCameraState;
struct FieldCore;
struct FieldFxState;
struct FieldGraphicsState;
class FieldMistLayer;
class FieldQueriesView;
class FieldSigns;
class FieldWeather;
class MapObjectModels;
struct SpeciesModelsState;
class SpriteStandIns;
struct StoryOverlayState;
class TimeOfDayLight;

class MapEntry {
public:
  MapEntry(FieldCore& core, SpriteStandIns& spriteStandIns, TimeOfDayLight& timeOfDayLight,
           FieldWeather& fieldWeather, FieldMistLayer& fieldMistLayer, FieldSigns& fieldSigns,
           MapObjectModels& mapObjectModels, FieldQueriesView& fieldQueriesView,
           SpeciesModelsState& speciesModelsState, FieldGraphicsState& fieldGraphicsState,
           FieldFxState& fieldFxState, StoryOverlayState& storyOverlayState,
           FieldCameraState& fieldCameraState)
      : core_(core), spriteStandIns_(spriteStandIns), timeOfDayLight_(timeOfDayLight),
        fieldWeather_(fieldWeather), fieldMistLayer_(fieldMistLayer), fieldSigns_(fieldSigns),
        mapObjectModels_(mapObjectModels), fieldQueriesView_(fieldQueriesView),
        speciesModelsState_(speciesModelsState), fieldGraphicsState_(fieldGraphicsState),
        fieldFxState_(fieldFxState), storyOverlayState_(storyOverlayState),
        fieldCameraState_(fieldCameraState) {}
  // The backgrounds the maps entered from now on are drawn with; the one shown keeps its own.
  void setArt(assets::MapArt art);
  // Enters the original's map with this index at this exit, keeping the partner (a scene's map
  // change: map.c: changeToDeathMap).
  core::Result<void> enterOriginalMap(std::int32_t index, std::int32_t exit);
  // A map editor's reload (the control channel's reload_map, apps/docs/guides/remote-control.md):
  // the field's rules, the scripts' map changes and the map table read again from the packs, then
  // the current map read again and entered: by `exit` when given, else where the player and the
  // partner stand, without a fade. The story and the session stay as they are; the session sees a
  // map entered (mapSerial) and runs what a map's entry runs. Refused while a map change is under
  // way; on an error the map stays as it was, though the rules may already be the new ones.
  core::Result<void> reloadMap(std::optional<std::int32_t> exit);
  core::Result<void> enterMap(const std::string& mapId, std::int32_t exit,
                              std::optional<assets::SpawnPoint> at = std::nullopt,
                              std::optional<assets::SpawnPoint> partnerAt = std::nullopt);
  // Enters the map again where the player and the partner stand, without a fade.
  core::Result<void> enterWhereTheyStand(const std::string& mapId);
  // The map shown read again with the preview's patch, if any, and its collision put in place.
  core::Result<void> swapCollision(const std::string& mapId);

private:
  FieldCore& core_;
  SpriteStandIns& spriteStandIns_;
  TimeOfDayLight& timeOfDayLight_;
  FieldWeather& fieldWeather_;
  FieldMistLayer& fieldMistLayer_;
  FieldSigns& fieldSigns_;
  MapObjectModels& mapObjectModels_;
  FieldQueriesView& fieldQueriesView_;
  SpeciesModelsState& speciesModelsState_;
  FieldGraphicsState& fieldGraphicsState_;
  FieldFxState& fieldFxState_;
  StoryOverlayState& storyOverlayState_;
  FieldCameraState& fieldCameraState_;
};

} // namespace dwe::app
