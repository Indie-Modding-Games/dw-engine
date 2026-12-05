#include <Battle.hpp>
#include <BattleFlights.hpp>
#include <BattleMotion.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <functional>
#include <numeric>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "MotionKit.hpp"

using namespace motion_test;

namespace {

// The frames of the first attack any fighter starts: as it starts, as it leaves, as its effect
// touches the defender and as the hit or the block lands (each the battle's frame after the step).
struct AttackTimes {
  FighterId attacker = 0;
  std::int64_t started = 0;
  std::optional<std::int64_t> released;
  std::optional<std::int64_t> touched;
  std::optional<std::int64_t> landed;
};

std::optional<AttackTimes> startedBy(const BattleEvent& event, std::int64_t frame) {
  if (event.kind != EventKind::AttackStarted) {
    return std::nullopt;
  }
  return AttackTimes{.attacker = event.fighter,
                     .started = frame,
                     .released = std::nullopt,
                     .touched = std::nullopt,
                     .landed = std::nullopt};
}

// Notes an event of the attack; true once its hit or block landed.
bool noteAttackEvent(AttackTimes& times, const BattleEvent& event, std::int64_t frame) {
  const bool fromIt = event.other == times.attacker;
  if (event.kind == EventKind::AttackReleased && event.fighter == times.attacker &&
      !times.released) {
    times.released = frame;
  } else if (event.kind == EventKind::AttackLanded && fromIt && !times.touched) {
    times.touched = frame;
  } else if ((event.kind == EventKind::AttackHit || event.kind == EventKind::AttackBlocked) &&
             fromIt && times.touched) {
    times.landed = frame;
    return true;
  }
  return false;
}

std::optional<AttackTimes> firstAttackTimes(Battle& battle) {
  std::optional<AttackTimes> times;
  while (!battle.finished() && battle.state().frame < 3000) {
    const BattleEvents events = battle.step();
    const std::int64_t frame = battle.state().frame;
    for (const BattleEvent& event : events) {
      if (!times) {
        times = startedBy(event, frame);
        continue;
      }
      if (noteAttackEvent(*times, event, frame)) {
        return times;
      }
    }
  }
  return times;
}

} // namespace

TEST_CASE("an effect's attack leaves as it starts and lands the frame after the effect touches") {
  for (const std::int32_t landing : {10, 17}) {
    FixedFlights flights{landing};
    Battle battle = clippedBattle(farShots(), 3);
    battle.setFlights(&flights);
    const std::optional<AttackTimes> times = firstAttackTimes(battle);
    REQUIRE(times.has_value());
    // BTL_startQueuedMove starts the effect with the attack, whatever the ruleset's hit frame.
    CHECK(times->released == std::optional{times->started});
    // The effect's hit check touches on attack frame `landing` (addAttackObject) and
    // BTL_tickAttackHits takes the hit on the next frame.
    REQUIRE(times->touched.has_value());
    CHECK(*times->touched - times->started == landing);
    REQUIRE(times->landed.has_value());
    CHECK(*times->landed - *times->touched == 1);
  }
}

TEST_CASE("an effect's attack follows its defender: asked again each frame, it touches when it "
          "reaches where the defender is now") {
  ShiftingFlights flights{25, 14};
  Battle battle = clippedBattle(farShots(), 3);
  battle.setFlights(&flights);
  const std::optional<AttackTimes> times = firstAttackTimes(battle);
  REQUIRE(times.has_value());
  REQUIRE(times->touched.has_value());
  CHECK(*times->touched - times->started == 14);
}

TEST_CASE("a melee move lands from its effect: it leaves as it starts and lands the frame after "
          "the effect touches") {
  // battle_main.c: BTL_tickMeleeAttack only starts the move in contact; the hit is the effect's
  // (Sonic Jab's apply_line_hit touches on its frame 8, wherever the defender walked to).
  for (const std::int32_t landing : {3, 8}) {
    FixedFlights flights{landing};
    Battle battle = clippedBattle(clippedDuel(), 3);
    battle.setFlights(&flights);
    const std::optional<AttackTimes> times = firstAttackTimes(battle);
    REQUIRE(times.has_value());
    CHECK(times->released == std::optional{times->started});
    REQUIRE(times->touched.has_value());
    CHECK(*times->touched - times->started == landing);
    REQUIRE(times->landed.has_value());
    CHECK(*times->landed - *times->touched == 1);
    REQUIRE_FALSE(flights.asked.empty());
    CHECK(flights.asked.front().move == "punch");
  }
}
