#include <AssetsMapAmbience.hpp>
#include <AssetsReadById.hpp>
#include <ContentId.hpp>
#include <CoreYaml.hpp>
#include <MapDocument.hpp>
#include <MapImages.hpp>
#include <VirtualFileSystem.hpp>
#include <YamlReader.hpp>

#include <cmath>
#include <cstddef>
#include <expected>
#include <format>
#include <utility>

#include "ambience/AmbienceYaml.hpp"
#include "messages.hpp"

namespace dwe::assets {

namespace {

using core::YamlNode;

constexpr std::string_view MapContext = "map ambience";
constexpr std::size_t LongestLine = 8;

glm::vec2 readPoint(YamlReader& reader, const YamlNode& node, std::string_view what) {
  const auto pair = reader.sequence(node, what, 2);
  return pair.size() == 2 ? glm::vec2{reader.number(pair[0]), reader.number(pair[1])} : glm::vec2{};
}

void readSprite(YamlReader& reader, const YamlNode& node, AmbiencePlace& place) {
  const YamlNode* object = node.find("object");
  const YamlNode* unless = node.find("unless");
  if (object != nullptr && unless != nullptr) {
    reader.fail(*unless, "a source sounds with a sprite or without one, not both");
  } else if (object != nullptr) {
    place.object = reader.integer<std::size_t>(*object);
  } else if (unless != nullptr) {
    place.unless = reader.integer<std::size_t>(*unless);
  }
}

AmbiencePlace readPlace(YamlReader& reader, const YamlNode& node) {
  AmbiencePlace place;
  if (!reader.expectKeys(node, "a source", {"sound", "radius"},
                         {"at", "line", "gain", "hours", "object", "unless", "todo"})) {
    return place;
  }
  place.sound = reader.text(reader.field(node, "sound"));
  const YamlNode* at = node.find("at");
  const YamlNode* line = node.find("line");
  if ((at == nullptr) == (line == nullptr)) {
    reader.fail(node, "a source is at a point or along a line");
  } else if (at != nullptr) {
    place.points.push_back(readPoint(reader, *at, "at"));
  } else {
    for (const YamlNode& point : reader.sequence(*line, "line")) {
      place.points.push_back(readPoint(reader, point, "a point of the line"));
    }
    if (reader.ok() && (place.points.size() < 2 || place.points.size() > LongestLine)) {
      reader.fail(*line, std::format("a line has 2 to {} points", LongestLine));
    }
  }
  place.radius = positiveOr(reader, node, "radius", 0.0F);
  place.gain = gainOr(reader, node, "gain", 1.0F);
  if (const YamlNode* hours = node.find("hours")) {
    place.hours = hoursOf(reader, *hours);
  }
  readSprite(reader, node, place);
  return place;
}

} // namespace

core::Result<MapAmbience> parseMapAmbience(std::string_view yaml) {
  auto document = readYamlDocument(yaml, MapContext, MapContext, {"picture", "ambience"}, {"map"});
  if (!document) {
    return std::unexpected{document.error()};
  }
  auto& [root, reader] = *document;
  MapAmbience map;
  map.name = textOr(reader, root, "map");
  map.picture = readPoint(reader, reader.field(root, "picture"), "picture");
  if (reader.ok() && !(map.picture.x > 0.0F && map.picture.y > 0.0F)) {
    reader.fail(reader.field(root, "picture"), "the picture has a width and a height");
  }
  const YamlNode& ambience = reader.field(root, "ambience");
  if (!reader.expectKeys(ambience, "the ambience", {}, {"bed", "sources", "animals", "shore"})) {
    return std::unexpected{reader.error(MapContext)};
  }
  if (const YamlNode* bed = ambience.find("bed")) {
    map.bed = reader.text(*bed);
  }
  if (const YamlNode* sources = ambience.find("sources")) {
    for (const YamlNode& source : reader.sequence(*sources, "sources")) {
      map.places.push_back(readPlace(reader, source));
    }
  }
  if (ambience.find("animals") != nullptr) {
    map.animals = textsOf(reader, ambience, "animals");
  }
  map.shore = textOr(reader, ambience, "shore");
  return reader.finish(std::move(map), MapContext);
}

core::Result<AssetId> mapAmbienceId(std::string_view mapId) {
  return AssetId::parse(std::format("map/{}/ambience", contentAssetPath(mapId)));
}

std::vector<std::string> mapProblems(const AmbienceCatalog& catalog, const MapAmbience& map) {
  std::vector<std::string> problems;
  if (map.bed && *map.bed != NoBed && catalog.bed(*map.bed) == nullptr) {
    problems.push_back(std::format("no bed is called '{}'", *map.bed));
  }
  for (const AmbiencePlace& place : map.places) {
    if (catalog.sound(place.sound) == nullptr) {
      problems.push_back(std::format("no sound is called '{}'", place.sound));
    }
  }
  for (const std::string& animal : map.animals.value_or(std::vector<std::string>{})) {
    if (catalog.animal(animal) == nullptr) {
      problems.push_back(std::format("no animal is called '{}'", animal));
    }
  }
  return problems;
}

namespace {

// Several problems of one file as one error.
core::Result<void> joined(const std::vector<std::string>& problems) {
  std::string text;
  for (const std::string& problem : problems) {
    text += (text.empty() ? "" : "; ") + problem;
  }
  return text.empty() ? core::Result<void>{} : core::fail(std::move(text));
}

core::Result<void> checkCatalog(const VirtualFileSystem& files) {
  const auto catalog = loadAmbienceCatalog(files);
  if (!catalog) {
    return std::unexpected{catalog.error()};
  }
  std::vector<std::string> problems = catalogProblems(*catalog);
  const auto need = [&](std::string_view name, const std::string& file) {
    const auto id = AssetId::parse(file);
    if (!id || files.resolve(*id) == nullptr) {
      problems.push_back(std::format("'{}': there is no sound file {}", name, file));
    }
  };
  for (const auto& [name, sound] : catalog->sounds) {
    if (!sound.file.empty()) {
      need(name, sound.file);
    }
  }
  for (const auto& [name, animal] : catalog->animals) {
    for (const std::string& call : animal.calls) {
      need(name, call);
    }
  }
  for (const AmbienceWave& wave : catalog->waves) {
    for (const std::string& call : wave.calls) {
      need("waves", call);
    }
  }
  return joined(problems);
}

void addSpriteProblems(std::vector<std::string>& problems, const MapAmbience& map,
                       std::size_t sprites) {
  for (const AmbiencePlace& place : map.places) {
    for (const auto& sprite : {place.object, place.unless}) {
      if (sprite && *sprite >= sprites) {
        problems.push_back(core::formatMessage(messages::LayerNoObject,
                                               std::format("'{}'", place.sound), *sprite, sprites));
      }
    }
  }
}

core::Result<void> checkMap(const VirtualFileSystem& files, const AssetId& id) {
  constexpr std::string_view Prefix = "map/";
  const std::string folder = id.str().substr(0, id.str().size() - AmbienceLeaf.size());
  const std::string name = folder.substr(Prefix.size(), folder.size() - Prefix.size() - 1);
  const auto dataId = AssetId::parse(folder + "data");
  if (!dataId || files.resolve(*dataId) == nullptr) {
    return core::fail(std::format("there is no map {} for this ambience", name));
  }
  const auto text = readDocumentText(files, id.str());
  const auto map =
      text ? parseMapAmbience(*text) : core::Result<MapAmbience>{std::unexpected{text.error()}};
  const auto catalog = loadAmbienceCatalog(files);
  if (!map || !catalog) {
    return std::unexpected{map ? catalog.error() : map.error()};
  }
  std::vector<std::string> problems = mapProblems(*catalog, *map);
  if (!map->name.empty() && name.substr(name.rfind('/') + 1) != map->name) {
    problems.push_back(std::format("it says it is of map '{}'", map->name));
  }
  if (const auto data = loadMapDocument(files, contentIdOfAssetPath(name).value_or(name))) {
    const auto width = static_cast<float>(data->tiles.width * MapTileSize);
    const auto height = static_cast<float>(data->tiles.height * MapTileSize);
    if (std::abs((map->picture.x * height) - (map->picture.y * width)) > height) {
      problems.push_back(std::format("its picture is {}x{} and the map's background {}x{}",
                                     map->picture.x, map->picture.y, width, height));
    }
    addSpriteProblems(problems, *map, data->objects ? data->objects->instances.size() : 0);
  }
  return joined(problems);
}

} // namespace

core::Result<void> checkAmbience(const VirtualFileSystem& files, const AssetId& id) {
  if (id.str() == AmbienceId) {
    return checkCatalog(files);
  }
  if (id.str().starts_with("map/") && id.str().ends_with(std::format("/{}", AmbienceLeaf))) {
    return checkMap(files, id);
  }
  return {};
}

} // namespace dwe::assets
