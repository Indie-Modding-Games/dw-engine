#include <doctest/doctest.h>

#include "coop/battles/CoopBattles.hpp"

using dwe::app::BattleWatch;
using dwe::app::watchesBattle;

TEST_CASE("a guest asleep does not watch the host's battle on its map (#448)") {
  CHECK(watchesBattle({.sameMap = true}));
  CHECK_FALSE(watchesBattle({.sameMap = true, .asleep = true}));
  CHECK_FALSE(watchesBattle({.sameMap = false}));
  CHECK_FALSE(watchesBattle({.sameMap = true, .mapChanging = true}));
  CHECK_FALSE(watchesBattle({.sameMap = true, .soloBattle = true}));
  CHECK(watchesBattle({.ownBattle = true, .sameMap = false}));
}
