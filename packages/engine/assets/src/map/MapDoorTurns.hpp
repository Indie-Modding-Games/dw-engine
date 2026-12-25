#pragma once

#include <CoreYaml.hpp>
#include <YamlReader.hpp>

#include <string_view>
#include <vector>

namespace dwe::assets {

struct MapDoorTurn;

// The section of a map patch that says how the story turns some of the map's doors.
inline constexpr std::string_view DoorTurnsKey = "door_turns";

// The turns under that key of a patch, or none.
[[nodiscard]] std::vector<MapDoorTurn> readDoorTurns(YamlReader& reader,
                                                     const core::YamlNode& patch);

// Puts a patch's turns over those of the patches below it, door by door.
void mergeDoorTurns(std::vector<MapDoorTurn>& turns, const std::vector<MapDoorTurn>& above);

} // namespace dwe::assets
