#include <CoreYaml.hpp>
#include <MapDocument.hpp>
#include <YamlReader.hpp>

#include <array>
#include <format>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "map_document_reader.hpp"

namespace dwe::assets {

namespace {

using core::YamlNode;
using CollisionLegend = std::array<std::optional<std::uint8_t>, 256>;

constexpr std::size_t YamlCellCount =
    static_cast<std::size_t>(MapCollision::Size) * MapCollision::Size;

std::optional<std::uint8_t> hexDigit(char c) {
  if (c >= '0' && c <= '9') {
    return static_cast<std::uint8_t>(c - '0');
  }
  if (c >= 'a' && c <= 'f') {
    return static_cast<std::uint8_t>(c - 'a' + 10);
  }
  if (c >= 'A' && c <= 'F') {
    return static_cast<std::uint8_t>(c - 'A' + 10);
  }
  return std::nullopt;
}

void checkCollisionSize(YamlReader& reader, const YamlNode& node) {
  const auto width = reader.integer<std::int32_t>(reader.field(node, "width"));
  const auto height = reader.integer<std::int32_t>(reader.field(node, "height"));
  if (reader.ok() && (width != MapCollision::Size || height != MapCollision::Size)) {
    reader.fail(node, std::format("the collision grid must be {0} x {0}", MapCollision::Size));
  }
}

bool readHexEncoding(YamlReader& reader, const YamlNode& node) {
  const std::string encoding = reader.text(reader.field(node, "encoding"));
  const bool hex = encoding == "hex";
  if (reader.ok() && !hex && encoding != "legend") {
    reader.fail(reader.field(node, "encoding"), "the collision encoding must be 'legend' or 'hex'");
  }
  return hex;
}

CollisionLegend readLegend(YamlReader& reader, const YamlNode& node) {
  CollisionLegend legend{};
  for (const YamlNode& item : reader.sequence(node, "legend")) {
    if (!reader.expectKeys(item, "a legend entry", {"cell", "value"})) {
      break;
    }
    const std::string cell = reader.text(reader.field(item, "cell"));
    const auto value = reader.integer<std::uint8_t>(reader.field(item, "value"));
    if (reader.ok() && cell.size() != 1) {
      reader.fail(item, "a legend cell must be one character");
    }
    if (reader.ok()) {
      legend.at(static_cast<unsigned char>(cell.front())) = value;
    }
  }
  return legend;
}

std::optional<std::uint8_t> decodeCell(std::string_view text, std::size_t at, bool hex,
                                       const CollisionLegend& legend) {
  if (!hex) {
    return legend.at(static_cast<unsigned char>(text[at]));
  }
  const auto high = hexDigit(text[at]);
  const auto low = hexDigit(text[at + 1]);
  if (!high || !low) {
    return std::nullopt;
  }
  return static_cast<std::uint8_t>((*high << 4U) | *low);
}

void readCollisionRow(YamlReader& reader, const YamlNode& row, bool hex,
                      const CollisionLegend& legend, std::vector<std::uint8_t>& values) {
  const std::size_t rowLength = hex ? 2 * MapCollision::Size : MapCollision::Size;
  const std::string text = reader.text(row);
  if (reader.ok() && text.size() != rowLength) {
    reader.fail(row, std::format("a collision row must have {} characters, not {}", rowLength,
                                 text.size()));
  }
  for (std::size_t i = 0; reader.ok() && i < text.size(); i += hex ? 2 : 1) {
    const std::optional<std::uint8_t> value = decodeCell(text, i, hex, legend);
    if (!value) {
      reader.fail(row, std::format("collision cell '{}' is not in the legend", text[i]));
      return;
    }
    values.push_back(*value);
  }
}

} // namespace

MapCollision readMapCollision(YamlReader& reader, const YamlNode& node) {
  if (!reader.expectKeys(node, "collision", {"width", "height", "encoding", "legend", "rows"})) {
    return {};
  }
  checkCollisionSize(reader, node);
  const bool hex = readHexEncoding(reader, node);
  const CollisionLegend legend = readLegend(reader, reader.field(node, "legend"));

  std::vector<std::uint8_t> values;
  values.reserve(YamlCellCount);
  for (const YamlNode& row :
       reader.sequence(reader.field(node, "rows"), "collision rows", MapCollision::Size)) {
    readCollisionRow(reader, row, hex, legend, values);
  }
  if (!reader.ok()) {
    return {};
  }
  return MapCollision::fromValues(std::move(values)).value_or(MapCollision{});
}

core::Result<MapCollision> parseMapCollision(std::string_view yaml) {
  auto tree = core::parseYaml(yaml);
  if (!tree) {
    return std::unexpected{core::Error{std::format("collision: {}", tree.error().message)}};
  }
  YamlReader reader;
  MapCollision collision = readMapCollision(reader, *tree);
  return reader.finish(std::move(collision), "collision");
}

} // namespace dwe::assets
