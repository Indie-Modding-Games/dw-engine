#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace dwe::game::battle {

// The field's weather in a battle (an engine improvement, the weather_effects option;
// apps/docs/modules/game/weather.md, «Weather effects»): its kind's name for the HUD and the change
// in percent of each specialty's technique damage, by special number, both sides alike. An empty
// kind: no weather, the original's battle.
struct BattleWeather {
  std::string kind;
  std::vector<std::int32_t> specialtyPercent;

  [[nodiscard]] std::int32_t percentOf(std::int32_t special) const {
    return special >= 0 && std::cmp_less(special, specialtyPercent.size())
               ? specialtyPercent[static_cast<std::size_t>(special)]
               : 0;
  }
};

} // namespace dwe::game::battle
