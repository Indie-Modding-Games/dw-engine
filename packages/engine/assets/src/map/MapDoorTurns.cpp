#include "MapDoorTurns.hpp"

#include <AssetsMessages.hpp>
#include <MapDocument.hpp>
#include <MapTable.hpp>

#include <algorithm>
#include <array>
#include <cstdint>
#include <string>
#include <utility>

namespace dwe::assets {

using core::YamlNode;

namespace {

constexpr std::string_view IndexKey = "index";
constexpr std::string_view MovementKey = "movement";
constexpr std::string_view AmountKey = "amount";

using Movement = MapDoorTurn::Movement;
constexpr std::array<std::pair<std::string_view, Movement>, 4> Movements{
    {{"hinge", Movement::Hinge},
     {"lift", Movement::Lift},
     {"slide_x", Movement::SlideX},
     {"slide_z", Movement::SlideZ}}};

} // namespace

std::vector<MapDoorTurn> readDoorTurns(YamlReader& reader, const YamlNode& patch) {
  std::vector<MapDoorTurn> turns;
  const YamlNode* list = patch.isMapping() ? patch.find(DoorTurnsKey) : nullptr;
  if (list == nullptr) {
    return turns;
  }
  for (const YamlNode& item : reader.sequence(*list, DoorTurnsKey)) {
    if (!reader.expectKeys(item, "a door's turn", {IndexKey, MovementKey, AmountKey})) {
      break;
    }
    const std::string name = reader.text(reader.field(item, MovementKey));
    const auto* const movement =
        std::ranges::find(Movements, name, &std::pair<std::string_view, Movement>::first);
    const MapDoorTurn turn{.index = reader.integer<std::int32_t>(reader.field(item, IndexKey)),
                           .movement =
                               movement != Movements.end() ? movement->second : Movement::Hinge,
                           .amount = reader.integer<std::int32_t>(reader.field(item, AmountKey))};
    if (!reader.ok()) {
      break;
    }
    if (movement == Movements.end()) {
      reader.fail(item, messages::formatMessage(messages::MapPatchDoorMovement, name));
      break;
    }
    if (turn.index < 0 || std::cmp_greater_equal(turn.index, DoorsPerSet)) {
      reader.fail(item,
                  messages::formatMessage(messages::MapPatchDoorIndex, turn.index, DoorsPerSet));
      break;
    }
    if (std::ranges::contains(turns, turn.index, &MapDoorTurn::index)) {
      reader.fail(item, messages::formatMessage(messages::MapPatchTwice, IndexKey, turn.index,
                                                DoorTurnsKey));
      break;
    }
    turns.push_back(turn);
  }
  return turns;
}

void mergeDoorTurns(std::vector<MapDoorTurn>& turns, const std::vector<MapDoorTurn>& above) {
  for (const MapDoorTurn& turn : above) {
    std::erase_if(turns, [&](const MapDoorTurn& known) { return known.index == turn.index; });
    turns.push_back(turn);
  }
  std::ranges::sort(turns, {}, &MapDoorTurn::index);
}

} // namespace dwe::assets
