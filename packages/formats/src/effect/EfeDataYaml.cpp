#include "EfeDataYaml.hpp"

#include <yaml/yaml_values.hpp>

#include <format>
#include <string>
#include <string_view>
#include <utility>

#include "EfeInstructionYaml.hpp"

namespace dwe::formats::effect {

namespace {

using core::YamlNode;
using yaml::null;
using yaml::number;
using yaml::quoted;

constexpr std::size_t TileMapColumns = 11;
constexpr std::size_t TileMapRows = 9;
constexpr std::size_t RibbonPointCount = 10;
constexpr std::uint32_t DataListEntrySize = 10;
constexpr std::uint8_t DataFillByte = 0xCD;

std::string_view kindName(EfeArgKind kind) {
  using enum EfeArgKind;
  switch (kind) {
  case Value:
  case Unused:
  case Code:
    return "address";
  case Int32:
    return "int32";
  case Vector:
    return "vector";
  case Color:
    return "color";
  case BoneOffsets:
    return "bone_offsets";
  case UvKeyframes:
    return "uv_keyframes";
  case ParentField:
    return "parent_field";
  case Int32Array:
    return "int32_array";
  case ClutColors:
    return "clut_colors";
  case ClutRow:
    return "clut_row";
  case TileMap:
    return "tile_map";
  case TileOffsets:
    return "tile_offsets";
  case ParallaxSprites:
    return "parallax_sprites";
  case RibbonPoints:
    return "ribbon_points";
  case QuadCorner:
    return "quad_corner";
  }
  return "address";
}

// The entries of a list of 10-byte records, each written by entryOf.
template <typename Entry>
YamlNode listEntries(const EfeDataItem& item, Entry entryOf) {
  YamlNode list = YamlNode::sequence();
  for (std::uint32_t at = item.offset; at + DataListEntrySize <= item.offset + item.size;
       at += DataListEntrySize) {
    list.append(entryOf(at));
  }
  return list;
}

void setKindAndSize(YamlNode& node, std::string kind, std::uint32_t size) {
  node.set("kind", YamlNode::scalar(std::move(kind)));
  node.set("size", number(size));
}

} // namespace

std::uint8_t EfeDataBytes::byteAt(std::uint32_t at) const {
  return reader_.u8(at).value_or(DataFillByte);
}

bool EfeDataBytes::isFill(std::uint32_t at, std::uint32_t size) const {
  for (std::uint32_t i = 0; i < size; ++i) {
    if (byteAt(at + i) != DataFillByte) {
      return false;
    }
  }
  return true;
}

YamlNode EfeDataBytes::valueAt(std::uint32_t at, std::uint32_t size) const {
  if (isFill(at, size)) {
    return null();
  }
  switch (size) {
  case 1:
    return number(static_cast<std::int8_t>(byteAt(at)));
  case 2:
    return number(static_cast<std::int16_t>(halfAt(at)));
  default:
    return number(wordAt(at));
  }
}

YamlNode EfeDataBytes::values(std::uint32_t at, std::size_t count, std::uint32_t size) const {
  YamlNode list = YamlNode::sequence();
  for (std::size_t i = 0; i < count; ++i) {
    list.append(valueAt(at + (static_cast<std::uint32_t>(i) * size), size));
  }
  return list;
}

YamlNode EfeDataBytes::rows(std::uint32_t at, std::size_t rowCount, std::size_t rowLength,
                            std::uint32_t size) const {
  YamlNode list = YamlNode::sequence();
  for (std::size_t row = 0; row < rowCount; ++row) {
    list.append(values(at + (static_cast<std::uint32_t>(row * rowLength) * size), rowLength, size));
  }
  return list;
}

YamlNode EfeDataBytes::bytesText(std::uint32_t at, std::uint32_t size) const {
  std::string text;
  for (std::uint32_t i = 0; i < size; ++i) {
    text += std::format("{:02x}", byteAt(at + i));
  }
  return quoted(text);
}

YamlNode EfeDataYaml::digimonOf(std::int16_t type) const {
  if (type >= 0 && std::cmp_less(type, ids_->digimon.size())) {
    return quoted(ids_->digimon[static_cast<std::size_t>(type)]);
  }
  return number(type);
}

YamlNode EfeDataYaml::boneOffsets(const EfeDataItem& item) const {
  return listEntries(item, [&](std::uint32_t at) {
    YamlNode entry = YamlNode::mapping();
    entry.set("digimon", digimonOf(static_cast<std::int16_t>(bytes_.halfAt(at))));
    entry.set("bone", bytes_.valueAt(at + 2, 2));
    entry.set("offset", bytes_.values(at + 4, 3, 2));
    return entry;
  });
}

YamlNode EfeDataYaml::parallaxSprites(const EfeDataItem& item) const {
  return listEntries(item, [&](std::uint32_t at) {
    YamlNode entry = YamlNode::mapping();
    entry.set("size", bytes_.valueAt(at, 2));
    entry.set("x", bytes_.valueAt(at + 2, 2));
    entry.set("y", bytes_.valueAt(at + 4, 2));
    entry.set("depth", bytes_.valueAt(at + 6, 2));
    entry.set("u", bytes_.valueAt(at + 8, 2));
    return entry;
  });
}

YamlNode EfeDataYaml::keyframes(const EfeDataItem& item) const {
  YamlNode list = YamlNode::sequence();
  for (std::uint32_t at = item.offset + 4; at + 4 <= item.offset + item.size; at += 4) {
    YamlNode entry = YamlNode::mapping();
    entry.set("frames", bytes_.valueAt(at, 2));
    entry.set("du", bytes_.valueAt(at + 2, 1));
    entry.set("dv", bytes_.valueAt(at + 3, 1));
    list.append(std::move(entry));
  }
  return list;
}

YamlNode EfeDataYaml::clutRowColors(const EfeDataItem& item) const {
  YamlNode colors = YamlNode::sequence();
  for (std::size_t i = 0; i < item.size / 2; ++i) {
    colors.append(quoted(
        std::format("{:#06x}", bytes_.halfAt(item.offset + (static_cast<std::uint32_t>(i) * 2)))));
  }
  return colors;
}

YamlNode EfeDataYaml::tileMap(std::uint32_t at) const {
  YamlNode list = YamlNode::sequence();
  for (std::size_t row = 0; row < TileMapRows; ++row) {
    YamlNode tiles = YamlNode::sequence();
    for (std::size_t column = 0; column < TileMapColumns; ++column) {
      tiles.append(
          number(bytes_.byteAt(at + static_cast<std::uint32_t>((row * TileMapColumns) + column))));
    }
    list.append(std::move(tiles));
  }
  return list;
}

// Without a size the colour index is not a number the scripts push or bound, so the row is not
// known. A count means the index is computed: the row starts at any of these colours, so all the
// rows span is listed.
void EfeDataYaml::setClutRow(YamlNode& node, const EfeDataItem& item) const {
  if (item.size == 0) {
    return;
  }
  if (item.count > 0) {
    node.set("row_starts", number(item.count));
  }
  node.set("colors", clutRowColors(item));
}

void EfeDataYaml::setArgumentValues(YamlNode& node, const EfeDataItem& item) const {
  using enum EfeArgKind;
  const std::uint32_t at = item.offset;
  switch (item.argKind) {
  case Int32:
    node.set("value", bytes_.valueAt(at, 4));
    break;
  case Vector:
  case Color:
  case Int32Array:
    node.set("values", bytes_.values(at, item.size / 4, 4));
    break;
  case QuadCorner:
    if (item.size > 0) {
      node.set("values", bytes_.values(at, item.size / 4, 4));
    }
    break;
  case BoneOffsets:
    node.set("entries", boneOffsets(item));
    break;
  case ParallaxSprites:
    node.set("entries", parallaxSprites(item));
    break;
  case UvKeyframes:
    node.set("keyframes", keyframes(item));
    break;
  case ParentField:
    if (item.size == 1 || item.size == 2) {
      node.set("value", bytes_.valueAt(at, item.size));
    } else if (item.size > 0) {
      node.set("values", bytes_.values(at, item.size / 4, 4));
    }
    break;
  case ClutColors:
    node.set("colors", bytes_.rows(at, item.size / 8, 4, 2));
    break;
  case ClutRow:
    setClutRow(node, item);
    break;
  case TileMap:
    node.set("tiles", tileMap(at));
    break;
  case TileOffsets:
    node.set("values", bytes_.values(at, item.size / 2, 2));
    break;
  case RibbonPoints:
    node.set("points", bytes_.rows(at, RibbonPointCount, 4, 2));
    break;
  case Value:
  case Unused:
  case Code:
    break;
  }
}

void EfeDataYaml::setInstances(YamlNode& node, const EfeDataItem& item) const {
  node.set("kind", YamlNode::scalar("instances"));
  node.set("count", number(item.count));
  node.set("stride", number(item.stride));
  bool free = true;
  for (std::int16_t i = 0; i < item.count; ++i) {
    const std::uint32_t at = item.offset + static_cast<std::uint32_t>(i * item.stride);
    free = free && bytes_.wordAt(at) == -1 &&
           bytes_.isFill(at + 4, static_cast<std::uint32_t>(item.stride) - 4);
  }
  node.set("free", yaml::boolean(free));
  if (!free) {
    node.set("bytes", bytes_.bytesText(item.offset, item.size));
  }
}

void EfeDataYaml::setTable(YamlNode& node, const EfeDataItem& item) const {
  const auto width = static_cast<std::uint32_t>(item.width);
  node.set("kind", YamlNode::scalar("table"));
  node.set("width", number(width));
  node.set("size", number(item.size));
  node.set("values", bytes_.values(item.offset, item.size / width, width));
  if (item.size % width != 0) {
    node.set("tail",
             bytes_.bytesText(item.offset + (item.size / width * width), item.size % width));
  }
}

YamlNode EfeDataYaml::dataItem(const EfeDataItem& item) const {
  YamlNode node = YamlNode::mapping();
  node.set("at", quoted(efeOffsetText(item.offset)));
  switch (item.kind) {
  case EfeDataKind::Instances:
    setInstances(node, item);
    break;
  case EfeDataKind::Variable:
    node.set("kind", YamlNode::scalar("variable"));
    node.set("width", number(static_cast<int>(item.width)));
    node.set("value", bytes_.valueAt(item.offset, item.size));
    break;
  case EfeDataKind::Table:
    setTable(node, item);
    break;
  case EfeDataKind::Argument:
    setKindAndSize(node, std::string{kindName(item.argKind)}, item.size);
    setArgumentValues(node, item);
    break;
  case EfeDataKind::Fill:
    setKindAndSize(node, "fill", item.size);
    break;
  case EfeDataKind::Unused:
    setKindAndSize(node, "unused", item.size);
    node.set("bytes", bytes_.bytesText(item.offset, item.size));
    node.set("reason", quoted(std::string{EfeUnusedReason}));
    break;
  case EfeDataKind::Unreferenced:
    setKindAndSize(node, "unreferenced", item.size);
    node.set("bytes", bytes_.bytesText(item.offset, item.size));
    break;
  }
  return node;
}

} // namespace dwe::formats::effect
