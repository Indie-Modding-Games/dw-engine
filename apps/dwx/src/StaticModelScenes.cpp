#include "StaticModelScenes.hpp"

#include <CoreYaml.hpp>
#include <ImageTimPacks.hpp>
#include <MapFile.hpp>
#include <ModelAnimation.hpp>
#include <ModelGltf.hpp>
#include <ModelMmd.hpp>
#include <ModelSkeleton.hpp>
#include <ModelTmd.hpp>

#include <algorithm>
#include <array>
#include <format>
#include <optional>
#include <ranges>
#include <span>
#include <string>
#include <utility>

#include "asset_names.hpp"
#include "script_maps.hpp"

namespace dwe::dwx {

namespace {

using formats::disc::IsoFile;
using formats::image::Tim;

// overworld.c: loadMapImage2 puts row i of the first 4-bit image's CLUT at (16 * i, 486).
constexpr std::uint16_t MapClutRowY = 486;
constexpr std::uint16_t MapClutStep = 16;
// overworld.c: loadMapImage1 leaves an 8-bit image's CLUT out when it is at row 480, the
// background's palette.
constexpr std::uint16_t BackgroundPaletteY = 480;

core::Result<std::vector<std::byte>> readFile(const Disc& disc, std::string_view path) {
  const IsoFile* file = disc.findFile(path);
  if (file == nullptr) {
    return core::fail(std::format("{} is not on the disc", path));
  }
  return formats::disc::readIsoFile(disc.source(), *file);
}

// Reads a file the way the original opens it: by name, in whatever folder it is (file.c:
// lookupFileTable). The folder of a map's path (map.c: buildMapPath) does not always match where
// the file is.
core::Result<std::vector<std::byte>> readFileByName(const Disc& disc, std::string_view name) {
  const auto& files = disc.volume().files;
  const auto named = [name](const IsoFile& file) {
    return file.path == name ||
           (file.path.ends_with(name) && file.path[file.path.size() - name.size() - 1] == '/');
  };
  const auto found = std::ranges::find_if(files, named);
  if (found == files.end()) {
    return core::fail(std::format("no file on the disc is named {}", name));
  }
  if (std::ranges::count_if(files, named) > 1) {
    return core::fail(std::format("several files on the disc are named {}", name));
  }
  return formats::disc::readIsoFile(disc.source(), *found);
}

// The images a field map uploads when it loads (map.c: loadMap, overworld.c: loadMapImage1,
// loadMapImage2).
core::Result<VramScene> mapScene(const Disc& disc, const formats::exe::MapEntry& entry) {
  const auto bytes = readFileByName(disc, entry.filename + ".MAP");
  if (!bytes) {
    return std::unexpected{bytes.error()};
  }
  const auto map = formats::map::readMapFile(
      *bytes, {.imageCount8 = entry.num8bppImages,
               .imageCount4 = entry.num4bppImages,
               .hasNpcs = (entry.flags & formats::exe::MapEntryFlags::HasNpcs) != 0});
  if (!map) {
    return std::unexpected{map.error()};
  }
  VramScene scene;
  bool firstIndexed4 = true;
  for (const auto& section : map->images) {
    const auto tim =
        formats::image::readTim(std::span(*bytes).subspan(section.offset, section.size));
    if (!tim) {
      return std::unexpected{tim.error()};
    }
    if (section.bitsPerPixel == 8) {
      if (tim->hasClut && tim->clutRect.y != BackgroundPaletteY) {
        scene.addTim(*tim);
      } else {
        scene.addPixels(*tim);
      }
      continue;
    }
    scene.addPixels(*tim);
    if (std::exchange(firstIndexed4, false) && tim->hasClut) {
      for (std::size_t row = 0; row < tim->clutRect.height; ++row) {
        const auto begin =
            tim->clut.begin() + static_cast<std::ptrdiff_t>(row * tim->clutRect.width);
        scene.addPalette(static_cast<std::uint16_t>(row * MapClutStep), MapClutRowY,
                         std::vector<formats::image::Color15>(begin, begin + MapClutStep));
      }
    }
  }
  return scene;
}

constexpr SceneSource fromTimFile(std::string_view path) {
  return {.timFile = path, .map = -1, .routine = -1};
}

constexpr SceneSource fromMap(int id) {
  return {.timFile = {}, .map = id, .routine = -1};
}

constexpr SceneSource fromRoutine(int routine) {
  return {.timFile = {}, .map = -1, .routine = routine};
}

constexpr std::string_view EtcTim = "ETCDAT/ETCTIM.BIN";
constexpr std::string_view StdTim = "STDDAT/STDTIM.BIN";

constexpr std::array KnownScenes = {
    // dooa.c: the egg of the rebirth scene, after ETCDAT/TAMA.TIM.
    ModelScenes{.model = "ETCDAT/TAMA.TMD", .scenes = {fromTimFile("ETCDAT/TAMA.TIM")}},
    // fish.c: FISH_loadSpritesAndSeadramon, FISH_loadFishing; the map's sprite file is FISHING.TIM
    // or FISHING2.TIM.
    ModelScenes{.model = "ETCDAT/SEA.TMD",
                .scenes = {fromTimFile("ETCDAT/FISHING.TIM"), fromTimFile("ETCDAT/FISHING2.TIM")}},
    ModelScenes{.model = "ETCDAT/SAO.TMD",
                .scenes = {fromTimFile("ETCDAT/FISHING.TIM"), fromTimFile("ETCDAT/FISHING2.TIM")}},
    // kar.c: KAR_start, only on map 136.
    ModelScenes{.model = "ETCDAT/KARRING.TMD", .scenes = {fromMap(136)}},
    // The battle and arena overlays draw copies of these (buff_model.c, battle_effect.c,
    // std_effect.c).
    ModelScenes{.model = "ETCDAT/DEFEFF.TMD", .scenes = {fromTimFile(EtcTim)}},
    ModelScenes{.model = "ETCDAT/EX.TMD", .scenes = {fromTimFile("ETCDAT/EX.TIM")}},
    ModelScenes{.model = "ETCHI/MAHI.TMD", .scenes = {fromTimFile(EtcTim)}},
    // eab.c: EAB_startBuildup, routine 0x28.
    ModelScenes{.model = "ETCHI/BOSS_EFE.TMD", .scenes = {fromRoutine(0x28)}},
    // map_object.c: initializeChest, loadDirtCartModel, initializeMedalModel; partner_impl.c:
    // initializePoop.
    ModelScenes{.model = "ETCNA/TAKA.TMD", .scenes = {fromTimFile(EtcTim)}},
    ModelScenes{.model = "ETCNA/DOSYA.TMD", .scenes = {fromTimFile(EtcTim)}},
    ModelScenes{.model = "ETCNA/HAKO.TMD", .scenes = {fromTimFile(EtcTim)}},
    ModelScenes{.model = "ETCNA/MEDAL.TMD", .scenes = {fromTimFile(EtcTim)}},
    ModelScenes{.model = "ETCNA/UNTI.TMD", .scenes = {fromTimFile(EtcTim)}},
    // map_object.c: spawnBoulder uploads ETCNA/IWA1.TIM right after the model.
    ModelScenes{.model = "ETCNA/IWA.TMD", .scenes = {fromTimFile("ETCNA/IWA1.TIM")}},
    // Never loaded by the original: DOOR/DOOR00.TMD has the same bytes.
    ModelScenes{.model = "ETCNA/DOOR.TMD", .scenes = {}},
    // map.c: loadMap, initializeTrainingPoop on map 165 and loadWarpCrystals on maps 101-103.
    ModelScenes{.model = "ETCNA/TRY.TMD", .scenes = {fromMap(165)}},
    ModelScenes{.model = "ETCNA/WARP.TMD", .scenes = {fromMap(101), fromMap(102), fromMap(103)}},
    // map_object.c: loadDirtPileModel (routine 0x1B), spawnGearbox (0x29), spawnToyTownBoxes (0x2B,
    // both boxes) and
    // spawnAngemonPedestal (0x31). None of them uploads an image, so the model reads the map's.
    ModelScenes{.model = "ETCNA/T_YAMA.TMD", .scenes = {fromRoutine(0x1B)}},
    ModelScenes{.model = "ETCNA/GAND.TMD", .scenes = {fromRoutine(0x29)}},
    ModelScenes{.model = "ETCNA/BIGBOX.TMD", .scenes = {fromRoutine(0x2B)}},
    ModelScenes{.model = "ETCNA/SMABOX.TMD", .scenes = {fromRoutine(0x2B)}},
    ModelScenes{.model = "ETCNA/ABOX.TMD", .scenes = {fromRoutine(0x31)}},
    // std_hud.c, vs_hud.c: the arena's titles, after STDTIM.BIN.
    ModelScenes{.model = "STDDAT/1P2PWIN.TMD", .scenes = {fromTimFile(StdTim)}},
    ModelScenes{.model = "STDDAT/CHAMP.TMD", .scenes = {fromTimFile(StdTim)}},
    ModelScenes{.model = "STDDAT/DRAW.TMD", .scenes = {fromTimFile(StdTim)}},
    ModelScenes{.model = "STDDAT/WIN_LOSE.TMD", .scenes = {fromTimFile(StdTim)}},
    // std_setup.c: STD_loadArenaAssets, std_hud.c: STD_loadChampionModels, vs_scene.c:
    // VS_loadArenaAssets. E_DAI is
    // never loaded; it has E_TOGI's first object.
    ModelScenes{.model = "STDDAT/T_TOGI.TMD", .scenes = {fromTimFile("STDDAT/T_TOGI.TIM")}},
    ModelScenes{.model = "STDDAT/T_DAI.TMD", .scenes = {fromTimFile("STDDAT/T_TOGI.TIM")}},
    ModelScenes{.model = "STDDAT/B_TOGI.TMD", .scenes = {fromTimFile("STDDAT/B_TOGI.TIM")}},
    ModelScenes{.model = "STDDAT/B_DAI.TMD", .scenes = {fromTimFile("STDDAT/B_TOGI.TIM")}},
    ModelScenes{.model = "STDDAT/E_TOGI.TMD", .scenes = {fromTimFile("STDDAT/E_TOGI.TIM")}},
    ModelScenes{.model = "STDDAT/E_DAI.TMD", .scenes = {fromTimFile("STDDAT/E_TOGI.TIM")}},
};

constexpr std::array RuntimeTextures = {
    RuntimeTexture{
        .model = "ETCDAT/DEFEFF.TMD",
        .change =
            "buff_model.c: morphBuffModel points object 5 at the palettes of rows 491 and 492 by "
            "turns, one per frame"},
    RuntimeTexture{.model = "ETCHI/BOSS_EFE.TMD",
                   .change =
                       "eab.c: EAB_setModelColor sets the colour of its primitives when it starts"},
    RuntimeTexture{
        .model = "ETCNA/MEDAL.TMD",
        .change =
            "map_object.c: activateMedalTexture copies the medal it shows into the texels the "
            "model reads"},
};

// Uploads every image of a TIM file (one TIM, several one after another, or a stacked file) where
// it says.
core::Result<VramScene> timFileScene(const Disc& disc, std::string_view path) {
  const auto bytes = readFile(disc, path);
  if (!bytes) {
    return std::unexpected{bytes.error()};
  }
  const auto list = path.ends_with(".BIN") ? formats::image::readStackedTims(*bytes)
                                           : formats::image::readTimSequence(*bytes);
  if (!list) {
    return std::unexpected{list.error()};
  }
  VramScene scene;
  for (const auto& entry : list->entries) {
    scene.addTim(entry.tim);
  }
  return scene;
}

// The scene of a field map. A map without images uploads none, so a model on it shows whatever the
// map before it left in VRAM: that is a note, not a scene.
void addMapScene(const Disc& disc, const GameTables& game, std::size_t mapId,
                 std::vector<NamedScene>& scenes, SceneReport& report) {
  if (mapId >= game.tables.mapEntries.size()) {
    report.unknowns.push_back(std::format("map {} is not in the map table", mapId));
    return;
  }
  const auto& entry = game.tables.mapEntries[mapId];
  std::string name = std::format("map {} ({})", mapId, entry.filename);
  if (entry.num8bppImages == 0 && entry.num4bppImages == 0) {
    report.notes.push_back(
        std::format("{} uploads no images, so there the model shows what the map before it "
                    "left in VRAM",
                    name));
    return;
  }
  auto scene = mapScene(disc, entry);
  if (!scene) {
    report.unknowns.push_back(std::format("{}: {}", name, scene.error().message));
    return;
  }
  const std::string slug =
      mapId < game.ids.maps.size() ? game.ids.maps[mapId] : std::format("map{:03}", mapId);
  scenes.push_back({.name = std::move(name), .slug = slug, .scene = std::move(*scene)});
}

} // namespace

std::span<const ModelScenes> knownScenes() {
  return KnownScenes;
}

std::span<const RuntimeTexture> runtimeTextures() {
  return RuntimeTextures;
}

// The door model a DOOR/DOOR<nn>.TMD path holds, as map_object.c: loadDoors numbers them.
std::optional<std::int8_t> doorModelOf(std::string_view path) {
  constexpr std::string_view Prefix = "DOOR/DOOR";
  if (!path.starts_with(Prefix) || !path.ends_with(".TMD") || path.size() != Prefix.size() + 6) {
    return std::nullopt;
  }
  const char tens = path[Prefix.size()];
  const char units = path[Prefix.size() + 1];
  if (tens < '0' || tens > '9' || units < '0' || units > '9') {
    return std::nullopt;
  }
  return static_cast<std::int8_t>(((tens - '0') * 10) + (units - '0'));
}

// Reads the scenes of a model, by name.
std::vector<NamedScene> readScenes(const Disc& disc, const GameTables& game,
                                   std::span<const SceneSource> sources, SceneReport& report) {
  std::vector<NamedScene> scenes;
  std::optional<core::Result<std::vector<ScriptCode>>> scripts;
  for (const SceneSource& source : sources | std::views::filter(&SceneSource::used)) {
    if (source.map >= 0) {
      addMapScene(disc, game, static_cast<std::size_t>(source.map), scenes, report);
      continue;
    }
    if (source.routine >= 0) {
      if (!scripts) {
        scripts = readScripts(disc);
      }
      if (!*scripts) {
        report.unknowns.push_back(
            std::format("the scripts could not be read: {}", scripts->error().message));
        continue;
      }
      const RoutineMaps found =
          findRoutineMaps(**scripts, static_cast<std::uint8_t>(source.routine));
      if (found.maps.empty() && found.scriptsWithoutMap.empty()) {
        report.unknowns.push_back(std::format("no script calls routine {:#04x}", source.routine));
      }
      for (const std::uint16_t script : found.scriptsWithoutMap) {
        report.unknowns.push_back(std::format(
            "script {} calls routine {:#04x}, but no map loads it", script, source.routine));
      }
      for (const std::uint16_t mapId : found.maps) {
        report.notes.push_back(
            std::format("map {} runs a script that calls routine {:#04x}", mapId, source.routine));
        addMapScene(disc, game, mapId, scenes, report);
      }
      continue;
    }
    auto scene = timFileScene(disc, source.timFile);
    if (!scene) {
      report.unknowns.push_back(std::format("{}: {}", source.timFile, scene.error().message));
      continue;
    }
    const std::string_view file = source.timFile.substr(source.timFile.rfind('/') + 1);
    scenes.push_back({.name = std::string{source.timFile},
                      .slug = names::segment(file.substr(0, file.find('.'))),
                      .scene = std::move(*scene)});
  }
  return scenes;
}

// The maps whose doors include a door model (map_object.c: loadDoors runs after the map's images
// are uploaded).
std::vector<SceneSource> doorMaps(const formats::exe::ExecutableTables& tables, std::int8_t door) {
  std::vector<SceneSource> maps;
  for (std::size_t mapId = 0; mapId < tables.mapEntries.size(); ++mapId) {
    const std::int8_t doors = tables.mapEntries[mapId].doorsId;
    if (doors > 0 && std::cmp_less_equal(doors, tables.doorMapData.size()) &&
        std::ranges::contains(tables.doorMapData[static_cast<std::size_t>(doors - 1)].modelId,
                              door)) {
      maps.push_back(fromMap(static_cast<int>(mapId)));
    }
  }
  return maps;
}

} // namespace dwe::dwx
