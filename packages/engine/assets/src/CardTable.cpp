#include <AssetsReadById.hpp>
#include <CardTable.hpp>
#include <CoreYaml.hpp>
#include <VirtualFileSystem.hpp>
#include <YamlReader.hpp>

#include <algorithm>
#include <format>
#include <utility>

namespace dwe::assets {

namespace {

using core::YamlNode;

constexpr std::string_view CardsId = "data/cards";
constexpr std::string_view CardContext = "card table";
constexpr std::string_view PricesKey = "prices";
constexpr std::string_view CardsKey = "cards";
constexpr std::string_view CardIndexKey = "index";
constexpr std::string_view CardDigimonKey = "digimon";
constexpr std::string_view RarityKey = "sprite_id";
constexpr std::string_view MeritKey = "merit_value";
constexpr std::string_view IconPaletteKey = "icon_palette";
constexpr std::string_view CardNameKey = "name";
constexpr std::string_view IconKey = "icon";

std::string optionalText(YamlReader& reader, const YamlNode& node, std::string_view key) {
  const YamlNode* value = node.find(key);
  return value != nullptr ? reader.text(*value) : std::string{};
}

CardEntry readCard(YamlReader& reader, const YamlNode& node) {
  if (!reader.expectKeys(node, "a card", {CardIndexKey, CardDigimonKey, RarityKey, MeritKey},
                         {IconPaletteKey, CardNameKey, IconKey})) {
    return {};
  }
  const YamlNode& digimon = reader.field(node, CardDigimonKey);
  return {.index = reader.integer<std::int32_t>(reader.field(node, CardIndexKey)),
          .digimon = YamlReader::isNull(digimon) ? std::string{} : reader.text(digimon),
          .rarity = reader.integer<std::int32_t>(reader.field(node, RarityKey)),
          .meritValue = reader.integer<std::int32_t>(reader.field(node, MeritKey)),
          .iconPalette = reader.optionalInteger<std::int32_t>(node, IconPaletteKey),
          .name = optionalText(reader, node, CardNameKey),
          .icon = optionalText(reader, node, IconKey)};
}

} // namespace

const CardEntry* CardTable::find(std::int32_t index) const {
  const auto found = std::ranges::find(cards, index, &CardEntry::index);
  return found == cards.end() ? nullptr : &*found;
}

std::optional<std::int32_t> CardTable::priceOf(std::int32_t rarity) const {
  if (rarity < 0 || std::cmp_greater_equal(rarity, prices.size())) {
    return std::nullopt;
  }
  return prices[static_cast<std::size_t>(rarity)];
}

core::Result<CardTable> parseCardTable(std::string_view yaml) {
  auto document = readYamlDocument(yaml, CardContext, "the card table", {PricesKey, CardsKey});
  if (!document) {
    return std::unexpected{document.error()};
  }
  auto& [root, reader] = *document;
  CardTable table;
  for (const YamlNode& price : reader.sequence(reader.field(root, PricesKey), PricesKey)) {
    table.prices.push_back(reader.integer<std::int32_t>(price));
  }
  const std::span<const YamlNode> cards = reader.sequence(reader.field(root, CardsKey), CardsKey);
  for (const YamlNode& card : cards) {
    table.cards.push_back(readCard(reader, card));
  }
  for (std::size_t i = 0; reader.ok() && i < table.cards.size(); ++i) {
    for (std::size_t j = 0; j < i; ++j) {
      if (table.cards[i].index == table.cards[j].index) {
        reader.fail(cards[i], std::format("card {} is listed twice", table.cards[i].index));
        break;
      }
    }
  }
  return reader.finish(std::move(table), CardContext);
}

core::Result<std::optional<CardTable>> loadCardTable(const VirtualFileSystem& vfs) {
  auto id = AssetId::parse(CardsId);
  if (!id) {
    return std::unexpected{id.error()};
  }
  if (vfs.resolve(*id) == nullptr) {
    return std::optional<CardTable>{};
  }
  auto text = readDocumentText(vfs, CardsId);
  if (!text) {
    return std::unexpected{text.error()};
  }
  auto table = parseCardTable(*text);
  if (!table) {
    return std::unexpected{table.error()};
  }
  return std::optional<CardTable>{std::move(*table)};
}

} // namespace dwe::assets
