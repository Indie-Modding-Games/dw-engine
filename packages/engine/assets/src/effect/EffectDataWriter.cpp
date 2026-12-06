#include "effect/EffectDataWriter.hpp"

#include <array>
#include <format>
#include <optional>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

#include "effect/EffectYaml.hpp"

namespace dwe::assets::effect {

namespace {

using core::YamlNode;

constexpr std::string_view NullText = "null";
constexpr std::size_t HexDigitsPerByte = 2;
constexpr std::uint32_t ByteBits = 8;
constexpr std::uint32_t ByteMask = 0xFF;
// A free instance starts with a frame of -1 (battle_effect.c: EfeInstance.frame; spawn looks for
// one).
constexpr std::int64_t FreeInstanceFrame = -1;
constexpr std::size_t Int32Size = 4;
constexpr std::size_t Int16Size = 2;
// A clut_colors colour: red, green, blue and STP.
constexpr std::size_t ClutColorFields = 4;
// battle_effect.c: EfeTechBoneOffset is 10 bytes; a negative type ends a list.
constexpr std::size_t BoneOffsetEntrySize = 10;
constexpr std::int64_t BoneOffsetsEnd = -1;
// EfeUvKeyframe.
constexpr std::size_t UvKeyframeSize = 4;
constexpr std::size_t ParallaxSpriteSize = 10;
// The negative size that ends a list of parallax sprites.
constexpr std::int64_t ListEnd = -1;

} // namespace

core::Result<void> DataWriter::item(const YamlNode& node) {
  auto at = integerOf(node, "at");
  auto kind = textOf(node, "kind");
  if (!at || !kind) {
    return std::unexpected{!at ? at.error() : kind.error()};
  }
  return itemOfKind(node, *kind, static_cast<std::uint32_t>(*at));
}

core::Result<void> DataWriter::itemOfKind(const YamlNode& node, std::string_view kind,
                                          std::uint32_t at) {
  if (kind == "instances") {
    return instances(node, at);
  }
  if (kind == "variable" || kind == "table") {
    return sizedItem(node, kind, at);
  }
  if (kind == "int32" || kind == "parent_field" || kind == "quad_corner") {
    return int32Item(node, at);
  }
  if (kind == "vector" || kind == "color" || kind == "int32_array") {
    return writeList(node, "values", at, Int32Size);
  }
  if (kind == "unused" || kind == "unreferenced") {
    return writeBytes(node, "bytes", at);
  }
  if (kind == "bone_offsets") {
    return boneOffsets(node, at);
  }
  if (kind == "tile_offsets") {
    return writeList(node, "values", at, Int16Size);
  }
  if (kind == "tile_map") {
    return tileMap(node, at);
  }
  if (kind == "parallax_sprites") {
    return parallaxSprites(node, at);
  }
  if (kind == "uv_keyframes") {
    return uvKeyframes(node, at);
  }
  if (kind == "clut_row") {
    // A palette's 16-bit colours, as hex.
    return writeList(node, "colors", at, Int16Size);
  }
  if (kind == "clut_colors") {
    // Colours as rows of four 16-bit values: red, green, blue and STP.
    return clutColors(node, at);
  }
  return {};
}

// A variable, or a table of values followed by its tail bytes.
core::Result<void> DataWriter::sizedItem(const YamlNode& node, std::string_view kind,
                                         std::uint32_t at) {
  auto width = integerOf(node, "width");
  if (!width) {
    return std::unexpected{width.error()};
  }
  const auto size = static_cast<std::size_t>(*width);
  if (kind == "variable") {
    const YamlNode* value = node.find("value");
    return value == nullptr ? core::Result<void>{} : writeValue(node, *value, at, size);
  }
  if (auto written = writeList(node, "values", at, size); !written) {
    return written;
  }
  const YamlNode* values = node.find("values");
  const std::size_t count = values != nullptr ? values->items().size() : 0;
  return writeBytes(node, "tail", at + static_cast<std::uint32_t>(count * size));
}

core::Result<void> DataWriter::int32Item(const YamlNode& node, std::uint32_t at) {
  auto size = integerOf(node, "size");
  if (const YamlNode* value = node.find("value"); value != nullptr) {
    return writeValue(node, *value, at, size ? static_cast<std::size_t>(*size) : Int32Size);
  }
  return writeList(node, "values", at, Int32Size);
}

core::Result<void> DataWriter::write(const YamlNode& node, std::uint32_t at, std::int64_t value,
                                     std::size_t size) {
  if (std::size_t{at} + size > program_->data.size()) {
    return core::fail(
        std::format("line {}: data at {:#06x} runs past the data area", node.line(), at));
  }
  auto bits = static_cast<std::uint64_t>(value);
  for (std::size_t i = 0; i < size; ++i) {
    program_->data[at + i] = static_cast<std::byte>(bits & ByteMask);
    bits >>= ByteBits;
  }
  return {};
}

// A value, or nothing when the YAML says null (fill).
core::Result<void> DataWriter::writeValue(const YamlNode& node, const YamlNode& value,
                                          std::uint32_t at, std::size_t size) {
  if (!value.isScalar() || value.text() == NullText) {
    return {};
  }
  const std::optional<std::int64_t> number = parseInteger(value.text());
  if (!number) {
    return core::fail(std::format("line {}: {} is not a number", value.line(), value.text()));
  }
  return write(node, at, *number, size);
}

core::Result<void> DataWriter::writeList(const YamlNode& node, std::string_view key,
                                         std::uint32_t at, std::size_t size) {
  const YamlNode* list = node.find(key);
  if (list == nullptr || !list->isSequence()) {
    return {};
  }
  for (const YamlNode& value : list->items()) {
    if (auto written = writeValue(node, value, at, size); !written) {
      return written;
    }
    at += static_cast<std::uint32_t>(size);
  }
  return {};
}

core::Result<void> DataWriter::writeBytes(const YamlNode& node, std::string_view key,
                                          std::uint32_t at) {
  const YamlNode* bytes = node.find(key);
  if (bytes == nullptr) {
    return {};
  }
  const std::string& text = bytes->text();
  for (std::size_t i = 0; i + 1 < text.size(); i += HexDigitsPerByte) {
    const auto byte =
        parseNumber<std::uint8_t>(std::string_view{text}.substr(i, HexDigitsPerByte), HexBase);
    if (!byte) {
      return core::fail(std::format("line {}: {} is not hex bytes", node.line(), key));
    }
    if (auto written = write(node, at + static_cast<std::uint32_t>(i / HexDigitsPerByte), *byte, 1);
        !written) {
      return written;
    }
  }
  return {};
}

core::Result<void> DataWriter::clutColors(const YamlNode& node, std::uint32_t at) {
  const YamlNode* rows = node.find("colors");
  if (rows == nullptr || !rows->isSequence()) {
    return {};
  }
  for (const YamlNode& row : rows->items()) {
    if (!row.isSequence() || row.items().size() != ClutColorFields) {
      return core::fail(
          std::format("line {}: a colour needs {} values", row.line(), ClutColorFields));
    }
    for (const YamlNode& value : row.items()) {
      if (auto written = writeValue(node, value, at, Int16Size); !written) {
        return written;
      }
      at += static_cast<std::uint32_t>(Int16Size);
    }
  }
  return {};
}

// EfeTechBoneOffset: s16 type, s16 bone, s16 x, y, z; the type stays a name.
core::Result<void> DataWriter::boneOffsets(const YamlNode& node, std::uint32_t at) {
  std::vector<EffectBoneOffset> list;
  if (const YamlNode* entries = node.find("entries"); entries != nullptr) {
    for (const YamlNode& entry : entries->items()) {
      auto item =
          boneOffset(entry, at + static_cast<std::uint32_t>(list.size() * BoneOffsetEntrySize));
      if (!item) {
        return std::unexpected{item.error()};
      }
      list.push_back(std::move(*item));
    }
  }
  // The end of the list: a negative type.
  if (auto written = write(node, at + static_cast<std::uint32_t>(list.size() * BoneOffsetEntrySize),
                           BoneOffsetsEnd, Int16Size);
      !written) {
    return written;
  }
  program_->boneOffsets[at] = std::move(list);
  return {};
}

core::Result<EffectBoneOffset> DataWriter::boneOffset(const YamlNode& entry, std::uint32_t at) {
  EffectBoneOffset item;
  auto species = textOf(entry, "digimon");
  auto bone = integerOf(entry, "bone");
  const YamlNode* offset = entry.find("offset");
  if (!species || !bone || offset == nullptr || offset->items().size() != item.offset.size()) {
    return core::fail(
        std::format("line {}: a bone offset needs a species, bone and offset", entry.line()));
  }
  item.species = *species;
  item.bone = static_cast<std::int16_t>(*bone);
  if (auto written = write(entry, at + Int16Size, item.bone, Int16Size); !written) {
    return std::unexpected{written.error()};
  }
  for (std::size_t axis = 0; axis < item.offset.size(); ++axis) {
    const auto value = parseInteger(offset->items()[axis].text());
    if (!value) {
      return core::fail(
          std::format("line {}: {} is not a number", entry.line(), offset->items()[axis].text()));
    }
    item.offset.at(axis) = static_cast<std::int16_t>(*value);
    const auto axisAt = at + static_cast<std::uint32_t>((2 + axis) * Int16Size);
    if (auto written = write(entry, axisAt, *value, Int16Size); !written) {
      return std::unexpected{written.error()};
    }
  }
  return item;
}

// BTL_renderScrollingBackground's tiles: rows of s8 indices into its tile offsets.
core::Result<void> DataWriter::tileMap(const YamlNode& node, std::uint32_t at) {
  const YamlNode* rows = node.find("tiles");
  if (rows == nullptr || !rows->isSequence()) {
    return {};
  }
  for (const YamlNode& row : rows->items()) {
    for (const YamlNode& tile : row.items()) {
      if (auto written = writeValue(node, tile, at, 1); !written) {
        return written;
      }
      ++at;
    }
  }
  return {};
}

// EfeParallaxSprite: s16 size, x, y, depth, u; a negative size ends the list.
core::Result<void> DataWriter::parallaxSprites(const YamlNode& node, std::uint32_t at) {
  if (const YamlNode* entries = node.find("entries"); entries != nullptr) {
    for (const YamlNode& entry : entries->items()) {
      for (std::uint32_t field = 0; const char* key : {"size", "x", "y", "depth", "u"}) {
        const YamlNode* value = entry.find(key);
        if (value == nullptr) {
          return core::fail(std::format("line {}: a parallax sprite needs {}", entry.line(), key));
        }
        if (auto written = writeValue(entry, *value, at + (field * Int16Size), Int16Size);
            !written) {
          return written;
        }
        ++field;
      }
      at += static_cast<std::uint32_t>(ParallaxSpriteSize);
    }
  }
  return write(node, at, ListEnd, Int16Size);
}

// s32 count, then per keyframe s16 frames, s8 du, s8 dv (EfeUvKeyframe).
core::Result<void> DataWriter::uvKeyframes(const YamlNode& node, std::uint32_t at) {
  const YamlNode* keyframes = node.find("keyframes");
  if (keyframes == nullptr) {
    return {};
  }
  const std::size_t count = keyframes->items().size();
  if (auto written = write(node, at, static_cast<std::int64_t>(count), Int32Size); !written) {
    return written;
  }
  std::uint32_t entryAt = at + static_cast<std::uint32_t>(Int32Size);
  for (const YamlNode& keyframe : keyframes->items()) {
    auto frames = integerOf(keyframe, "frames");
    auto du = integerOf(keyframe, "du");
    auto dv = integerOf(keyframe, "dv");
    if (!frames || !du || !dv) {
      return core::fail(
          std::format("line {}: a UV keyframe needs frames, du and dv", keyframe.line()));
    }
    for (auto [value, offset, size] :
         std::array{std::tuple{*frames, 0U, Int16Size}, std::tuple{*du, 2U, std::size_t{1}},
                    std::tuple{*dv, 3U, std::size_t{1}}}) {
      if (auto written = write(keyframe, entryAt + offset, value, size); !written) {
        return written;
      }
    }
    entryAt += static_cast<std::uint32_t>(UvKeyframeSize);
  }
  return {};
}

core::Result<void> DataWriter::instances(const YamlNode& node, std::uint32_t at) {
  if (node.find("bytes") != nullptr) {
    return writeBytes(node, "bytes", at);
  }
  auto count = integerOf(node, "count");
  auto stride = integerOf(node, "stride");
  if (!count || !stride) {
    return std::unexpected{!count ? count.error() : stride.error()};
  }
  for (std::int64_t i = 0; i < *count; ++i) {
    if (auto written =
            write(node, at + static_cast<std::uint32_t>(i * *stride), FreeInstanceFrame, Int32Size);
        !written) {
      return written;
    }
  }
  return {};
}

} // namespace dwe::assets::effect
