#include <NeedGauges.hpp>
#include <Partner.hpp>

#include <doctest/doctest.h>

#include <cstdint>
#include <initializer_list>
#include <ostream>
#include <string_view>

#include "partner_fixture.hpp"

// A care-free species (raise.yaml free, apps/docs/modding/new-species.md): the test species "calm"
// is the rookie "agu" with the flag, so each test plays both and only the flag differs.
namespace dwe::game::partner {

namespace {

using testing::has;
using testing::OriginalRuleset;
using testing::Raising;

constexpr std::string_view CareFree = "calm";
constexpr std::string_view WithNeeds = "agu";

FoodEffect sickeningMeal() {
  FoodEffect food;
  food.item = "plain";
  food.energy = 10;
  food.sicknessPercent = 100;
  return food;
}

BattleConsequences injuringBattle() {
  return {.result = BattleResult::Lost,
          .injured = true,
          .mood = {.happiness = -30, .discipline = -20, .tiredness = 10},
          .battles = 1,
          .foodChange = 0,
          .livesLost = 0,
          .elapsedMinutes = 20,
          .hourCrossed = false,
          .lifetimeHoursLost = 0};
}

} // namespace

TEST_CASE("care-free: the partner never gets hungry and keeps a full stomach") {
  OriginalRuleset original;
  Raising free(original.rules(), CareFree);
  Raising needs(original.rules(), WithNeeds);
  CHECK(has(needs.playHours(24), EventKind::BecameHungry));
  const auto events = free.playHours(24);
  CHECK_FALSE(has(events, EventKind::BecameHungry));
  CHECK_FALSE(has(events, EventKind::CareMistake));
  CHECK(free.state().conditions.none());
  CHECK(free.state().hunger.energy == free.partner().species().energyCap);
}

TEST_CASE("care-free: food is refused, the other items are not") {
  OriginalRuleset original;
  Raising free(original.rules(), CareFree);
  Raising needs(original.rules(), WithNeeds);
  const ItemOffer food{.item = "plain", .check = RefusalCheck::FavoriteOnly, .food = true};
  const ItemOffer medicine{.item = "cure", .check = RefusalCheck::FavoriteOnly, .food = false};
  CHECK(free.partner().hunger().refuses(food));
  CHECK(has(free.partner().takeEvents(), EventKind::Refused));
  CHECK_FALSE(free.partner().hunger().refuses(medicine));
  CHECK_FALSE(needs.partner().hunger().refuses(food));
}

TEST_CASE("care-free: the partner never gets sleepy nor tired") {
  OriginalRuleset original;
  Raising free(original.rules(), CareFree);
  Raising needs(original.rules(), WithNeeds);
  free.quiet();
  needs.quiet();
  CHECK(has(needs.playUntil(22, 30), EventKind::BecameSleepy));
  CHECK(needs.partner().rest().canSleep());
  const auto events = free.playUntil(22, 30);
  CHECK_FALSE(has(events, EventKind::BecameSleepy));
  CHECK_FALSE(free.partner().rest().canSleep());
  free.edit([](PartnerState& state) { state.mood.tiredness = 100; });
  needs.edit([](PartnerState& state) { state.mood.tiredness = 100; });
  CHECK(has(needs.playMinutes(1), EventKind::BecameTired));
  CHECK_FALSE(has(free.playMinutes(1), EventKind::BecameTired));
  CHECK(free.state().mood.tiredness == 0);
  CHECK_FALSE(free.state().conditions.has(Condition::Tired));
}

TEST_CASE("care-free: the partner never needs the toilet nor poops") {
  OriginalRuleset original;
  Raising free(original.rules(), CareFree);
  Raising needs(original.rules(), WithNeeds);
  const auto needed = needs.playHours(12);
  CHECK(has(needed, EventKind::NeedsToilet));
  CHECK(has(needed, EventKind::PoopedOnGround));
  const auto events = free.playHours(12);
  CHECK_FALSE(has(events, EventKind::NeedsToilet));
  CHECK_FALSE(has(events, EventKind::PoopedOnGround));
  const NeedGauges gauges = needGaugesOf(free.state(), free.partner().species(), free.rules().care);
  CHECK(gauges.hunger.value == 0);
  CHECK(gauges.toilet.value == 0);
}

TEST_CASE("care-free: the partner never gets sick nor injured") {
  OriginalRuleset original;
  Raising free(original.rules(), CareFree);
  Raising needs(original.rules(), WithNeeds);
  needs.partner().hunger().eat(sickeningMeal(), needs.clock());
  CHECK(has(needs.partner().takeEvents(), EventKind::GotSick));
  free.partner().hunger().eat(sickeningMeal(), free.clock());
  free.partner().health().fallSick();
  CHECK_FALSE(has(free.partner().takeEvents(), EventKind::GotSick));
  CHECK_FALSE(free.state().conditions.has(Condition::Sick));

  needs.partner().activities().applyBattle(injuringBattle(), needs.clock());
  CHECK(needs.state().conditions.has(Condition::Injured));
  free.partner().activities().applyBattle(injuringBattle(), free.clock());
  CHECK_FALSE(has(free.partner().takeEvents(), EventKind::GotInjured));
  CHECK_FALSE(free.state().conditions.has(Condition::Injured));
}

TEST_CASE("care-free: discipline stays at 100 and the partner never sulks") {
  OriginalRuleset original;
  Raising free(original.rules(), CareFree);
  Raising needs(original.rules(), WithNeeds);
  for (Raising* raising : {&free, &needs}) {
    raising->quiet();
    raising->edit([](PartnerState& state) {
      state.mood.happiness = -100;
      state.mood.discipline = 0;
    });
  }
  CHECK(has(needs.playFrames(400), EventKind::StartedSulking));
  CHECK_FALSE(has(free.playFrames(400), EventKind::StartedSulking));
  CHECK(free.state().mood.discipline == 100);
  free.partner().activities().applyBattle(injuringBattle(), free.clock());
  CHECK(free.state().mood.discipline == 100);
}

TEST_CASE("care-free: praise and scold are unavailable and change nothing") {
  OriginalRuleset original;
  Raising free(original.rules(), CareFree);
  Raising needs(original.rules(), WithNeeds);
  CHECK(needs.partner().mood().takesPraise());
  CHECK_FALSE(free.partner().mood().takesPraise());
  free.playMinutes(1);
  const MoodState before = free.state().mood;
  free.partner().mood().praise();
  free.partner().mood().scold();
  CHECK(free.state().mood == before);
  const std::int32_t discipline = needs.state().mood.discipline;
  needs.partner().mood().scold();
  CHECK(needs.state().mood.discipline != discipline);
}

TEST_CASE("care-free: the lifetime runs as usual and the partner dies of old age") {
  OriginalRuleset original;
  Raising free(original.rules(), CareFree);
  const std::int32_t lifetime = free.state().life.remainingLifetime;
  free.quiet();
  free.playHours(3);
  CHECK(free.state().life.remainingLifetime == lifetime - 3);
  free.edit([](PartnerState& state) { state.life.remainingLifetime = 1; });
  const auto events = free.playHours(2);
  CHECK(has(events, EventKind::Died));
  CHECK_FALSE(free.partner().alive());
}

TEST_CASE("care-free: off by default, a species keeps all of its needs") {
  CHECK_FALSE(SpeciesCare{}.careFree);
  OriginalRuleset original;
  Raising needs(original.rules(), WithNeeds);
  CHECK_FALSE(needs.partner().species().careFree);
  const auto events = needs.playHours(24);
  CHECK(has(events, EventKind::BecameHungry));
  CHECK(has(events, EventKind::BecameSleepy));
  CHECK(has(events, EventKind::NeedsToilet));
  CHECK(needs.partner().mood().takesPraise());
}

TEST_CASE("care-free: the weather's mood changes and sickness reach only a partner with needs") {
  OriginalRuleset original;
  Raising free(original.rules(), CareFree);
  Raising needs(original.rules(), WithNeeds);
  const std::int32_t freeHappiness = free.state().mood.happiness;
  free.partner().mood().feel({.happiness = 5, .discipline = 0, .tiredness = 5});
  CHECK(free.state().mood.happiness == freeHappiness);
  CHECK_FALSE(free.partner().health().catchSickness());
  const std::int32_t tiredness = needs.state().mood.tiredness;
  needs.partner().mood().feel({.happiness = 0, .discipline = 0, .tiredness = 5});
  CHECK(needs.state().mood.tiredness == tiredness + 5);
  CHECK(needs.partner().health().catchSickness());
  CHECK(needs.state().conditions.has(Condition::Sick));
  CHECK(has(needs.partner().takeEvents(), EventKind::GotSick));
  CHECK_FALSE(needs.partner().health().catchSickness());
}

} // namespace dwe::game::partner
