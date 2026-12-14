#pragma once

#include <Inventory.hpp>
#include <ItemEffect.hpp>
#include <ItemEffects.hpp>
#include <ItemTable.hpp>
#include <NameKeys.hpp>
#include <ScreenSettings.hpp>

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace dwe::screens {

// The settings of the item bag page (ui/partner_menu/document), which refreshes on
// BagRevisionSetting.
inline constexpr std::string_view BagRevisionSetting = "bag.revision";
inline constexpr std::string_view BagSlotList = "bag.slot";
inline constexpr std::string_view BagMoneySetting = "bag.money";
// What the last command on the bag did, as a text key (partner_menu.bag_result.*); empty before
// any.
inline constexpr std::string_view BagResultSetting = "bag.result";

// An item's icon as a document draws it (utils2.c: renderItemSprite, setItemTexture): the items'
// image with the item's palette, as an `img` names it, and the icon's rectangle in it, "x y width
// height". Every screen that lists items (the bag, the battle's bag, a shop) draws it with these.
struct ItemIconView {
  std::string image;
  std::string rect;

  friend bool operator==(const ItemIconView&, const ItemIconView&) = default;
};

// The icon of an item (ItemEntry::icon), or nothing for one without an icon: one a pack adds with
// no `icon` naming an original item's.
[[nodiscard]] std::optional<ItemIconView> itemIconOf(const assets::ItemEntry& entry);

// A slot of the bag as the item list shows it (inventory.c: renderInventoryTop,
// renderInventoryBottom).
struct BagSlotView {
  bool empty = true;
  // The item's id in data/items; empty for an empty slot.
  std::string item;
  std::string nameKey;
  std::string descriptionKey;
  std::string descriptionSpeciesKey; // NameKeys::itemDescriptionSpecies: the {species} it names
  std::int32_t count = 0;
  // Drawn in the other colour: an item that is never used from the bag (item_color 255).
  bool dimmed = false;
  // Whether its item_color lets it be used where the bag is open (inventory.c: selectOptionMenu).
  bool usable = false;
  // Context and rules decide whether the whole stack can be discarded.
  bool discardable = false;
  // The original skin uses item_color to distinguish field, battle and shared items.
  std::int32_t itemColor = 255;
  // The item's icon (itemIconOf); both empty for an empty slot or an item without an icon.
  std::string icon;
  std::string iconRect;
  // The partner's favourite food (RAISE_DATA.favoriteFood): the bag marks it with the
  // favorite_food option.
  bool favorite = false;
  // The kinds of care the item answers (careKindsOf), for the bag's filters; empty without the
  // effects.
  std::string care;

  friend bool operator==(const BagSlotView&, const BagSlotView&) = default;
};

// The bag's usable slots, in menu order, and the money.
struct BagView {
  std::vector<BagSlotView> slots;
  std::int32_t money = 0;
};

// `context` is where the bag is open: the field's menu or the battle; `favoriteFood` is the id of
// the partner's favourite food, if it has one; `effects` say what each item answers (care).
[[nodiscard]] BagView
bagViewOf(const game::inventory::Inventory& inventory, const assets::ItemTable& items,
          const NameKeys& names,
          game::inventory::UseContext context = game::inventory::UseContext::Field,
          std::optional<std::string_view> favoriteFood = std::nullopt,
          const game::inventory::ItemEffects* effects = nullptr);

[[nodiscard]] ScreenSettings settingsOf(const BagView& view);

} // namespace dwe::screens
