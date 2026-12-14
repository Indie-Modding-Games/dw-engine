#include <CoreLog.hpp>
#include <FieldItemsAdapter.hpp>
#include <GameSession.hpp>
#include <MapDocument.hpp>
#include <SessionStoryMapEdits.hpp>

#include <array>
#include <cstddef>
#include <cstdint>

#include "story_game_context.hpp"

// The story's orders that lay items and chests on the map the player is on (script_interp.c:
// scriptInstruction64to7E SPAWN_ITEM, SPAWN_CHEST), on the field's items.
namespace dwe::session {

namespace {

using script::ApiValue;

// map_object.c:879 spawnChest closes the cells around its own (map_collision.c:
// setImpassableSquare): `ChestReach` cells to each side of its cell.
constexpr std::int32_t ChestReach = 2;

core::Result<ApiValue> spawnItem(StoryGameContext& context, const StoryItem& item,
                                 std::int64_t column, std::int64_t row, bool daily = false) {
  const auto place = context.game().field().currentPlace();
  if (!place || context.desc.fieldItems == nullptr) {
    core::logDebug("[port:story] spawn_item with no field shown is dropped");
    return ApiValue{};
  }
  const assets::CollisionCell cell{.column = static_cast<std::int32_t>(column),
                                   .row = static_cast<std::int32_t>(row)};
  // item.c:2445: at the height the player stands.
  const bool laid =
      context.desc.fieldItems->spawnItem(place->map, item, cell, place->spawn.position.y, daily);
  core::logDebug("[port:story] spawn_item (script_interp.c:2117, item.c:2437): item {} on ({}, "
                 "{}): {}",
                 storyItemName(item), cell.column, cell.row,
                 laid ? "laid" : "no room or no such item");
  return ApiValue{};
}

core::Result<ApiValue> spawnChest(StoryGameContext& context, const StoryItem& item,
                                  const std::array<std::int64_t, 5>& operands) {
  const auto place = context.game().field().currentPlace();
  if (!place || context.desc.fieldItems == nullptr) {
    core::logDebug("[port:story] spawn_chest with no field shown is dropped");
    return ApiValue{};
  }
  const auto [x, y, z, rotation, trigger] = operands;
  const glm::vec3 position = assets::toWorldPosition(
      {static_cast<std::int32_t>(x), static_cast<std::int32_t>(y), static_cast<std::int32_t>(z)});
  const bool placed = context.desc.fieldItems->spawnChest(place->map, item, position,
                                                          static_cast<std::int32_t>(rotation),
                                                          static_cast<std::int32_t>(trigger));
  core::logDebug("[port:story] spawn_chest (script_interp.c:2122, map_object.c:841): item {} "
                 "trigger {}: {}",
                 storyItemName(item), trigger, placed ? "placed" : "no room or no such item");
  if (placed) {
    const assets::CollisionCell cell = assets::collisionCellAt(position);
    context.mapEdits.emplace_back(StoryBlockedRect{.column = cell.column - ChestReach,
                                                   .row = cell.row - ChestReach,
                                                   .width = 2 * ChestReach,
                                                   .height = 2 * ChestReach});
  }
  return ApiValue{};
}

// The extended dialect's daily item (ScriptDialect::Extended): spawn_item, taken once a day. The
// fourth operand (the original's pickup number) is not needed: a spot is its map and cell. The
// fifth names the only map it lies on, by id; 0 or none, any map.
core::Result<ApiValue> spawnDailyItem(StoryGameContext& context, const script::ApiCall& call) {
  const auto item = storyItemOperand(call, 0);
  if (!item) {
    return std::unexpected{item.error()};
  }
  std::array<std::int64_t, 2> operands{};
  for (std::size_t index = 0; index < operands.size(); ++index) {
    const auto operand = call.integer(index + 1);
    if (!operand) {
      return std::unexpected{operand.error()};
    }
    operands.at(index) = *operand;
  }
  constexpr std::size_t MapOperand = 4;
  if (call.arguments().size() > MapOperand) {
    if (const auto map = call.text(MapOperand)) {
      const auto place = context.game().field().currentPlace();
      if (!place || place->map != *map) {
        return ApiValue{};
      }
    } else if (const auto number = call.integer(MapOperand); !number || *number != 0) {
      return core::fail("spawn_daily_item: the map is a map id or 0");
    }
  }
  return spawnItem(context, *item, operands[0], operands[1], true);
}

} // namespace

core::Result<void> publishFieldItemOrders(script::ApiRegistry& api, StoryGameContext& context) {
  namespace names = story_game_api;
  StoryGameContext* game = &context;
  return publishOrders(
      api, {{names::SpawnItem, itemOrder<2>([game](const StoryItem& item, const auto& cell) {
               return spawnItem(*game, item, cell[0], cell[1]);
             })},
            {names::SpawnChest, itemOrder<5>([game](const StoryItem& item, const auto& placing) {
               return spawnChest(*game, item, placing);
             })},
            {names::SpawnDailyItem,
             [game](const script::ApiCall& call) { return spawnDailyItem(*game, call); }}});
}

} // namespace dwe::session
