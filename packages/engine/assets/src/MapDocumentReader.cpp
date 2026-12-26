#include <AssetsMessages.hpp>
#include <CoreYaml.hpp>
#include <MapDocument.hpp>
#include <YamlReader.hpp>

#include <charconv>
#include <format>
#include <span>
#include <system_error>
#include <utility>

#include "map/MapFigures.hpp"
#include "map/MapFiguresOf.hpp"
#include "map_document_reader.hpp"

namespace dwe::assets {

namespace {

using core::YamlNode;

constexpr std::size_t LightCount = 3;
constexpr std::size_t WarpCount = 10;
// The optional key naming the map whose backgrounds and textures a map uses.
constexpr std::string_view AssetsFromKey = "assets_from";

MapColor readColor(YamlReader& reader, const YamlNode& node) {
  if (!reader.expectKeys(node, "a color", {"r", "g", "b"})) {
    return {};
  }
  return {.r = reader.integer<std::int32_t>(reader.field(node, "r")),
          .g = reader.integer<std::int32_t>(reader.field(node, "g")),
          .b = reader.integer<std::int32_t>(reader.field(node, "b"))};
}

template <std::size_t N>
std::array<std::int32_t, N> readIntegers(YamlReader& reader, const YamlNode& node,
                                         std::string_view what) {
  std::array<std::int32_t, N> values{};
  const std::span<const YamlNode> items = reader.sequence(node, what, N);
  for (std::size_t i = 0; i < items.size(); ++i) {
    values.at(i) = reader.integer<std::int32_t>(items[i]);
  }
  return values;
}

MapCameraSetup readCamera(YamlReader& reader, const YamlNode& node) {
  if (!reader.expectKeys(node, "camera", {"viewpoint", "reference", "projection"})) {
    return {};
  }
  return {.viewpoint = readMapVector(reader, reader.field(node, "viewpoint")),
          .reference = readMapVector(reader, reader.field(node, "reference")),
          .projection = reader.integer<std::int32_t>(reader.field(node, "projection"))};
}

std::array<MapLight, 3> readLights(YamlReader& reader, const YamlNode& node) {
  std::array<MapLight, LightCount> lights{};
  const std::span<const YamlNode> items = reader.sequence(node, "lights", LightCount);
  for (std::size_t i = 0; i < items.size(); ++i) {
    if (reader.expectKeys(items[i], "a light", {"direction", "color"})) {
      lights.at(i) = {.direction = readMapVector(reader, reader.field(items[i], "direction")),
                      .color = readColor(reader, reader.field(items[i], "color"))};
    }
  }
  return lights;
}

MapRegions readRegions(YamlReader& reader, const YamlNode& node) {
  if (!reader.expectKeys(node, "regions", {"a", "b"})) {
    return {};
  }
  return {.a = readIntegers<4>(reader, reader.field(node, "a"), "region a"),
          .b = readIntegers<4>(reader, reader.field(node, "b"), "region b")};
}

// Splits a row of space-separated numbers.
void readTileRow(YamlReader& reader, const YamlNode& node, std::int32_t width,
                 std::vector<std::int32_t>& cells) {
  const std::string text = reader.text(node);
  std::int32_t count = 0;
  const char* cursor = text.data();
  const char* const end = text.data() + text.size();
  while (reader.ok() && cursor < end) {
    std::int32_t value = 0;
    const auto [next, error] = std::from_chars(cursor, end, value);
    if (error != std::errc{} || (next != end && *next != ' ')) {
      reader.fail(node, "a tile row must be numbers separated by single spaces");
      return;
    }
    cells.push_back(value);
    ++count;
    cursor = next == end ? end : next + 1;
  }
  if (reader.ok() && count != width) {
    reader.fail(node, std::format("a tile row must have {} tiles, not {}", width, count));
  }
}

MapTiles readTiles(YamlReader& reader, const YamlNode& node) {
  if (!reader.expectKeys(node, "tiles", {"width", "height", "rows"})) {
    return {};
  }
  MapTiles tiles{.width = reader.integer<std::int32_t>(reader.field(node, "width")),
                 .height = reader.integer<std::int32_t>(reader.field(node, "height")),
                 .cells = {}};
  if (tiles.width < 0 || tiles.height < 0) {
    reader.fail(node, "the tile grid cannot have a negative size");
    return {};
  }
  const std::span<const YamlNode> rows = reader.sequence(reader.field(node, "rows"), "tile rows",
                                                         static_cast<std::size_t>(tiles.height));
  tiles.cells.reserve(static_cast<std::size_t>(tiles.width) *
                      static_cast<std::size_t>(tiles.height));
  for (const YamlNode& row : rows) {
    readTileRow(reader, row, tiles.width, tiles.cells);
  }
  return tiles;
}

std::vector<MapImage> readImages(YamlReader& reader, const YamlNode& node) {
  std::vector<MapImage> images;
  for (const YamlNode& item : reader.sequence(node, "images")) {
    if (reader.expectKeys(item, "an image", {"bits_per_pixel", "offset", "size"})) {
      images.push_back(
          {.bitsPerPixel = reader.integer<std::int32_t>(reader.field(item, "bits_per_pixel")),
           .offset = reader.integer<std::int64_t>(reader.field(item, "offset")),
           .size = reader.integer<std::int64_t>(reader.field(item, "size"))});
    }
  }
  return images;
}

MapSprite readSprite(YamlReader& reader, const YamlNode& node) {
  if (!reader.expectKeys(
          node, "a sprite",
          {"tex_x", "tex_y", "width", "height", "position", "clut", "transparency"})) {
    return {};
  }
  return {.texX = reader.integer<std::int32_t>(reader.field(node, "tex_x")),
          .texY = reader.integer<std::int32_t>(reader.field(node, "tex_y")),
          .width = reader.integer<std::int32_t>(reader.field(node, "width")),
          .height = reader.integer<std::int32_t>(reader.field(node, "height")),
          .position = readMapVector(reader, reader.field(node, "position")),
          .clut = reader.integer<std::int32_t>(reader.field(node, "clut")),
          .transparency = reader.integer<std::int32_t>(reader.field(node, "transparency"))};
}

MapObjectInstance readInstance(YamlReader& reader, const YamlNode& node) {
  if (!reader.expectKeys(node, "an object instance", {"frames", "x", "y", "flag"})) {
    return {};
  }
  MapObjectInstance instance{.frames = {},
                             .x = reader.integer<std::int32_t>(reader.field(node, "x")),
                             .y = reader.integer<std::int32_t>(reader.field(node, "y")),
                             .flag = reader.integer<std::int32_t>(reader.field(node, "flag"))};
  for (const YamlNode& frame : reader.sequence(reader.field(node, "frames"), "frames")) {
    if (reader.expectKeys(frame, "a frame", {"sprite", "time"})) {
      instance.frames.push_back(
          {.sprite = reader.integer<std::int32_t>(reader.field(frame, "sprite")),
           .time = reader.integer<std::int32_t>(reader.field(frame, "time"))});
    }
  }
  return instance;
}

std::optional<MapObjects> readObjects(YamlReader& reader, const YamlNode& node) {
  if (YamlReader::isNull(node) || !reader.expectKeys(node, "objects", {"sprites", "instances"})) {
    return std::nullopt;
  }
  MapObjects objects;
  for (const YamlNode& item : reader.sequence(reader.field(node, "sprites"), "sprites")) {
    objects.sprites.push_back(readSprite(reader, item));
  }
  for (const YamlNode& item : reader.sequence(reader.field(node, "instances"), "instances")) {
    objects.instances.push_back(readInstance(reader, item));
  }
  return objects;
}

std::vector<MapWarp> readWarps(YamlReader& reader, const YamlNode& node) {
  std::vector<MapWarp> warps;
  for (const YamlNode& item : reader.sequence(node, "warps", WarpCount)) {
    // An editor that only knows the original's numbers may leave target_map_id out (map_warps.hpp).
    if (!reader.expectKeys(item, "a warp",
                           {"exit", "spawn", "rotation", "target_map", "target_exit"},
                           {"target_map_id"})) {
      break;
    }
    const YamlNode* targetId = item.find("target_map_id");
    warps.push_back(
        {.exit = reader.integer<std::int32_t>(reader.field(item, "exit")),
         .spawn = readMapVector(reader, reader.field(item, "spawn")),
         .rotation = reader.integer<std::int32_t>(reader.field(item, "rotation")),
         .targetMap = reader.integer<std::int32_t>(reader.field(item, "target_map")),
         .targetMapId = targetId != nullptr ? reader.optionalText(*targetId) : std::nullopt,
         .targetExit = reader.integer<std::int32_t>(reader.field(item, "target_exit"))});
  }
  return warps;
}

MapNpc readNpc(YamlReader& reader, const YamlNode& node) {
  if (!reader.expectKeys(node, "an NPC",
                         {"type_id",        "digimon",    "follow_mode", "position",   "rotation",
                          "tracking_range", "unknown_12", "script_id",   "hp",         "mp",
                          "current_hp",     "current_mp", "off",         "def",        "speed",
                          "brain",          "bits",       "charge_mode", "unknown_2a", "moves",
                          "moves_prio",     "flee",       "ai_sections", "waypoints"})) {
    return {};
  }
  const auto integer = integerFields(reader, node);
  MapNpc npc{
      .typeId = integer("type_id"),
      .digimon = reader.optionalText(reader.field(node, "digimon")),
      .followMode = integer("follow_mode"),
      .position = readMapVector(reader, reader.field(node, "position")),
      .rotation = readMapVector(reader, reader.field(node, "rotation")),
      .trackingRange = integer("tracking_range"),
      .unknown12 = integer("unknown_12"),
      .scriptId = integer("script_id"),
      .hp = integer("hp"),
      .mp = integer("mp"),
      .currentHp = integer("current_hp"),
      .currentMp = integer("current_mp"),
      .off = integer("off"),
      .def = integer("def"),
      .speed = integer("speed"),
      .brain = integer("brain"),
      .bits = integer("bits"),
      .chargeMode = integer("charge_mode"),
      .unknown2A = integer("unknown_2a"),
      .moves = readIntegers<4>(reader, reader.field(node, "moves"), "moves"),
      .movesPriority = readIntegers<4>(reader, reader.field(node, "moves_prio"), "moves_prio"),
      .flee = readMapVector(reader, reader.field(node, "flee")),
      .aiSections = readIntegers<8>(reader, reader.field(node, "ai_sections"), "ai_sections"),
      .waypoints = {}};
  for (const YamlNode& item : reader.sequence(reader.field(node, "waypoints"), "waypoints")) {
    npc.waypoints.push_back(readMapVector(reader, item));
  }
  return npc;
}

// The id of another map under an optional key, or empty.
std::string readOtherMap(YamlReader& reader, const YamlNode& root, std::string_view key) {
  const YamlNode* node = root.find(key);
  if (node == nullptr) {
    return {};
  }
  std::string map = reader.text(*node);
  if (reader.ok() && !mapDataId(map)) {
    reader.fail(*node, std::format("'{}' is not a map id", map));
  }
  return map;
}

} // namespace

glm::ivec3 readMapVector(YamlReader& reader, const YamlNode& node) {
  if (!reader.expectKeys(node, "a vector", {"x", "y", "z"})) {
    return {};
  }
  return {reader.integer<std::int32_t>(reader.field(node, "x")),
          reader.integer<std::int32_t>(reader.field(node, "y")),
          reader.integer<std::int32_t>(reader.field(node, "z"))};
}

core::Result<MapDocument> readMapDocument(const YamlNode& root) {
  YamlReader reader;
  if (!reader.expectKeys(root, "the map data",
                         {"camera", "lights", "ambient", "regions", "tiles", "images", "objects",
                          "warps", "digimon_count", "npcs", "collision"},
                         {AssetsFromKey, FiguresKey, FiguresOfKey})) {
    return std::unexpected{reader.error("map data")};
  }
  MapDocument document;
  document.camera = readCamera(reader, reader.field(root, "camera"));
  document.lights = readLights(reader, reader.field(root, "lights"));
  document.ambient = readColor(reader, reader.field(root, "ambient"));
  document.regions = readRegions(reader, reader.field(root, "regions"));
  document.tiles = readTiles(reader, reader.field(root, "tiles"));
  document.images = readImages(reader, reader.field(root, "images"));
  document.objects = readObjects(reader, reader.field(root, "objects"));
  document.warps = readWarps(reader, reader.field(root, "warps"));
  document.digimonCount = reader.integer<std::int32_t>(reader.field(root, "digimon_count"));
  for (const YamlNode& item : reader.sequence(reader.field(root, "npcs"), "npcs")) {
    document.npcs.push_back(readNpc(reader, item));
  }
  document.figures = readMapFigures(reader, root);
  document.collision = readMapCollision(reader, reader.field(root, "collision"));
  document.assetsFrom = readOtherMap(reader, root, AssetsFromKey);
  document.figuresOf = readOtherMap(reader, root, FiguresOfKey);
  if (reader.ok() && !document.figuresOf.empty() && root.find(FiguresKey) != nullptr) {
    reader.fail(*root.find(FiguresKey),
                messages::formatMessage(messages::FiguresOfBoth, document.figuresOf));
  }
  return reader.finish(std::move(document), "map data");
}

core::Result<MapDocument> parseMapDocument(std::string_view yaml) {
  auto tree = core::parseYaml(yaml);
  if (!tree) {
    return std::unexpected{core::Error{std::format("map data: {}", tree.error().message)}};
  }
  return readMapDocument(*tree);
}

} // namespace dwe::assets
