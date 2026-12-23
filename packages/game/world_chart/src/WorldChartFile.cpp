#include <WorldChartFile.hpp>
#include <YamlReader.hpp>

#include <expected>
#include <format>
#include <optional>
#include <utility>

namespace dwe::game::world_chart {

namespace {

using assets::YamlReader;
using core::YamlNode;

constexpr std::size_t MaxPoints = 4096;

std::string readAbout(YamlReader& reader, const YamlNode& node) {
  if (!node.isMapping()) {
    return {};
  }
  const YamlNode* about = node.find("about");
  return about == nullptr ? std::string{} : reader.text(*about);
}

glm::vec2 readPoint(YamlReader& reader, const YamlNode& node) {
  const auto pair = reader.sequence(node, "a point", 2);
  return pair.size() == 2 ? glm::vec2{reader.number(pair[0]), reader.number(pair[1])}
                          : glm::vec2{0.0F};
}

std::vector<glm::vec2> readPoints(YamlReader& reader, const YamlNode& node, std::string_view what,
                                  std::size_t least) {
  std::vector<glm::vec2> points;
  const auto items = reader.sequence(node, what);
  if (items.size() < least || items.size() > MaxPoints) {
    reader.fail(node, std::format("{} has {} points", what, items.size()));
    return points;
  }
  for (const YamlNode& item : items) {
    points.push_back(readPoint(reader, item));
  }
  return points;
}

Box readBox(YamlReader& reader, const YamlNode& node) {
  const auto sides = reader.sequence(node, "a box", 4);
  if (sides.size() != 4) {
    return {};
  }
  const glm::vec2 min{reader.number(sides[0]), reader.number(sides[1])};
  const glm::vec2 size{reader.number(sides[2]), reader.number(sides[3])};
  if (size.x <= 0.0F || size.y <= 0.0F) {
    reader.fail(node, "the box is empty");
  }
  return {.min = min, .max = min + size};
}

// A name of a fixed list, such as a road's kind.
template <typename Enum>
Enum readName(YamlReader& reader, const YamlNode& node, std::string_view what,
              std::optional<Enum> (*find)(std::string_view)) {
  const std::string name = reader.text(node);
  const auto found = find(name);
  if (!found) {
    reader.fail(node, std::format("there is no {} «{}»", what, name));
  }
  return found.value_or(Enum{});
}

Zone readZone(YamlReader& reader, const YamlNode& node) {
  Zone zone;
  if (!reader.expectKeys(node, "a zone", {"id", "name", "main", "at"}, {"about", "outlines"})) {
    return zone;
  }
  const YamlNode& name = reader.field(node, "name");
  zone.id = reader.text(reader.field(node, "id"));
  zone.nameSlot = core::scalarNumber<std::int32_t>(name);
  zone.nameKey = zone.nameSlot ? std::string{} : reader.text(name);
  zone.about = readAbout(reader, node);
  zone.mainPlace = reader.text(reader.field(node, "main"));
  zone.at = readPoint(reader, reader.field(node, "at"));
  if (const YamlNode* outlines = node.find("outlines")) {
    for (const YamlNode& outline : reader.sequence(*outlines, "outlines")) {
      zone.outlines.push_back(readPoints(reader, outline, "an outline", 3));
    }
  }
  return zone;
}

Place readPlace(YamlReader& reader, const YamlNode& node) {
  Place place;
  if (!reader.expectKeys(node, "a place", {"id", "zone", "at", "name"},
                         {"services", "below", "inside"})) {
    return place;
  }
  place.id = reader.text(reader.field(node, "id"));
  place.zone = reader.text(reader.field(node, "zone"));
  place.at = readPoint(reader, reader.field(node, "at"));
  place.nameKey = reader.text(reader.field(node, "name"));
  if (const YamlNode* services = node.find("services")) {
    for (const YamlNode& service : reader.sequence(*services, "services")) {
      place.services.push_back(readName(reader, service, "service", &serviceOf));
    }
  }
  for (const Hanging hanging : {Hanging::Below, Hanging::Inside}) {
    if (const YamlNode* anchor = node.find(nameOf(hanging))) {
      place.anchor = reader.text(*anchor);
      place.hanging = hanging;
    }
  }
  return place;
}

Road readRoad(YamlReader& reader, const YamlNode& node) {
  if (!reader.expectKeys(node, "a road", {"from", "to", "kind", "path"})) {
    return {};
  }
  return {.from = reader.text(reader.field(node, "from")),
          .to = reader.text(reader.field(node, "to")),
          .kind = readName(reader, reader.field(node, "kind"), "kind of road", &roadKindOf),
          .path = readPoints(reader, reader.field(node, "path"), "a path", 2)};
}

Land readLand(YamlReader& reader, const YamlNode& node) {
  if (!reader.expectKeys(node, "a land", {"id", "name", "at", "box"}, {"about", "seaway"})) {
    return {};
  }
  const YamlNode* seaway = node.find("seaway");
  return {.id = reader.text(reader.field(node, "id")),
          .nameKey = reader.text(reader.field(node, "name")),
          .about = readAbout(reader, node),
          .at = readPoint(reader, reader.field(node, "at")),
          .box = readBox(reader, reader.field(node, "box")),
          .seaway = seaway == nullptr ? std::vector<glm::vec2>{}
                                      : readPoints(reader, *seaway, "a seaway", 2)};
}

void readTiles(YamlReader& reader, const YamlNode& node, Picture& picture) {
  if (reader.expectKeys(node, "the tiles", {"columns", "rows", "from_scale"})) {
    picture.columns = reader.integer<std::uint8_t>(reader.field(node, "columns"));
    picture.rows = reader.integer<std::uint8_t>(reader.field(node, "rows"));
    picture.detailScale = reader.number(reader.field(node, "from_scale"));
  }
}

Picture readPicture(YamlReader& reader, const YamlNode& node) {
  Picture picture;
  if (!reader.expectKeys(node, "a picture", {"image", "box"}, {"tiles"})) {
    return picture;
  }
  picture.image = reader.text(reader.field(node, "image"));
  picture.box = readBox(reader, reader.field(node, "box"));
  if (const YamlNode* tiles = node.find("tiles")) {
    readTiles(reader, *tiles, picture);
  }
  return picture;
}

void readMaps(YamlReader& reader, const YamlNode& node, WorldChart& chart) {
  if (!node.isMapping()) {
    reader.fail(node, "maps is not a mapping");
    return;
  }
  for (const core::YamlEntry& entry : node.entries()) {
    if (reader.expectKeys(entry.value, "a map's spot", {"place", "at"})) {
      chart.maps.insert_or_assign(
          entry.key, MapSpot{.place = reader.text(reader.field(entry.value, "place")),
                             .at = readPoint(reader, reader.field(entry.value, "at"))});
    }
  }
}

template <typename Item>
void readList(YamlReader& reader, const YamlNode& root, std::string_view key,
              std::vector<Item>& items, Item (*read)(YamlReader&, const YamlNode&)) {
  if (const YamlNode* list = root.find(key)) {
    for (const YamlNode& node : reader.sequence(*list, key)) {
      items.push_back(read(reader, node));
    }
  }
}

} // namespace

core::Result<WorldChart> parseWorldChart(std::string_view yaml, std::string_view context) {
  auto document =
      assets::readYamlDocument(yaml, context, "the world map", {},
                               {"zones", "places", "roads", "lands", "pictures", "maps"});
  if (!document) {
    return std::unexpected{document.error()};
  }
  auto& [root, reader] = *document;
  WorldChart chart;
  readList(reader, root, "zones", chart.zones, &readZone);
  readList(reader, root, "places", chart.places, &readPlace);
  readList(reader, root, "roads", chart.roads, &readRoad);
  readList(reader, root, "lands", chart.lands, &readLand);
  readList(reader, root, "pictures", chart.pictures, &readPicture);
  if (const YamlNode* maps = root.find("maps")) {
    readMaps(reader, *maps, chart);
  }
  return reader.finish(std::move(chart), context);
}

} // namespace dwe::game::world_chart
