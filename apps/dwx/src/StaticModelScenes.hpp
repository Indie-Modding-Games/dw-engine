#pragma once

#include <ExeTables.hpp>

#include <array>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "extractor.hpp"
#include "model_extractors.hpp"

namespace dwe::dwx {

// Where the original draws a model: a TIM file uploaded where its images say, the images of a field
// map, or the images of every map whose scripts call a CALL_ROUTINE routine (script_interp.c:
// scriptInstruction64to7E).
struct SceneSource {
  std::string_view timFile;
  int map = -1;
  int routine = -1;

  [[nodiscard]] bool used() const { return !timFile.empty() || map >= 0 || routine >= 0; }
};

// The scenes of the models whose texture the decomp shows, by the code that loads and draws them.
// ETCTIM.BIN stays in VRAM from the start of the game (main.c: main) and STDTIM.BIN through the
// arenas (std_setup.c: STD_initializeTournament, vs_scene.c: VS_loadVSAssets). Each scene is one
// place the original draws the model in.
struct ModelScenes {
  std::string_view model;
  std::array<SceneSource, 3> scenes;
};

// What the original changes in a model's texture while it draws it. The file has neither, so the
// model does not.
struct RuntimeTexture {
  std::string_view model;
  std::string_view change;
};

// What reading a model's scenes leaves for the report.
struct SceneReport {
  std::vector<std::string> unknowns;
  std::vector<std::string> notes;
};

// The models whose scenes the decomp shows, and the ones whose texture changes as they are drawn.
[[nodiscard]] std::span<const ModelScenes> knownScenes();
[[nodiscard]] std::span<const RuntimeTexture> runtimeTextures();

// The door model a DOOR/DOOR<nn>.TMD path holds, as map_object.c: loadDoors numbers them.
[[nodiscard]] std::optional<std::int8_t> doorModelOf(std::string_view path);

// Reads the scenes of a model, by name.
[[nodiscard]] std::vector<NamedScene> readScenes(const Disc& disc, const GameTables& game,
                                                 std::span<const SceneSource> sources,
                                                 SceneReport& report);

// The maps whose doors include a door model (map_object.c: loadDoors runs after the map's images
// are uploaded).
[[nodiscard]] std::vector<SceneSource> doorMaps(const formats::exe::ExecutableTables& tables,
                                                std::int8_t door);

} // namespace dwe::dwx
