#include <CoreLog.hpp>
#include <FieldItems.hpp>

namespace dwe::game::field {

void FieldItems::setRules(FieldItemRules rules) {
  rules_ = rules;
  ground_.setRules(rules);
  chests_.setRules(rules);
}

void FieldItems::enterMap(std::string_view mapId) {
  if (mapId != mapId_) {
    mapId_ = mapId;
    clear();
  }
}

bool FieldItems::loadMap(std::string_view mapId, std::uint32_t load) {
  if (mapId == mapId_ && load == load_) {
    return false;
  }
  mapId_ = mapId;
  load_ = load;
  clear();
  return true;
}

void FieldItems::clear() {
  // map_object.c: emptyChests (unloadMapParts, as the map goes) and clearChests (a new game, the
  // ice sanctuary's crystals): every chest slot free again. The taken flag they leave behind is
  // never read: spawnChest sets it again from the chest's trigger.
  core::logDebug("[port:field_items] changeMap (map.c:5335): ground and chests cleared");
  ground_.clear();
  chests_.clear();
}

} // namespace dwe::game::field
