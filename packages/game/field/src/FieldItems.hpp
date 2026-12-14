#pragma once

#include <FieldChests.hpp>
#include <FieldItemRules.hpp>
#include <GroundItems.hpp>

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

// The items lying on the field's ground and the map's chests (item.c: spawnItem,
// spawnDroppedItems, pickupItem; map_object.c: spawnChest; tamer.c: checkItemPickup,
// checkChestCollision). They belong to the map the player is on: a map change clears them
// (map.c: changeMap, map_object.c: unloadMapParts), and the map's scripts spawn them again.
namespace dwe::game::field {

class FieldItems {
public:
  explicit FieldItems(FieldItemRules rules) : rules_{rules}, ground_{rules}, chests_{rules} {}

  [[nodiscard]] const FieldItemRules& rules() const { return rules_; }
  [[nodiscard]] std::string_view mapId() const { return mapId_; }
  void setRules(FieldItemRules rules);

  [[nodiscard]] auto& ground(this auto& self) { return self.ground_; }
  [[nodiscard]] auto& chests(this auto& self) { return self.chests_; }

  // The map the items belong to: on another map, nothing stays (map.c: changeMap clears them).
  // Who spawns or looks for an item names the map first.
  void enterMap(std::string_view mapId);
  // A map load, numbered by its loader: map.c: changeMap runs clearDroppedItems on every load, the
  // map the player is on included (a script's warp back onto it, script_interp.c: warp_to), before
  // the map's head script spawns its items again. Nothing of an earlier load stays. Whether this
  // is a new load (the first call for it).
  bool loadMap(std::string_view mapId, std::uint32_t load);

  // Nothing stays (item.c: initializeDroppedItems frees the 11 dropped-item slots when the game
  // starts; a new FieldItems starts empty as well).
  void clear();

private:
  FieldItemRules rules_;
  GroundItems ground_;
  FieldChests chests_;
  std::string mapId_;
  std::optional<std::uint32_t> load_;
};

} // namespace dwe::game::field
