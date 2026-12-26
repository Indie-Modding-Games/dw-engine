#include <AssetId.hpp>
#include <AssetsAmbience.hpp>
#include <AssetsMapAmbience.hpp>
#include <FileSystem.hpp>
#include <TestPackMount.hpp>
#include <VirtualFileSystem.hpp>

#include <doctest/doctest.h>

#include <array>
#include <format>
#include <initializer_list>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "map_documents.hpp"

using namespace dwe::assets;

namespace {

constexpr std::string_view Catalog = R"(
sounds:
  forest: {file: sound/forest, gain: 0.5}
  leaves: {file: sound/leaves, wind: 1.7}
  nest: {animal: bird}
aliases: {wood: forest, robin: bird}
beds: {woods: {day: forest, rain: leaves, animals: [bird]}}
animals: {bird: {calls: [sound/bird], hours: [day, dusk]}}
regions: [{maps: [wood*], bed: woods}]
)";

// A pack with a map of 384 x 256, the catalog and its sounds, and one more over it.
class AmbiencePacks {
public:
  explicit AmbiencePacks(std::initializer_list<std::pair<std::string_view, std::string>> over = {},
                         std::string_view catalog = Catalog) {
    memory_.addFile("low/pack.yaml", "id: low\nversion: 0.1.0\nlayer: base\n");
    memory_.addFile("low/map/wood01/data.yaml", testing::fixtureMap());
    memory_.addFile("low/field/ambience.yaml", catalog);
    for (const std::string_view sound : {"forest", "leaves", "bird"}) {
      memory_.addFile(std::format("low/sound/{}.ogg", sound), "OggS");
    }
    memory_.addFile("high/pack.yaml", "id: high\nversion: 0.1.0\nlayer: mods\n");
    for (const auto& [path, text] : over) {
      memory_.addFile(std::format("high/{}", path), text);
    }
    const std::array packs{dwe::test_support::enginePack(memory_, "low"),
                           dwe::test_support::enginePack(memory_, "high")};
    files_ = dwe::test_support::mountTestPacks(packs);
  }

  [[nodiscard]] const VirtualFileSystem& files() const { return *files_; }
  // What the check says of an asset, empty when it is right.
  [[nodiscard]] std::string problemOf(std::string_view id) const {
    const auto checked = checkAmbience(*files_, *AssetId::parse(id));
    return checked ? std::string{} : checked.error().message;
  }

private:
  MemoryFileSystem memory_;
  std::unique_ptr<VirtualFileSystem> files_;
};

std::string errorOfMap(std::string_view yaml) {
  const auto map = parseMapAmbience(yaml);
  return map ? std::string{} : map.error().message;
}

std::string errorOfCatalog(std::string_view yaml) {
  AmbienceCatalog catalog;
  const auto added = addAmbience(catalog, yaml);
  return added ? std::string{} : added.error().message;
}

std::string mapWith(std::string_view source) {
  return std::format("picture: [384, 256]\nambience: {{sources: [{}]}}\n", source);
}

} // namespace

TEST_CASE("a map's ambience has its bed, its sources and its animals") {
  const auto map = parseMapAmbience(R"(
map: wood01
picture: [384, 256]
ambience:
  bed: woods
  sources:
    - {sound: leaves, at: [10, 20], radius: 90}
    - {sound: forest, line: [[0, 0], [50, 60]], radius: 200, gain: 0.5, hours: [night]}
  animals: [bird]
  shore: wood01
)");
  REQUIRE_MESSAGE(map, (map ? "" : map.error().message));
  CHECK(map->name == "wood01");
  CHECK(map->picture == glm::vec2{384.0F, 256.0F});
  CHECK(map->bed == "woods");
  REQUIRE(map->places.size() == 2);
  CHECK(map->places[0].points == std::vector<glm::vec2>{{10.0F, 20.0F}});
  CHECK(map->places[0].gain == 1.0F);
  CHECK_FALSE(map->places[0].hours.has_value());
  CHECK(map->places[1].points.size() == 2);
  CHECK(map->places[1].gain == 0.5F);
  CHECK(map->places[1].hours == AmbienceHours{false, false, true});
  CHECK(map->animals == std::vector<std::string>{"bird"});
  CHECK(map->shore == "wood01");
}

TEST_CASE("bad map ambiences are errors that say what is wrong") {
  CHECK(errorOfMap("ambience: {}").contains("picture"));
  CHECK_FALSE(errorOfMap("picture: [384, 0]\nambience: {}").empty());
  CHECK(errorOfMap(mapWith("{sound: leaves, at: [1, 2]}")).contains("radius"));
  CHECK_FALSE(errorOfMap(mapWith("{sound: leaves, radius: 10}")).empty());
  CHECK_FALSE(errorOfMap(mapWith("{sound: leaves, at: [1, 2], line: [[1, 2], [3, 4]], radius: 10}"))
                  .empty());
  CHECK_FALSE(errorOfMap(mapWith("{sound: leaves, line: [[1, 2]], radius: 10}")).empty());
  CHECK(errorOfMap(mapWith("{sound: leaves, at: [1, 2], radius: 0}")).contains("more than 0"));
  CHECK(errorOfMap(mapWith("{sound: leaves, at: [1, 2], radius: 9, gain: 2}"))
            .contains("from 0 to 1"));
  CHECK(errorOfMap(mapWith("{sound: leaves, at: [1, 2], radius: 9, hours: [noon]}"))
            .contains("'noon'"));
  CHECK_FALSE(errorOfMap("picture: [384, 256]\nambience: {bad: 1}").empty());
}

TEST_CASE("a source follows a sprite of the map or its absence, never both") {
  const auto map = parseMapAmbience(mapWith("{sound: leaves, at: [1, 2], radius: 9, object: 7}, "
                                            "{sound: leaves, at: [1, 2], radius: 9, unless: 3}"));
  REQUIRE(map);
  REQUIRE(map->places.size() == 2);
  CHECK(map->places[0].object == 7);
  CHECK_FALSE(map->places[0].unless);
  CHECK_FALSE(map->places[1].object);
  CHECK(map->places[1].unless == 3);
  CHECK(errorOfMap(mapWith("{sound: leaves, at: [1, 2], radius: 9, object: 7, unless: 3}"))
            .contains("not both"));
  CHECK_FALSE(errorOfMap(mapWith("{sound: leaves, at: [1, 2], radius: 9, object: -1}")).empty());
}

TEST_CASE("bad catalogs are errors") {
  CHECK_FALSE(errorOfCatalog("sounds: {a: {gain: 1}}").empty());
  CHECK_FALSE(errorOfCatalog("sounds: {a: {file: sound/a, animal: bird}}").empty());
  CHECK_FALSE(errorOfCatalog("beds: {a: {night: x}}").empty());
  CHECK_FALSE(errorOfCatalog("animals: {a: {calls: [], hours: [day]}}").empty());
  CHECK_FALSE(errorOfCatalog("mix: {call_silence: [9, 2]}").empty());
  CHECK_FALSE(errorOfCatalog("nothing: 1").empty());
}

TEST_CASE("a pack adds its sounds and beds to the catalog and replaces those it repeats") {
  const AmbiencePacks packs{{"field/ambience.yaml", R"(
sounds: {forest: {file: sound/leaves, gain: 0.2}, sea: {file: sound/forest}}
beds: {coast: {day: sea}}
regions: [{maps: [wood01], bed: coast}]
)"}};
  const auto catalog = loadAmbienceCatalog(packs.files());
  REQUIRE(catalog);
  CHECK(catalogProblems(*catalog).empty());
  CHECK(catalog->sound("forest")->gain == 0.2F);
  CHECK(catalog->sound("wood") == catalog->sound("forest"));
  CHECK(catalog->sound("leaves")->wind == 1.7F);
  CHECK(catalog->sound("sea") != nullptr);
  CHECK(catalog->animal("robin") == catalog->animal("bird"));
  CHECK(catalog->sound("nothing") == nullptr);
  CHECK(catalog->bed("woods") != nullptr);
  CHECK(catalog->bed("woods")->hours[2] == "forest");
  REQUIRE(catalog->regions.size() == 2);
  CHECK(catalog->regions[0].bed == "coast");
}

TEST_CASE("the check passes a right pack and names what a wrong one lacks") {
  const AmbiencePacks right{
      {"map/wood01/ambience.yaml", mapWith("{sound: wood, at: [1, 2], radius: 9}")}};
  CHECK(right.problemOf("field/ambience") == "");
  CHECK(right.problemOf("map/wood01/ambience") == "");
  CHECK(right.problemOf("map/wood01/data") == "");

  const AmbiencePacks wrong{
      {"map/wood01/ambience.yaml",
       "map: wood02\npicture: [384, 384]\nambience: {bed: sea, animals: [cat], sources: "
       "[{sound: drum, at: [1, 2], radius: 9}]}\n"},
      {"map/wood09/ambience.yaml", mapWith("{sound: wood, at: [1, 2], radius: 9}")},
      {"field/ambience.yaml",
       "sounds: {bell: {file: sound/bell}}\nbeds: {hill: {day: gale}}\naliases: {gong: tin}\n"}};
  const std::string map = wrong.problemOf("map/wood01/ambience");
  for (const std::string_view part : {"'sea'", "'cat'", "'drum'", "'wood02'", "384x384"}) {
    CHECK_MESSAGE(map.contains(part), map);
  }
  CHECK(wrong.problemOf("map/wood09/ambience").contains("no map wood09"));
  const std::string catalog = wrong.problemOf("field/ambience");
  for (const std::string_view part : {"sound/bell", "gale", "tin"}) {
    CHECK_MESSAGE(catalog.contains(part), catalog);
  }
}

TEST_CASE("the check names a sprite the map does not have") {
  const auto problem = [](std::string_view sprite) {
    const AmbiencePacks packs{
        {"map/wood01/data.yaml", testing::fixtureMap(testing::Objects)},
        {"map/wood01/ambience.yaml",
         mapWith(std::format("{{sound: wood, at: [1, 2], radius: 9, {}}}", sprite))}};
    return packs.problemOf("map/wood01/ambience");
  };
  CHECK(problem("object: 0") == "");
  CHECK(problem("unless: 0") == "");
  CHECK(problem("object: 1").contains("'wood' names the sprite 1, and the map has 1"));
  CHECK(problem("unless: 4").contains("the sprite 4"));
}

TEST_CASE("packs without a catalog give an empty one") {
  MemoryFileSystem memory;
  memory.addFile("low/pack.yaml", "id: low\nversion: 0.1.0\nlayer: base\n");
  const std::array packs{dwe::test_support::enginePack(memory, "low")};
  const auto files = dwe::test_support::mountTestPacks(packs);
  const auto catalog = loadAmbienceCatalog(*files);
  REQUIRE(catalog);
  CHECK(catalog->sounds.empty());
}
