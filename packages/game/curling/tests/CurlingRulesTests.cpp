#include <CoreOriginalMath.hpp>
#include <Curling.hpp>

#include <doctest/doctest.h>

#include <cstdint>
#include <vector>

#include "CurlingTestSupport.hpp"

using namespace dwe::game::curling;
using namespace dwe::game::curling::testing;

TEST_CASE("curling.yaml: the section reads with the original's numbers") {
  const CurlingRules rules = originalRules();
  CHECK(rules.opponentVariable == 122);
  CHECK(rules.resultVariable == 121);
  CHECK(rules.stoneTypes.size() == 10);
  CHECK(rules.weights.at(2) == 35);
  CHECK(rules.frictionKeep == 98);
  CHECK(rules.powerLimit == 3000);
  CHECK(rules.throwBonus == 600);
  CHECK(rules.opponentPowerOffsets.at(1) == 500);
  REQUIRE(rules.rings.size() == 4);
  CHECK(rules.rings.at(0).radius == 145);
  CHECK(rules.rings.at(2).points == -2);
  CHECK(rules.rings.at(3).x == -400);
  // KAR_D_8005B450: the map objects of each ring.
  CHECK(rules.rings.at(0).objects == std::vector<std::int32_t>{25});
  CHECK(rules.rings.at(1).objects == std::vector<std::int32_t>{19, 20, 21, 22});
  CHECK(rules.rings.at(3).objects == std::vector<std::int32_t>{13, 14, 15});
  CHECK(rules.perfectScore == 10);
}

TEST_CASE("ratan2: the table's steps at the smaller side over the larger one, rounded down") {
  using dwe::core::original::ratan2;
  // Read from the original's table: steps 2, 7 and 768 are 2, 5 and 420.
  CHECK(ratan2(2, 1024) == 2);
  CHECK(ratan2(7, 1024) == 5);
  CHECK(ratan2(7, -1024) == 2048 - 5);
  CHECK(ratan2(-7, -1024) == -(2048 - 5));
  CHECK(ratan2(1024, 7) == 1024 - 5);
  CHECK(ratan2(10, 1030) == 6);           // 10240 / 1030 rounds down to step 9
  CHECK(ratan2(3 << 21, 1 << 23) == 420); // past 2^21 the larger side is cut to 1024ths first
  CHECK(ratan2(1024, 1024) == 512);
  CHECK(ratan2(-5, 0) == -1024);
  CHECK(ratan2(0, -5) == 2048);
  CHECK(ratan2(0, 0) == 0);
}
