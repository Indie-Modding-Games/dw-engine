#pragma once

#include <cstdint>
#include <string_view>

namespace dwe::session {

class GameSession;
class WorldWeather;

// What a farm script gives of an item after the weather of the last hours on the player's map
// (weather_effects' harvest block, apps/docs/modules/game/weather.md, «Harvest»): `amount` as is
// with the option off, on a map without weather, for a script or item the block does not cover,
// or before the game has lived the whole look-back.
[[nodiscard]] std::int64_t harvestUnderWeather(const WorldWeather& weather,
                                               const GameSession& session, std::int32_t script,
                                               std::string_view item, std::int64_t amount);

} // namespace dwe::session
