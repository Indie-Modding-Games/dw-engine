#pragma once

#include <cstdint>
#include <string_view>
#include <vector>

namespace dwe::app {

// What the co-op battles tell the play's co-op glue, on the co-op feature's bus (CoopFeature::bus).

// A notice for this player's HUD, by its text key.
struct CoopBattleNoticed {
  std::string_view text;
};

// The enemies of a battle this game ran on its map: a guest's asked battle the host let run here,
// or one it ran as its map's lead.
struct CoopEnemiesRanHere {
  std::vector<std::int16_t> enemies;
};

} // namespace dwe::app
