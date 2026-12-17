#include "actors/TamerLooks.hpp"

#include <AssetId.hpp>
#include <TableComposition.hpp>
#include <VirtualFileSystem.hpp>
#include <YamlReader.hpp>

#include <game_table_document.hpp>

#include <algorithm>
#include <charconv>
#include <cstddef>
#include <cstdlib>
#include <format>
#include <iterator>
#include <system_error>
#include <utility>

namespace dwe::app {

namespace {

using assets::YamlReader;
using core::YamlNode;

constexpr std::string_view Context = "data/tamer_looks";
constexpr std::size_t ColorDigits = 6;
constexpr int Hex = 16;
constexpr std::int32_t ChannelMost = 255;
constexpr std::size_t LookChannels = 3;
constexpr std::size_t TexelBytes = 4;

constexpr std::array LookSections{
    assets::EntrySection{.section = "parts", .entryKey = "id", .numbered = false}};
constexpr assets::TableComposition LookComposition{.sections = LookSections};

std::array<std::uint8_t, 3> readColor(YamlReader& reader, const YamlNode& node) {
  std::array<std::uint8_t, 3> color{};
  const std::string text = reader.text(node);
  if (text.size() != ColorDigits + 1 || text.front() != '#') {
    reader.fail(node, "a colour is #rrggbb");
    return color;
  }
  for (std::size_t channel = 0; channel < LookChannels; ++channel) {
    const char* first = text.data() + 1 + (channel * 2);
    const auto [end, error] = std::from_chars(first, first + 2, color[channel], Hex);
    if (error != std::errc{} || end != first + 2) {
      reader.fail(node, "a colour is #rrggbb");
      return color;
    }
  }
  return color;
}

std::vector<std::string> readTexts(YamlReader& reader, const YamlNode& node, std::string_view key) {
  std::vector<std::string> texts;
  if (const YamlNode* list = node.find(key); list != nullptr) {
    for (const YamlNode& entry : reader.sequence(*list, key)) {
      texts.push_back(reader.text(entry));
    }
  }
  return texts;
}

TamerRecolor readRecolor(YamlReader& reader, const YamlNode& node) {
  TamerRecolor recolor;
  if (!reader.expectKeys(node, "a recolour", {"from", "to"}, {"range", "materials"})) {
    return recolor;
  }
  recolor.from = readColor(reader, reader.field(node, "from"));
  recolor.to = readColor(reader, reader.field(node, "to"));
  recolor.range = reader.optionalInteger<std::int32_t>(node, "range").value_or(0);
  if (recolor.range < 0 || recolor.range > ChannelMost) {
    reader.fail(node, "range is 0 to 255");
  }
  recolor.materials = readTexts(reader, node, "materials");
  return recolor;
}

TamerLookPart readPart(YamlReader& reader, const YamlNode& node) {
  TamerLookPart part;
  if (!reader.expectKeys(node, "a part", {"id", "slot", "name"},
                         {"model", "add", "hide", "recolor"})) {
    return part;
  }
  part.id = reader.text(reader.field(node, "id"));
  part.slot = reader.text(reader.field(node, "slot"));
  part.name = reader.text(reader.field(node, "name"));
  if (reader.ok() && std::ranges::find(TamerLookSlots, part.slot) == TamerLookSlots.end()) {
    reader.fail(node, std::format("no slot '{}'", part.slot));
  }
  if (const YamlNode* model = node.find("model"); model != nullptr) {
    part.model = reader.text(*model);
  }
  if (const YamlNode* add = node.find("add"); add != nullptr) {
    part.add = reader.text(*add);
  }
  part.hide = readTexts(reader, node, "hide");
  if (const YamlNode* recolors = node.find("recolor"); recolors != nullptr) {
    for (const YamlNode& recolor : reader.sequence(*recolors, "recolor")) {
      part.recolor.push_back(readRecolor(reader, recolor));
    }
  }
  return part;
}

core::Result<TamerLookBook> readBook(const YamlNode& root) {
  YamlReader reader;
  TamerLookBook book;
  if (!reader.expectKeys(root, Context, {"parts"})) {
    return reader.finish(std::move(book), Context);
  }
  for (const YamlNode& node : reader.sequence(reader.field(root, "parts"), "parts")) {
    book.parts.push_back(readPart(reader, node));
  }
  return reader.finish(std::move(book), Context);
}

bool near(std::byte value, std::uint8_t target, std::int32_t range) {
  return std::abs(std::to_integer<std::int32_t>(value) - target) <= range;
}

void recolorImage(assets::Image& image, const TamerRecolor& recolor) {
  for (std::size_t at = 0; at + TexelBytes <= image.pixels.size(); at += TexelBytes) {
    const std::span<std::byte> texel{image.pixels.data() + at, TexelBytes};
    bool matches = true;
    for (std::size_t channel = 0; channel < LookChannels; ++channel) {
      matches = matches && near(texel[channel], recolor.from[channel], recolor.range);
    }
    if (!matches) {
      continue;
    }
    for (std::size_t channel = 0; channel < LookChannels; ++channel) {
      const std::int32_t shifted = std::to_integer<std::int32_t>(texel[channel]) +
                                   recolor.to[channel] - recolor.from[channel];
      texel[channel] = static_cast<std::byte>(std::clamp(shifted, 0, ChannelMost));
    }
  }
}

void applyRecolor(assets::ModelData& model, const TamerRecolor& recolor) {
  std::vector<bool> touched(model.images.size(), recolor.materials.empty());
  for (const assets::ModelMaterial& material : model.materials) {
    if (material.image && *material.image < touched.size() &&
        std::ranges::find(recolor.materials, material.name) != recolor.materials.end()) {
      touched[*material.image] = true;
    }
  }
  for (std::size_t image = 0; image < model.images.size(); ++image) {
    if (touched[image]) {
      recolorImage(model.images[image], recolor);
    }
  }
}

bool sameSkeleton(const assets::ModelData& model, const assets::ModelData& part) {
  if (model.nodes.size() != part.nodes.size() || model.skin.has_value() != part.skin.has_value()) {
    return false;
  }
  return !model.skin || model.skin->joints == part.skin->joints;
}

void addPrimitives(assets::ModelData& model, assets::ModelData part) {
  const auto images = static_cast<std::uint32_t>(model.images.size());
  const auto materials = static_cast<std::uint32_t>(model.materials.size());
  for (assets::ModelMaterial& material : part.materials) {
    if (material.image) {
      *material.image += images;
    }
    model.materials.push_back(std::move(material));
  }
  std::ranges::move(part.images, std::back_inserter(model.images));
  for (assets::ModelPrimitive& primitive : part.primitives) {
    primitive.material += materials;
    model.primitives.push_back(std::move(primitive));
  }
}

} // namespace

const TamerLookPart* TamerLookBook::find(std::string_view id) const {
  const auto found = std::ranges::find(parts, id, &TamerLookPart::id);
  return found == parts.end() ? nullptr : &*found;
}

std::vector<const TamerLookPart*> TamerLookBook::partsOf(std::string_view slot) const {
  std::vector<const TamerLookPart*> found;
  for (const TamerLookPart& part : parts) {
    if (part.slot == slot) {
      found.push_back(&part);
    }
  }
  return found;
}

core::Result<TamerLookBook> parseTamerLooks(std::string_view yaml) {
  auto tree = assets::parseTableDocument(yaml, Context);
  if (!tree) {
    return std::unexpected{tree.error()};
  }
  return readBook(*tree);
}

core::Result<std::optional<TamerLookBook>> loadTamerLooks(const assets::VirtualFileSystem& files) {
  auto id = assets::AssetId::parse(TamerLooksId);
  if (!id) {
    return std::unexpected{id.error()};
  }
  if (files.resolve(*id) == nullptr) {
    return std::optional<TamerLookBook>{};
  }
  auto tree = assets::readTableDocument(files, *id, Context, LookComposition);
  if (!tree) {
    return std::unexpected{tree.error()};
  }
  auto book = readBook(*tree);
  if (!book) {
    return std::unexpected{book.error()};
  }
  return std::optional{std::move(*book)};
}

std::vector<const TamerLookPart*> wornParts(const TamerLookBook& book,
                                            const session::TamerLook& look) {
  std::vector<const TamerLookPart*> worn;
  for (const std::string_view slot : TamerLookSlots) {
    const auto chosen = look.find(slot);
    const TamerLookPart* part = chosen != look.end() ? book.find(chosen->second) : nullptr;
    if (part != nullptr && part->slot == slot) {
      worn.push_back(part);
    }
  }
  return worn;
}

std::optional<std::string> lookModel(std::span<const TamerLookPart* const> parts) {
  std::optional<std::string> model;
  for (const TamerLookPart* part : parts) {
    if (part->model) {
      model = part->model;
    }
  }
  return model;
}

core::Result<void> dressModel(assets::ModelData& model, std::span<const TamerLookPart* const> parts,
                              const LookModelLoader& load) {
  std::vector<assets::ModelData> added;
  for (const TamerLookPart* part : parts) {
    if (!part->add) {
      continue;
    }
    auto loaded = load(*part->add);
    if (!loaded) {
      return core::fail(std::format("look part {}: {}", part->id, loaded.error().message));
    }
    if (!sameSkeleton(model, *loaded)) {
      return core::fail(std::format("look part {}: {} is not rigged to the tamer's skeleton",
                                    part->id, *part->add));
    }
    added.push_back(std::move(*loaded));
  }
  for (assets::ModelData& part : added) {
    addPrimitives(model, std::move(part));
  }
  std::vector<std::uint32_t> hidden;
  for (const TamerLookPart* part : parts) {
    for (std::uint32_t material = 0; material < model.materials.size(); ++material) {
      if (std::ranges::find(part->hide, model.materials[material].name) != part->hide.end()) {
        hidden.push_back(material);
      }
    }
  }
  std::erase_if(model.primitives, [&](const assets::ModelPrimitive& primitive) {
    return std::ranges::find(hidden, primitive.material) != hidden.end();
  });
  for (const TamerLookPart* part : parts) {
    for (const TamerRecolor& recolor : part->recolor) {
      applyRecolor(model, recolor);
    }
  }
  return {};
}

} // namespace dwe::app
