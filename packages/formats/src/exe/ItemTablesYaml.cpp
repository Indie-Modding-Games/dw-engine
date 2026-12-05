#include <algorithm>
#include <format>
#include <iterator>
#include <optional>
#include <set>
#include <string>
#include <utility>

#include "exe/TableReferences.hpp"
#include "messages.hpp"

namespace dwe::formats::exe {

using core::YamlNode;

namespace {

using yaml::null;
using yaml::number;
using yaml::numbers;
using yaml::quoted;

constexpr std::string_view ItemKey = "item";
constexpr std::string_view IndexKey = "index";
constexpr std::string_view HandlerKey = "handler";
constexpr std::string_view HealingKey = "healing";
constexpr std::string_view EvolvesToKey = "evolves_to";
constexpr std::string_view ValuesKey = "values";

// The locals of a food or chip case by name, or null for other handlers and cases that do more
// than set them.
YamlNode switchValues(const ItemEffectCode& effect) {
  const std::span<const std::string_view> names =
      effect.handler == ItemHandler::Food ? std::span<const std::string_view>{FoodValueNames}
                                          : std::span<const std::string_view>{ChipValueNames};
  if (effect.values.empty() || effect.values.size() != names.size()) {
    return null();
  }
  YamlNode values = YamlNode::mapping();
  for (std::size_t i = 0; i < names.size(); ++i) {
    values.set(std::string{names[i]}, number(effect.values[i]));
  }
  return values;
}
} // namespace

YamlNode itemsDocument(const ExecutableTables& tables, TableReferences& refs) {
  YamlNode list = YamlNode::sequence();
  for (std::size_t i = 0; i < tables.itemPara.size(); ++i) {
    const Item& item = tables.itemPara[i];
    YamlNode node = YamlNode::mapping();
    node.set("id", quoted(refs.ids().items[i]));
    node.set("index", number(i));
    node.set("name", refs.text(item.name, std::format("ITEM_PARA[{}]", i)));
    node.set("description",
             i < tables.itemDescriptions.size()
                 ? refs.text(tables.itemDescriptions[i], std::format("ITEM_DESCS[{}]", i))
                 : null());
    node.set("value", number(item.value));
    node.set("merit_value", number(item.meritValue));
    node.set("sorting_value", number(item.sortingValue));
    node.set("item_color", number(item.itemColor));
    node.set("droppable", number(item.droppable));
    node.set("unknown_1e", number(item.unknown1E));
    if (i < tables.itemCluts.size()) {
      node.set("icon_palette", number(tables.itemCluts[i]));
    }
    list.append(std::move(node));
  }
  YamlNode root = YamlNode::mapping();
  root.set("items", std::move(list));
  return root;
}

// What using each item does, as far as the executable says it (exe/item_effects.hpp).
YamlNode itemEffectsDocument(const ExecutableTables& tables, TableReferences& refs) {
  YamlNode list = YamlNode::sequence();
  for (std::size_t i = 0; i < tables.itemEffects.size() && i < refs.ids().items.size(); ++i) {
    const ItemEffectCode& effect = tables.itemEffects[i];
    YamlNode node = YamlNode::mapping();
    node.set(std::string{ItemKey}, quoted(refs.ids().items[i]));
    node.set(std::string{IndexKey}, number(i));
    node.set(std::string{HandlerKey},
             quoted(std::string{ItemHandlerNames[static_cast<std::size_t>(effect.handler)]}));
    node.set(std::string{HealingKey}, effect.healing ? number(*effect.healing) : null());
    node.set(std::string{EvolvesToKey},
             effect.evolutionTarget ? refs.digimonRef(*effect.evolutionTarget, ItemEffectsKey)
                                    : null());
    node.set(std::string{ValuesKey}, switchValues(effect));
    if (!effect.skipped.empty()) {
      refs.note(messages::formatMessage(messages::ItemSwitchSkipped, i, refs.ids().items[i],
                                        effect.skipped));
    }
    list.append(std::move(node));
  }
  YamlNode root = YamlNode::mapping();
  root.set(std::string{ItemEffectsKey}, std::move(list));
  return root;
}
YamlNode cardsDocument(const ExecutableTables& tables, TableReferences& refs) {
  YamlNode list = YamlNode::sequence();
  for (std::size_t i = 0; i < tables.cardData.size(); ++i) {
    const CardData& card = tables.cardData[i];
    YamlNode node = YamlNode::mapping();
    node.set("index", number(i));
    node.set("digimon", refs.digimonRef(card.digimonId, std::format("CARD_DATA[{}]", i)));
    node.set("sprite_id", number(card.spriteId));
    node.set("merit_value", number(card.meritValue));
    // The card list's icon (game_menu.c: renderCardsView): its palette of ETCDAT/SBOY.TIM.
    if (i < tables.cardIconPalettes.size()) {
      node.set("icon_palette", number(tables.cardIconPalettes[i]));
    }
    list.append(std::move(node));
  }
  YamlNode root = YamlNode::mapping();
  root.set("prices", numbers(tables.cardPrices));
  root.set("cards", std::move(list));
  return root;
}
YamlNode shopsDocument(const ExecutableTables& tables, TableReferences& refs) {
  YamlNode maps = YamlNode::sequence();
  for (std::size_t i = 0; i < tables.shopMaps.size(); ++i) {
    maps.append(refs.reference<std::int16_t>(refs.ids().maps, tables.shopMaps[i], std::nullopt,
                                             std::format("SHOP_MAPS[{}]", i)));
  }
  YamlNode keepers = YamlNode::sequence();
  for (std::size_t i = 0; i < tables.shopkeepDigimonTypes.size(); ++i) {
    const std::uint8_t type = tables.shopkeepDigimonTypes[i];
    if (type == NoneU8) {
      break;
    }
    keepers.append(refs.reference<std::uint8_t>(refs.ids().digimon, type, std::nullopt,
                                                std::format("SHOPKEEP_DIGIMON_TYPES[{}]", i)));
  }
  YamlNode root = YamlNode::mapping();
  root.set("shop_maps", std::move(maps));
  root.set("shopkeeper_digimon", std::move(keepers));
  return root;
}

} // namespace dwe::formats::exe
