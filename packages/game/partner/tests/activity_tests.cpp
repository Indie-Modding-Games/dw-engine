#include <Partner.hpp>

#include <doctest/doctest.h>

#include <cstdint>
#include <ostream>

#include "partner_fixture.hpp"

// docs/reference/care.md, "Batallas" and "Descanso": what takes the partner's time in one go.
namespace dwe::game::partner {

namespace {

using testing::has;
using testing::OriginalRuleset;
using testing::Raising;

// A won battle that changes nothing but the clock, as long as the battle section says.
BattleConsequences wonBattle(bool hourCrossed) {
  return {.result = BattleResult::Won,
          .injured = false,
          .mood = {},
          .battles = 0,
          .foodChange = 0,
          .livesLost = 0,
          .elapsedMinutes = 20,
          .hourCrossed = hourCrossed,
          .lifetimeHoursLost = 0};
}

} // namespace

TEST_CASE("care.md battles: a battle across midnight adds a day of age and an evolution hour") {
  // The original's advanceBattleTime adds neither.
  OriginalRuleset original;
  Raising raising(original.rules());
  raising.quiet();
  raising.skipTo(23, 50);
  const std::int32_t hours = raising.state().evolution.hours;
  raising.partner().activities().applyBattle(wonBattle(true), raising.clock());
  CHECK(raising.clock().time().hour == 0);
  CHECK(raising.state().life.age == 1);
  CHECK(raising.state().evolution.hours == hours + 1);
  CHECK(has(raising.partner().takeEvents(), EventKind::NewDay));
}

TEST_CASE("care.md battles: a cup's match takes no time, not the day until the same minute") {
  OriginalRuleset original;
  Raising raising(original.rules());
  raising.quiet();
  raising.skipTo(10, 0);
  static_cast<void>(raising.clock().advanceFrames(1));
  const auto before = raising.clock().time();
  BattleConsequences match = wonBattle(false);
  match.elapsedMinutes = 0;
  raising.partner().activities().applyBattle(match, raising.clock());
  CHECK(raising.clock().time() == before);
  CHECK(raising.state().life.age == 0);
  CHECK_FALSE(has(raising.partner().takeEvents(), EventKind::NewDay));
}

TEST_CASE(
    "care.md battles: a battle's minutes bring the meal closer and move the toilet one step per poop step") {
  // tamer.c: advanceBattleTime: two toilet steps for its 20 minutes, one per
  // care.toilet.poop_step_minutes.
  OriginalRuleset original;
  Raising raising(original.rules());
  raising.quiet();
  raising.partner().activities().applyBattle(wonBattle(false), raising.clock());
  CHECK(raising.clock().time().minute == 20);
  CHECK(raising.state().hunger.foodLevel == 1'000'000 - 20);
  CHECK(raising.state().toilet.poopLevel == 1'000'000 - 2);
}

TEST_CASE(
    "care.md battles: a battle the battle system settled applies its numbers, not the partner's rules") {
  OriginalRuleset original;
  Raising raising(original.rules());
  raising.quiet();
  const std::int32_t lifetime = raising.state().life.remainingLifetime;
  raising.partner().activities().applyBattle(
      {.result = BattleResult::Won,
       .injured = true,
       .mood = {.happiness = 7, .discipline = -3, .tiredness = 4},
       .battles = 1,
       .foodChange = -9,
       .livesLost = 0,
       .elapsedMinutes = 30,
       .hourCrossed = false,
       .lifetimeHoursLost = 0},
      raising.clock());
  CHECK(raising.state().mood.happiness == 57);
  CHECK(raising.state().mood.tiredness == 4);
  CHECK(raising.state().evolution.battles == 1);
  CHECK(raising.state().conditions.has(Condition::Injured));
  CHECK(has(raising.partner().takeEvents(), EventKind::GotInjured));
  CHECK(raising.clock().time().minute == 30);
  CHECK(raising.state().hunger.foodLevel == 1'000'000 - 9 - 30);
  CHECK(raising.state().toilet.poopLevel == 1'000'000 - 3);
  CHECK(raising.state().life.remainingLifetime == lifetime);
}

TEST_CASE(
    "care.md battles: a settled battle that ends an hour costs its lifetime hours and runs the hourly counters") {
  OriginalRuleset original;
  Raising raising(original.rules());
  raising.quiet();
  raising.skipTo(9, 50);
  raising.edit([](PartnerState& state) { state.conditions.set(Condition::Injured); });
  const PartnerState before = raising.state();
  raising.partner().activities().applyBattle(testing::lostBattle(true, 1), raising.clock());
  CHECK(raising.clock().time().hour == 10);
  CHECK(raising.state().life.remainingLifetime == before.life.remainingLifetime - 1);
  CHECK(raising.state().health.injuredHours == before.health.injuredHours + 1);
  CHECK(raising.state().life.lives == before.life.lives - 1);
}

TEST_CASE("care.md rest: skipping hours spends them on the needs without moving the clock") {
  OriginalRuleset original;
  Raising raising(original.rules());
  raising.quiet();
  raising.edit([](PartnerState& state) { state.hunger.energy = 15; });
  raising.partner().activities().skipHours(3, raising.clock());
  CHECK(raising.clock().time().hour == 8);
  CHECK(raising.state().evolution.hours == 3);
  CHECK(raising.state().life.remainingLifetime == 357);
  CHECK(raising.state().hunger.foodLevel == 1'000'000 - 180);
  CHECK(raising.state().toilet.poopLevel == 1'000'000 - 18);
  // The energy goes down once, whatever the hours.
  CHECK(raising.state().hunger.energy == 12);
}

TEST_CASE("care.md rest: a skip across midnight ages the partner") {
  OriginalRuleset original;
  Raising raising(original.rules());
  raising.skipTo(22, 0);
  raising.partner().activities().skipHours(4, raising.clock());
  CHECK(raising.state().life.age == 1);
  CHECK(has(raising.partner().takeEvents(), EventKind::NewDay));
}

TEST_CASE("care.md rest: a skipped hunger window counts its care mistake once, when it closes") {
  // The original's skipHours counts it too, so it counts twice.
  OriginalRuleset original;
  Raising raising(original.rules());
  raising.quiet();
  raising.edit([](PartnerState& state) {
    state.hunger.foodLevel = 0;
    state.hunger.energy = 0;
  });
  raising.playFrames(1);
  REQUIRE(raising.state().conditions.has(Condition::Hungry));
  raising.partner().activities().skipHours(2, raising.clock());
  CHECK(raising.state().evolution.careMistakes == 0);
  raising.edit([](PartnerState& state) { state.hunger.energy = 0; });
  raising.playFrames(1);
  CHECK(raising.state().evolution.careMistakes == 1);
}

TEST_CASE("care.md rest: a sick partner's skipped hours add sick hours, not sickness rolls") {
  OriginalRuleset original;
  Raising raising(original.rules());
  raising.edit([](PartnerState& state) { state.conditions.set(Condition::Sick); });
  const std::int32_t sick = raising.state().health.sickHours;
  raising.partner().activities().skipHours(3, raising.clock());
  CHECK(raising.state().health.sicknessTries == 0);
  CHECK(raising.state().health.sickHours == sick + 3);
}

TEST_CASE("care.md rest: skipped hours lose unhappy lifetime once per four-hour mark crossed") {
  // Happiness 30 loses (30 - 80) / -50 + 1 = 2 hours of life at each check. The original only
  // checks (HOUR + hours % 4) == 0, at midnight.
  const auto unhappy = [](PartnerState& state) { state.mood.happiness = 30; };
  OriginalRuleset original;
  Raising fixed(original.rules());
  fixed.quiet();
  fixed.edit(unhappy);
  // From 8:00, nine hours cross 12:00 and 16:00: two checks.
  std::int32_t before = fixed.state().life.remainingLifetime;
  fixed.partner().activities().skipHours(9, fixed.clock());
  CHECK(fixed.state().life.remainingLifetime == before - 9 - 4);
  // From midnight, three hours cross none.
  fixed.skipTo(0, 0);
  before = fixed.state().life.remainingLifetime;
  fixed.partner().activities().skipHours(3, fixed.clock());
  CHECK(fixed.state().life.remainingLifetime == before - 3);
  // From 3:00, one hour crosses 4:00.
  fixed.skipTo(3, 0);
  before = fixed.state().life.remainingLifetime;
  fixed.partner().activities().skipHours(1, fixed.clock());
  CHECK(fixed.state().life.remainingLifetime == before - 1 - 2);
}

} // namespace dwe::game::partner
