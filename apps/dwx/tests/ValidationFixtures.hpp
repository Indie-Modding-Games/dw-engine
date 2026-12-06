#pragma once

#include <FileSystem.hpp>
#include <ImagePng.hpp>

#include <doctest/doctest.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <format>
#include <fstream>
#include <sstream>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "glb_builder.hpp"
#include "map_documents.hpp"
#include "media_fixtures.hpp"
#include "validate.hpp"
#include "yaml_edits.hpp"

// The packs and schemas the dwx validate tests check.
namespace dwe::dwx::testing {

using assets::MemoryFileSystem;

// A glTF model with a skin of three joints whose parents are -1, 0 and 1 and an animation named
// walk. Its buffer is inside it; withImage adds an image in a file next to it.
inline std::string skinnedModel(bool withImage) {
  std::string model = assets::testing::skinnedGltf();
  const std::string buffer = R"("uri": "anim.bin")";
  model.replace(
      model.find(buffer), buffer.size(),
      std::format(R"("uri": "data:application/octet-stream;base64,{}=")", std::string(43, 'A')));
  if (!withImage) {
    const std::string image = R"({"uri": "skin.png"}, )";
    model.erase(model.find(image), image.size());
  }
  return model;
}

// A binary model with one joint and one clip, as dwx extracts them. The game refuses a clip whose
// extras say it has no ticks.
inline std::vector<std::byte> clipModel(int tickCount) {
  assets::testing::GlbBuilder builder;
  const int times = builder.addFloats({0.0F, 0.05F}, "SCALAR", 1, R"(,"min":[0],"max":[0.05])");
  const int moves = builder.addFloats({0, 0, 0, 0, 0, 1}, "VEC3", 3);
  return builder.build(std::format(
      R"({{"scene":0,"scenes":[{{"nodes":[0]}}],"nodes":[{{"name":"bone_00"}}],"animations":[{{"name":"anim_00",)"
      R"("extras":{{"id":0,"ticksPerSecond":20,"tickCount":{}}},"samplers":[{{"input":{},"output":{}}}],)"
      R"("channels":[{{"sampler":0,"target":{{"node":0,"path":"translation"}}}}]}}]}})",
      tickCount, times, moves));
}

// The schemas of the tests: a sound bank's metadata names its SoundFont and a map, a map has a
// camera.
// The background a pack's map needs (an indexed PNG; its size is not checked here).
inline void addMeadowBackground(MemoryFileSystem& files) {
  constexpr std::uint32_t Side = 8;
  const std::vector<std::uint8_t> indices(std::size_t{Side} * Side, 1);
  const std::array<formats::image::Rgba8, 2> palette{{{}, {.r = 200, .a = 255}}};
  const auto png = formats::image::encodePngIndexed(Side, Side, indices, palette);
  REQUIRE(png.has_value());
  files.addFile("packs/my_mod/map/my_mod/meadow/background_day.png", *png);
}

inline void addSchemas(MemoryFileSystem& files) {
  files.addFile("content/schemas/pack.schema.json",
                R"({"type": "object", "required": ["id", "name"]})");
  files.addFile("content/schemas/sound.schema.json", R"({
        "type": "object", "required": ["bank", "count"], "additionalProperties": false,
        "properties": {
            "bank": {"type": "string", "assetReference": "./{}"},
            "map": {"type": "string", "assetReference": "map/{}/data"},
            "count": {"type": "integer"}}})");
  files.addFile("content/schemas/map.schema.json", R"({"type": "object", "required": ["camera"]})");
  files.addFile("content/schemas/maps.schema.json", R"({"type": "object", "required": ["maps"]})");
  files.addFile("content/schemas/texts.schema.json", R"({"type": "object"})");
  files.addFile("content/schemas/model_contract.schema.json", R"({
        "type": "object", "required": ["model", "joint_parents", "animations"],
        "properties": {
            "model": {"type": "string", "assetReference": "./{}"},
            "joint_parents": {"type": "array", "items": {"type": "integer"}},
            "animations": {"type": "array", "items": {"type": "string"}}}})");
}

// A base pack that passes every check.
inline void addBasePack(MemoryFileSystem& files) {
  files.addFile("content/base/pack.yaml", R"(id: base
version: 1.0.0
layer: base
name: Base
schemas:
  sound: ["sound/*/bank_meta"]
  map: ["map/*/data"]
  maps: ["data/maps"]
  model_contract: ["digimon/*/contract"]
  texts: ["text/*/*", "localization/*/*"]
)");
  files.addFile("content/base/sound/hit/bank_meta.yaml", "bank: bank.sf2\nmap: town\ncount: 3\n");
  files.addFile("content/base/sound/hit/bank.sf2", assets::testing::soundFontFile());
  files.addFile("content/base/map/town/data.yaml", assets::testing::fixtureMap());
  files.addFile("content/base/data/maps.yaml", assets::testing::FixtureTable);
  files.addFile("content/base/model/door/door00.glb", clipModel(2));
  files.addFile("content/base/digimon/species_a/model.gltf", skinnedModel(false));
  files.addFile("content/base/digimon/species_a/contract.yaml",
                "model: model.gltf\njoint_parents: [-1, 0, 1]\nanimations: [walk]\n");
}

// The schemas, the base pack and the manifest of a mod pack at packs/mod that needs the base.
inline void addModOverBase(MemoryFileSystem& files) {
  addSchemas(files);
  addBasePack(files);
  files.addFile("packs/mod/pack.yaml", R"(id: mod
version: 1.0.0
layer: mods
api: "1.x"
name: Mod
dependencies:
  - id: base
    min_version: 1.0.0
)");
}

// The maps table of a pack that adds the map my_mod:meadow.
inline constexpr std::string_view MeadowMapsTable = R"(maps:
- id: "my_mod:meadow"
  filename: "MEADOW"
  images_8bpp: 0
  images_4bpp: 0
  flags: 64
  sound_id: 0
  fixed_time_of_day: true
  has_npcs: false
  doors: null
  toilet: null
  loading_name: 0
)";

// What dwx validate reports on the pack in folder, with the base pack under it; the running case
// fails when validate cannot run.
inline ValidationReport validateOverBase(const MemoryFileSystem& files, std::string_view folder) {
  const std::array<std::filesystem::path, 1> with{"content/base"};
  auto report = validatePacks(files, folder, "content/schemas", with);
  REQUIRE_MESSAGE(report.has_value(), (report ? std::string{} : report.error().message));
  return std::move(*report);
}

// The problems of a report as dwx validate prints them, one per line.
inline std::string textOf(const ValidationReport& report) {
  std::string text;
  for (const ValidationProblem& problem : report.problems) {
    text += problem.line == 0 ? std::format("{}: {}\n", problem.file, problem.message)
                              : std::format("{}:{}:{}: {}\n", problem.file, problem.line,
                                            problem.column, problem.message);
  }
  return text;
}

inline std::string readText(const std::string& path) {
  std::ifstream file{path};
  std::stringstream text;
  text << file.rdbuf();
  return text.str();
}

} // namespace dwe::dwx::testing
