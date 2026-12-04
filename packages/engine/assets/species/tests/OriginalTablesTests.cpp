#include <OriginalIndex.hpp>
#include <SpeciesCatalog.hpp>
#include <dwe/assets/CatalogCache.hpp>
#include <dwe/assets/digimon_table.hpp>
#include <dwe/assets/evolution_chart.hpp>
#include <dwe/assets/evolution_table.hpp>
#include <dwe/assets/raise_table.hpp>
#include <dwe/test_support/temp_folder.hpp>

#include <doctest/doctest.h>

#include <format>

#include "SpeciesMount.hpp"

namespace dwe::species {

namespace {

using core::YamlNode;
using namespace assets;

// Made-up tables in the shape dwx converts the disc's: two species, the second with care,
// requirements, reference stats, paths and a chart cell.
constexpr std::string_view Digimon = R"(digimon:
- {id: "species_a", index: 0, name: "Made-up A", file_name: "SPA", bone_count: 2, radius: 100, height: 200, type: 0, level: 0, special: [0, null, null], drop_item: null, drop_chance: 0, moves: [null, null, null, null, null, null, null, null, null, null, null, null, null, null, null, null]}
- {id: "species_b", index: 1, name: "Made-up B", file_name: "SPB", bone_count: 3, radius: 90, height: 180, type: 2, level: 3, special: [0, 1, null], drop_item: "item_a", drop_chance: 50, moves: ["move_a", "move_b", null, null, null, null, null, null, null, null, null, null, null, null, null, null], condition_fx: {node: 3, offset: [1, 2, 0]}}
)";
constexpr std::string_view Raise = R"(raise:
- {digimon: "species_b", index: 1, hunger_times: [7, 12, -1, -1, -1, -1, -1, -1], energy_cap: 50, energy_threshold: 10, energy_usage: 2, poop_timer: 20, unknown_0e: 0, poop_size: 6, favorite_food: "item_a", sleep_cycle: 2, favored_region: 1, training_type: 1, default_weight: 15, view: {x: 600, y: 200, z: -2000}}
)";
constexpr std::string_view Evolution = R"(requirements:
- {target: "species_b", index: 1, digimon: "species_a", hp: -1, mp: -1, offense: 10, defense: -1, speed: -1, brain: -1, care: 3, weight: 15, discipline: -1, happiness: -1, battles: -1, techs: -1, flags: 16}
stats_gains:
- {target: "species_b", index: 1, hp: 100, mp: 100, offense: 10, defense: 10, speed: 10, brains: 10, target_digimon: "species_b"}
paths:
- {digimon: "species_b", index: 1, from: ["species_a", null, null, null, null], to: [null, null, null, null, null, null]}
)";
constexpr std::string_view Chart = R"(image: "texture/made_up"
entries:
- {digimon: "species_b", index: 1, x: 30, y: 43, u: 64, v: 144, palette: 0}
)";

YamlNode yaml(std::string_view text) {
  auto parsed = core::parseYaml(text);
  REQUIRE(parsed);
  return *parsed;
}

OriginalTableDocuments madeUpTables() {
  return {.digimon = yaml(Digimon),
          .raise = yaml(Raise),
          .evolution = yaml(Evolution),
          .chart = yaml(Chart),
          .englishNames = {"Character", "Species B"}};
}

std::string emitted(const YamlNode& node) {
  auto text = core::emitYaml(node);
  REQUIRE(text);
  return *text;
}

// The disc species folders of the made-up tables in a memory base pack, mounted.
struct OriginalMount {
  OriginalMount() {
    memory.addFile("base/pack.yaml", test::manifest("base"));
    auto split = splitOriginalTables(madeUpTables());
    REQUIRE(split);
    for (const auto& [path, node] : *split) {
      memory.addFile("base/" + path, std::string_view{emitted(node)});
    }
    memory.addFile("base/digimon/species_b/text/es.yaml", "name: \"Especie B\"\n");
    opened.locations.push_back(
        {.fileSystem = &memory, .root = "base", .origin = assets::PackOrigin::Engine});
  }

  assets::MemoryFileSystem memory;
  assets::OpenedPacks opened;
};

assets::AssetId id(std::string_view text) {
  return *assets::AssetId::parse(text);
}

} // namespace

TEST_CASE("the disc's tables split into one folder per species and join back the same") {
  const OriginalTableDocuments tables = madeUpTables();
  auto split = splitOriginalTables(tables);
  REQUIRE(split);
  CHECK(split->contains("digimon/species_a/species.yaml"));
  CHECK(split->contains("digimon/species_b/evolution.yaml"));
  CHECK(split->contains("digimon/species_b/chart.yaml"));
  CHECK(split->contains("digimon/species_b/text/en.yaml"));
  CHECK_FALSE(split->contains("digimon/species_a/evolution.yaml"));
  CHECK(originalIndexOf(split->at("digimon/species_b/species.yaml")) == 1);

  std::vector<OriginalSpecies> species;
  for (const auto& [name, index] : {std::pair{"species_a", 0}, {"species_b", 1}}) {
    const std::string folder = std::format("digimon/{}/", name);
    const auto file = [&](std::string_view leaf) {
      const auto found = split->find(folder + std::string{leaf});
      return found == split->end() ? YamlNode::mapping() : found->second;
    };
    species.push_back({.id = name,
                       .index = index,
                       .species = file("species.yaml"),
                       .evolution = file("evolution.yaml"),
                       .chart = file("chart.yaml"),
                       .names = {}});
  }
  auto view = joinOriginalTables(species);
  REQUIRE(view);
  CHECK(emitted(view->digimon) == emitted(tables.digimon));
  CHECK(emitted(view->raise) == emitted(*tables.raise));
  CHECK(emitted(view->evolution) == emitted(*tables.evolution));
  CHECK(emitted(view->chart) == emitted(*tables.chart));
}

TEST_CASE("the species pack serves the disc species' tables and names from their folders") {
  OriginalMount mount;
  const test_support::TempFolder cacheFolder;
  const CatalogCache cache{cacheFolder.path()};
  auto added = addCatalogPack(mount.opened, cache);
  REQUIRE_MESSAGE(added, added.error().message);
  CHECK(added->added);
  CHECK_FALSE(added->cached);
  auto files = assets::VirtualFileSystem::mount(mount.opened.locations);
  REQUIRE_MESSAGE(files, files.error().message);

  const auto digimon = assets::loadDigimonTable(*files, id("data/digimon"));
  REQUIRE_MESSAGE(digimon, digimon.error().message);
  REQUIRE(digimon->find("species_b") != nullptr);
  CHECK(digimon->find("species_b")->index == 1);
  CHECK(digimon->find("species_b")->moves[1] == "move_b");
  const auto raise = assets::parseRaiseTable([&] {
    const auto bytes = files->read(id("data/raise"));
    REQUIRE(bytes);
    return std::string{reinterpret_cast<const char*>(bytes->data()), bytes->size()};
  }());
  REQUIRE(raise);
  CHECK(raise->find("species_b")->defaultWeight == 15);
  CHECK(assets::loadEvolutionTable(*files, id("data/evolution")));
  CHECK(assets::loadEvolutionChart(*files, id("data/evolution_chart")));
  CHECK(files->resolve(id("text/es/species")) != nullptr);
  CHECK(speciesNameKey("species_b") == "species.digimon_names.species_b");
  CHECK(speciesNameKey("sample:pebble") == "sample.digimon_names.pebble");

  OriginalMount again;
  auto cached = addCatalogPack(again.opened, cache);
  REQUIRE(cached);
  CHECK(cached->cached);
  CHECK(cached->hash == added->hash);
}

TEST_CASE("the original index is the only map between the disc's numbers and the ids") {
  OriginalMount mount;
  auto files = assets::VirtualFileSystem::mount(mount.opened.locations);
  REQUIRE(files);
  const auto catalog = SpeciesCatalog::read(*files);
  REQUIRE(catalog);
  const OriginalIndex index{*catalog};
  CHECK(index.size() == 2);
  CHECK(index.idOf(1) == "species_b");
  CHECK(index.numberOf("species_a") == 0);
  CHECK_FALSE(index.idOf(2));
  CHECK_FALSE(index.idOf(-1));
  REQUIRE(catalog->find("species_b"));
  CHECK(catalog->at(*catalog->find("species_b")).original->names.at("es") == "Especie B");
}

} // namespace dwe::species
