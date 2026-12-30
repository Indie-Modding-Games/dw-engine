#include <AssetsMessages.hpp>
#include <ContentId.hpp>
#include <CoreYaml.hpp>
#include <DigimonTable.hpp>
#include <VirtualFileSystem.hpp>
#include <YamlReader.hpp>

#include <algorithm>
#include <array>
#include <format>
#include <functional>
#include <optional>
#include <span>
#include <string>
#include <type_traits>
#include <utility>

namespace dwe::assets {

namespace {

using core::YamlNode;

constexpr std::string_view DigimonTableKey = "digimon";
constexpr std::string_view DigimonIdKey = "id";
constexpr std::string_view DigimonNameKey = "name";
constexpr std::string_view FileNameKey = "file_name";
constexpr std::string_view BoneCountKey = "bone_count";
constexpr std::string_view RadiusKey = "radius";
constexpr std::string_view DigimonHeightKey = "height";
constexpr std::string_view TypeKey = "type";
constexpr std::string_view LevelKey = "level";
constexpr std::string_view SpecialKey = "special";
constexpr std::string_view DropItemKey = "drop_item";
constexpr std::string_view DropChanceKey = "drop_chance";
constexpr std::string_view MovesKey = "moves";
constexpr std::string_view ConditionFxKey = "condition_fx";
constexpr std::string_view EffectsKey = "effects";
constexpr std::string_view NodeKey = "node";
constexpr std::string_view OffsetKey = "offset";
constexpr std::size_t OffsetAxes = 3;

// The items of a sequence of exactly Count values, each read with read(item); missing ones stay
// empty.
template <std::size_t Count, typename Read>
auto readOptionals(YamlReader& reader, const YamlNode& node, std::string_view what, Read read) {
  std::array<std::invoke_result_t<Read, const YamlNode&>, Count> values{};
  const std::span<const YamlNode> items = reader.sequence(node, what, Count);
  for (std::size_t i = 0; i < items.size(); ++i) {
    values.at(i) = read(items[i]);
  }
  return values;
}

std::optional<ConditionFxPoint> readConditionFx(YamlReader& reader, const YamlNode& row) {
  const YamlNode* node = row.find(ConditionFxKey);
  if (node == nullptr || !reader.expectKeys(*node, ConditionFxKey, {NodeKey, OffsetKey})) {
    return std::nullopt;
  }
  ConditionFxPoint point{.node = reader.integer<std::uint32_t>(reader.field(*node, NodeKey))};
  const std::span<const YamlNode> axes =
      reader.sequence(reader.field(*node, OffsetKey), OffsetKey, OffsetAxes);
  for (std::size_t axis = 0; axis < axes.size(); ++axis) {
    point.offset.at(axis) = reader.integer<std::int32_t>(axes[axis]);
  }
  return point;
}

DigimonRow readDigimonRow(YamlReader& reader, const YamlNode& node) {
  if (!reader.expectKeys(node, messages::DigimonRowText,
                         {DigimonIdKey, EntryIndexKey, DigimonNameKey, FileNameKey, BoneCountKey,
                          RadiusKey, DigimonHeightKey, TypeKey, LevelKey, SpecialKey, DropItemKey,
                          DropChanceKey, MovesKey},
                         {ConditionFxKey, EffectsKey})) {
    return {};
  }
  const auto integer = integerFields(reader, node);
  const YamlNode* effects = node.find(EffectsKey);
  return {.id = reader.text(reader.field(node, DigimonIdKey)),
          .index = integer(EntryIndexKey),
          .name = reader.text(reader.field(node, DigimonNameKey)),
          .fileName = reader.text(reader.field(node, FileNameKey)),
          .boneCount = integer(BoneCountKey),
          .radius = integer(RadiusKey),
          .height = integer(DigimonHeightKey),
          .type = integer(TypeKey),
          .level = integer(LevelKey),
          .special = readOptionals<3>(
              reader, reader.field(node, SpecialKey), messages::SpecialsText,
              [&](const YamlNode& item) { return reader.optionalInteger<std::int32_t>(item); }),
          .dropItem = reader.optionalText(reader.field(node, DropItemKey)),
          .dropChance = integer(DropChanceKey),
          .moves =
              readOptionals<16>(reader, reader.field(node, MovesKey), messages::MovesText,
                                [&](const YamlNode& item) { return reader.optionalText(item); }),
          .conditionFx = readConditionFx(reader, node),
          .effects = effects != nullptr ? readSpeciesEffects(reader, *effects) : SpeciesEffects{}};
}

} // namespace

const DigimonRow* DigimonTable::find(std::string_view id) const {
  const auto found = std::ranges::find(digimon, id, &DigimonRow::id);
  return found == digimon.end() ? nullptr : &*found;
}

bool addedSpecies(const DigimonRow& species) {
  return species.id.contains(':');
}

bool listsMoves(const DigimonRow& species) {
  return std::ranges::any_of(
      species.moves, [](const std::optional<std::string>& move) { return move.has_value(); });
}

bool listsFillerMoves(const DigimonRow& species) {
  const std::optional<std::string>& first = species.moves.front();
  return first.has_value() &&
         std::ranges::all_of(species.moves,
                             [&](const std::optional<std::string>& move) { return move == first; });
}

const DigimonRow* standInRow(const DigimonTable& table, const DigimonRow& species,
                             const std::function<bool(const DigimonRow&)>& hasRows) {
  if (hasRows(species)) {
    return &species;
  }
  const std::int32_t level = std::min(species.level, UltimateLevel);
  const std::array<std::function<bool(const DigimonRow&)>, 4> choices{
      [&](const DigimonRow& row) { return !species.name.empty() && row.name == species.name; },
      [&](const DigimonRow& row) { return row.level == level && row.type == species.type; },
      [&](const DigimonRow& row) { return row.level == level; },
      [](const DigimonRow& row) { return row.level == RookieLevel; }};
  for (const auto& choice : choices) {
    const auto found = std::ranges::find_if(
        table.digimon, [&](const DigimonRow& row) { return choice(row) && hasRows(row); });
    if (found != table.digimon.end()) {
      return &*found;
    }
  }
  return nullptr;
}

core::Result<DigimonTable> parseDigimonTable(std::string_view yaml) {
  auto root = core::parseYaml(yaml);
  if (!root) {
    return std::unexpected{root.error()};
  }
  YamlReader reader;
  DigimonTable table;
  if (reader.expectKeys(*root, messages::DigimonTableText, {DigimonTableKey})) {
    for (const YamlNode& row :
         reader.sequence(reader.field(*root, DigimonTableKey), DigimonTableKey)) {
      table.digimon.push_back(readDigimonRow(reader, row));
    }
  }
  return reader.finish(std::move(table), messages::DigimonTableText);
}

std::string speciesContractId(std::string_view species) {
  return std::format("{}/{}/{}", SpeciesFolder, contentAssetPath(species), SpeciesContractLeaf);
}

core::Result<void> requireNewSpeciesContracts(const VirtualFileSystem& vfs,
                                              const DigimonTable& table) {
  for (const DigimonRow& row : table.digimon) {
    const auto species = ContentId::parse(row.id);
    if (!species || !species->isNamespaced()) {
      continue;
    }
    const std::string contract = speciesContractId(row.id);
    const auto id = AssetId::parse(contract);
    if (!id || vfs.resolve(*id) == nullptr) {
      return core::fail(
          messages::formatMessage(messages::NewSpeciesWithoutContract, row.id, contract));
    }
  }
  return {};
}

core::Result<DigimonTable> loadDigimonTable(const VirtualFileSystem& vfs, const AssetId& id) {
  auto text = readComposedTable(vfs, id, DigimonComposition);
  if (!text) {
    return std::unexpected{text.error()};
  }
  auto table = parseDigimonTable(*text);
  if (!table) {
    return table;
  }
  if (auto contracts = requireNewSpeciesContracts(vfs, *table); !contracts) {
    return std::unexpected{contracts.error()};
  }
  return table;
}

} // namespace dwe::assets
