#include <CoreLog.hpp>
#include <Inventory.hpp>
#include <InventoryAdapter.hpp>
#include <ItemKeeper.hpp>
#include <ItemTable.hpp>
#include <PlayerToolsAdapter.hpp>
#include <StoryAdapter.hpp>
#include <StoryRunner.hpp>
#include <WeatherCrops.hpp>

#include <algorithm>
#include <array>
#include <cstdint>
#include <limits>
#include <string>
#include <utility>
#include <variant>

#include "story_game_context.hpp"
#include "story_game_messages.hpp"

// The story's orders and reads of the bag and the money (script_interp.c: scriptInstruction28to3F,
// scriptInstruction10to27; script_value.c: scriptCompareItem, scriptCompareMoney).
namespace dwe::session {

namespace {

namespace msg = story_game_messages;

using game::inventory::Inventory;
using script::ApiValue;

// remove_item leaves the bag alone for this item number (item.c: removeItem).
constexpr std::int64_t BagNoItem = 255;

core::Result<Inventory*> bagOf(const StoryGameContext& context) {
  if (context.desc.inventory == nullptr) {
    return core::fail(std::string{msg::NoBag});
  }
  return &context.desc.inventory->inventory();
}

// The item of an operand: the original's number, or an item's id.
core::Result<assets::ItemHandle> itemOf(const StoryGameContext& context, const StoryItem& item) {
  const assets::ItemTable& items = context.desc.inventory->items();
  const assets::ItemEntry* entry = findStoryItem(items, item);
  if (entry == nullptr) {
    return core::fail(msg::formatMessage(
        std::holds_alternative<std::string>(item) ? msg::NoSuchItemId : msg::NoSuchItem,
        storyItemName(item)));
  }
  return items.handleOf(*entry);
}

// The bag and the item of an operand.
struct BagItem {
  Inventory* bag = nullptr;
  assets::ItemHandle item;
};

core::Result<BagItem> bagItemOf(const StoryGameContext& context, const StoryItem& item) {
  auto bag = bagOf(context);
  if (!bag) {
    return std::unexpected{bag.error()};
  }
  const auto handle = itemOf(context, item);
  if (!handle) {
    return std::unexpected{handle.error()};
  }
  return BagItem{.bag = *bag, .item = *handle};
}

// The player's tools when one of them stands for the item, and the item's id.
struct ToolItem {
  PlayerToolsAdapter* tools = nullptr;
  std::string id;

  [[nodiscard]] std::int64_t held() const {
    return tools != nullptr && tools->holdsItem(id) ? 1 : 0;
  }
};

ToolItem toolItemOf(const StoryGameContext& context, const StoryItem& item) {
  PlayerToolsAdapter* tools = context.desc.tools;
  const assets::ItemEntry* entry =
      tools != nullptr ? findStoryItem(context.desc.inventory->items(), item) : nullptr;
  if (entry == nullptr || game::inventory::toolForItem(tools->rules(), entry->id) == nullptr) {
    return {};
  }
  return {.tools = tools, .id = entry->id};
}

std::int32_t amountOf(std::int64_t amount) {
  return static_cast<std::int32_t>(std::clamp<std::int64_t>(
      amount, std::numeric_limits<std::int32_t>::min(), std::numeric_limits<std::int32_t>::max()));
}

// A farm script's harvest after the weather (WeatherCrops.hpp).
std::int64_t harvested(const StoryGameContext& context, const StoryItem& item,
                       std::int64_t amount) {
  const game::story::StoryRunner* runner = context.desc.story->runner();
  if (context.desc.weather == nullptr || runner == nullptr || runner->sections().empty()) {
    return amount;
  }
  const assets::ItemEntry* entry = findStoryItem(context.desc.inventory->items(), item);
  return entry == nullptr ? amount
                          : harvestUnderWeather(*context.desc.weather, context.game(),
                                                runner->sections().top().script, entry->id, amount);
}

core::Result<ApiValue> giveItem(const StoryGameContext& context, const StoryItem& item,
                                std::int64_t given) {
  const auto held = bagItemOf(context, item);
  if (!held) {
    return std::unexpected{held.error()};
  }
  if (const ToolItem tool = toolItemOf(context, item); tool.tools != nullptr && given > 0) {
    tool.tools->giveItem(tool.id);
    return done(context.setTrigger(0, false));
  }
  const std::int64_t amount = harvested(context, item, given);
  const game::inventory::AddResult added = held->bag->add(held->item, amountOf(amount));
  // script_interp.c:1108: trigger 0 says the bag did not take them.
  core::logDebug(
      "[port:story] give_item (script_interp.c:1106): item {} x{}: added {}, refused {}; "
      "trigger 0 {}",
      storyItemName(item), amount, added.added, added.refused, added.taken() ? "cleared" : "set");
  return done(context.setTrigger(0, !added.taken()));
}

core::Result<ApiValue> removeItem(const StoryGameContext& context, const StoryItem& item,
                                  std::int64_t amount) {
  auto bag = bagOf(context);
  if (!bag) {
    return std::unexpected{bag.error()};
  }
  if (item == StoryItem{BagNoItem}) {
    core::logDebug("[port:story] remove_item (script_interp.c:1115): item 255, nothing");
    return ApiValue{};
  }
  const auto handle = itemOf(context, item);
  if (!handle) {
    return std::unexpected{handle.error()};
  }
  core::logDebug("[port:story] remove_item (script_interp.c:1115, item.c:2616): item {} x{} from "
                 "every stack, held {}",
                 storyItemName(item), amount, (*bag)->countOf(*handle));
  (*bag)->remove(*handle, amountOf(amount));
  if (const ToolItem tool = toolItemOf(context, item); tool.held() > 0) {
    tool.tools->removeItem(tool.id);
  }
  return ApiValue{};
}

core::Result<ApiValue> setInventorySize(const StoryGameContext& context, std::int64_t size) {
  auto bag = bagOf(context);
  if (!bag) {
    return std::unexpected{bag.error()};
  }
  core::logDebug("[port:story] set_inventory_size (script_interp.c:816, item.c:2388): {} slots",
                 size);
  if (auto set = (*bag)->setSlotCount(amountOf(size)); !set) {
    core::logWarning("{}", msg::formatMessage(msg::SlotCountRefused, size, set.error().message));
  }
  return ApiValue{};
}

core::Result<ApiValue> changeMoney(const StoryGameContext& context, std::int64_t amount,
                                   bool adds) {
  auto bag = bagOf(context);
  if (!bag) {
    return std::unexpected{bag.error()};
  }
  const std::int32_t before = (*bag)->money();
  // script_interp.c:1118-1131: the money stops at its limit and at 0.
  if (adds) {
    (*bag)->addMoney(amountOf(amount));
  } else {
    (*bag)->spendMoney(amountOf(amount));
  }
  core::logDebug("[port:story] {} (script_interp.c:{}): {} -> {}",
                 adds ? "add_money" : "reduce_money", adds ? 1118 : 1125, before, (*bag)->money());
  return ApiValue{};
}

core::Result<ApiValue> itemCount(const StoryGameContext& context, const StoryItem& item) {
  const auto held = bagItemOf(context, item);
  if (!held) {
    return std::unexpected{held.error()};
  }
  // script_value.c: scriptCompareItem reads the first stack (item.c: getItemCount).
  return ApiValue{held->bag->countOf(held->item) + toolItemOf(context, item).held()};
}

// The bag's count and what the item keeper holds of the item.
core::Result<ApiValue> itemsWithKeeper(const StoryGameContext& context, const StoryItem& item) {
  const auto held = bagItemOf(context, item);
  if (!held) {
    return std::unexpected{held.error()};
  }
  const std::int64_t inBag = held->bag->countOf(held->item) + toolItemOf(context, item).held();
  if (context.desc.itemKeeper == nullptr) {
    return ApiValue{inBag};
  }
  return ApiValue{inBag + context.desc.itemKeeper->store().keptCount(held->item)};
}

core::Result<ApiValue> money(const StoryGameContext& context) {
  auto bag = bagOf(context);
  if (!bag) {
    return std::unexpected{bag.error()};
  }
  return ApiValue{std::int64_t{(*bag)->money()}};
}

} // namespace

core::Result<void> publishBagOrders(script::ApiRegistry& api, StoryGameContext& context) {
  namespace names = story_game_api;
  const StoryGameContext* game = &context;
  using Operands0 = std::array<std::int64_t, 0>;
  using Operands1 = std::array<std::int64_t, 1>;
  return publishOrders(
      api,
      {{names::GiveItem, itemOrder<1>([game](const StoryItem& item, const Operands1& amount) {
          return giveItem(*game, item, amount[0]);
        })},
       {names::RemoveItem, itemOrder<1>([game](const StoryItem& item, const Operands1& amount) {
          return removeItem(*game, item, amount[0]);
        })},
       {names::SetInventorySize, integerOrder<1>([game](const Operands1& operands) {
          return setInventorySize(*game, operands[0]);
        })},
       {names::AddMoney, integerOrder<1>([game](const Operands1& operands) {
          return changeMoney(*game, operands[0], true);
        })},
       {names::ReduceMoney, integerOrder<1>([game](const Operands1& operands) {
          return changeMoney(*game, operands[0], false);
        })},
       {names::Items, itemOrder<0>([game](const StoryItem& item, const Operands0& /*none*/) {
          return itemCount(*game, item);
        })},
       {names::ItemsWithKeeper,
        itemOrder<0>([game](const StoryItem& item, const Operands0& /*none*/) {
          return itemsWithKeeper(*game, item);
        })},
       {names::Money,
        integerOrder<0>([game](const Operands0& /*none*/) { return money(*game); })}});
}

} // namespace dwe::session
