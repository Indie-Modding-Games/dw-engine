#include <CoreYaml.hpp>
#include <ItemEffectTable.hpp>
#include <YamlReader.hpp>

#include <algorithm>
#include <array>
#include <format>
#include <utility>

namespace dwe::assets {

namespace {

using core::YamlNode;

constexpr std::string_view ItemEffectsId = "data/item_effects";
constexpr std::string_view ItemEffectContext = "item effect table";
// The index of a row a pack added for an item of its own.
constexpr std::int32_t NoOriginalIndex = -1;

struct HandlerName {
  std::string_view name;
  ItemHandler handler;
};

// The names data/item_effects gives the handlers
// (packages/extractor/formats/src/exe/ExeItemEffects.hpp: ItemHandlerNames).
constexpr std::array<HandlerName, 10> HandlerNames{{
    {.name = "none", .handler = ItemHandler::None},
    {.name = "hp_healing", .handler = ItemHandler::HpHealing},
    {.name = "mp_healing", .handler = ItemHandler::MpHealing},
    {.name = "double_floppy", .handler = ItemHandler::DoubleFloppy},
    {.name = "status", .handler = ItemHandler::Status},
    {.name = "revive", .handler = ItemHandler::Revive},
    {.name = "battle_disk", .handler = ItemHandler::BattleDisk},
    {.name = "chip", .handler = ItemHandler::Chip},
    {.name = "food", .handler = ItemHandler::Food},
    {.name = "evolution", .handler = ItemHandler::Evolution},
}};

ItemHandler readHandler(YamlReader& reader, const YamlNode& node) {
  const std::string name = reader.text(node);
  const auto found = std::ranges::find(HandlerNames, name, &HandlerName::name);
  if (found == HandlerNames.end()) {
    if (reader.ok()) {
      reader.fail(node, std::format("unknown item handler '{}'", name));
    }
    return ItemHandler::None;
  }
  return found->handler;
}

struct FoodField {
  std::string_view key;
  std::int32_t FoodValues::* value;
};

// The keys of data/item_effects' food values, in the order they are read.
constexpr std::array<FoodField, 18> FoodFields{{
    {.key = "energy", .value = &FoodValues::energy},
    {.key = "tiredness_relief", .value = &FoodValues::tirednessRelief},
    {.key = "happiness", .value = &FoodValues::happiness},
    {.key = "discipline", .value = &FoodValues::discipline},
    {.key = "weight", .value = &FoodValues::weight},
    {.key = "lifetime", .value = &FoodValues::lifetime},
    {.key = "max_hp", .value = &FoodValues::maxHp},
    {.key = "max_mp", .value = &FoodValues::maxMp},
    {.key = "hp", .value = &FoodValues::hp},
    {.key = "mp", .value = &FoodValues::mp},
    {.key = "offense", .value = &FoodValues::offense},
    {.key = "defense", .value = &FoodValues::defense},
    {.key = "speed", .value = &FoodValues::speed},
    {.key = "brain", .value = &FoodValues::brain},
    {.key = "training_boost_flag", .value = &FoodValues::trainingBoostFlag},
    {.key = "training_boost_value", .value = &FoodValues::trainingBoostValue},
    {.key = "training_boost_hours", .value = &FoodValues::trainingBoostHours},
    {.key = "sickness_chance", .value = &FoodValues::sicknessChance},
}};

FoodValues readFood(YamlReader& reader, const YamlNode& node) {
  if (!reader.expectKeys(node, "food values",
                         {"energy", "tiredness_relief", "happiness", "discipline", "weight",
                          "lifetime", "max_hp", "max_mp", "hp", "mp", "offense", "defense", "speed",
                          "brain", "training_boost_flag", "training_boost_value",
                          "training_boost_hours", "sickness_chance"})) {
    return {};
  }
  const auto integer = integerFields(reader, node);
  FoodValues food;
  for (const FoodField& field : FoodFields) {
    food.*field.value = integer(field.key);
  }
  return food;
}

ChipValues readChip(YamlReader& reader, const YamlNode& node) {
  if (!reader.expectKeys(
          node, "chip values",
          {"max_hp", "max_mp", "offense", "defense", "speed", "brain", "lifetime"})) {
    return {};
  }
  const auto integer = integerFields(reader, node);
  return {.maxHp = integer("max_hp"),
          .maxMp = integer("max_mp"),
          .offense = integer("offense"),
          .defense = integer("defense"),
          .speed = integer("speed"),
          .brain = integer("brain"),
          .lifetime = integer("lifetime")};
}

ItemEffectEntry readEffect(YamlReader& reader, const YamlNode& node) {
  if (!reader.expectKeys(node, "an item effect",
                         {"item", "handler", "healing", "evolves_to", "values"}, {"index"})) {
    return {};
  }
  ItemEffectEntry entry{
      .item = reader.text(reader.field(node, "item")),
      .index = reader.optionalInteger<std::int32_t>(node, "index").value_or(NoOriginalIndex),
      .handler = readHandler(reader, reader.field(node, "handler")),
      .healing = reader.optionalInteger<std::int32_t>(reader.field(node, "healing")),
      .evolvesTo = reader.optionalText(reader.field(node, "evolves_to")),
      .food = std::nullopt,
      .chip = std::nullopt};
  const YamlNode& values = reader.field(node, "values");
  if (YamlReader::isNull(values)) {
    return entry;
  }
  if (entry.handler == ItemHandler::Food) {
    entry.food = readFood(reader, values);
  } else if (entry.handler == ItemHandler::Chip) {
    entry.chip = readChip(reader, values);
  } else if (reader.ok()) {
    reader.fail(values, "only food and chips have values");
  }
  return entry;
}

} // namespace

const ItemEffectEntry* ItemEffectTable::find(std::string_view item) const {
  const auto found = std::ranges::find(effects, item, &ItemEffectEntry::item);
  return found == effects.end() ? nullptr : &*found;
}

core::Result<ItemEffectTable> parseItemEffectTable(std::string_view yaml) {
  auto document =
      readYamlDocument(yaml, ItemEffectContext, "the item effect table", {"item_effects"});
  if (!document) {
    return std::unexpected{document.error()};
  }
  auto& [root, reader] = *document;
  ItemEffectTable table;
  const std::span<const YamlNode> effects =
      reader.sequence(reader.field(root, "item_effects"), "item_effects");
  for (const YamlNode& effect : effects) {
    table.effects.push_back(readEffect(reader, effect));
  }
  for (std::size_t i = 0; reader.ok() && i < table.effects.size(); ++i) {
    for (std::size_t j = 0; j < i && table.effects[i].index != NoOriginalIndex; ++j) {
      if (table.effects[i].index == table.effects[j].index) {
        reader.fail(effects[i], std::format("item {} is listed twice", table.effects[i].index));
        break;
      }
    }
  }
  return reader.finish(std::move(table), ItemEffectContext);
}

core::Result<ItemEffectTable> loadItemEffectTable(const VirtualFileSystem& vfs) {
  auto id = AssetId::parse(ItemEffectsId);
  if (!id) {
    return std::unexpected{id.error()};
  }
  return loadItemEffectTable(vfs, *id);
}

core::Result<ItemEffectTable> loadItemEffectTable(const VirtualFileSystem& vfs, const AssetId& id) {
  auto text = readComposedTable(vfs, id, ItemEffectComposition);
  if (!text) {
    return std::unexpected{text.error()};
  }
  return parseItemEffectTable(*text);
}

} // namespace dwe::assets
