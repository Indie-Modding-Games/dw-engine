#pragma once

#include <AssetsMapPatch.hpp>
#include <FieldQueries.hpp>
#include <MapImages.hpp>

#include <cstdint>
#include <optional>
#include <string>

namespace dwe::app {

using features::field::MapArrival;
using features::field::MapChangeTiming;

// A map editor's preview (the control channel's preview_map): a patch put over the packs' data
// and patches of the map shown, last, in memory only. The preview belongs to its map: entering
// any other map, or reloadMap, drops it. A patch that changes nothing but the collision, over no
// preview or a preview of the collision alone, swaps the field's collision grid in place (the
// cells a script closed open again); any other enters the map again where the player and the
// partner stand, without reading the packs' list, the rules or the scripts' map changes again.
struct MapPreview {
  std::string map;
  assets::MapPatchText patch;
  bool onlyCollision = false;
};

struct MapShown {
  // The style of the backgrounds of the maps entered from now on; the one shown keeps its own.
  assets::MapArt art = assets::MapArt::Classic;
  // The device has little memory: the pictures of the maps' layers are halved, and none is read
  // ahead of the change of map.
  bool shortOfMemory = false;
  std::optional<MapPreview> preview;
  std::string mapNameKey;
  std::uint32_t mapSerial = 0;
  MapArrival arrival;
  std::optional<MapChangeTiming> lastChange;
};

} // namespace dwe::app
