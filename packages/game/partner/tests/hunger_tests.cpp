#include <Partner.hpp>

#include <doctest/doctest.h>

#include <cstdint>
#include <ostream>

#include "partner_fixture.hpp"

// docs/reference/care.md, "Hambre": one test per rule.
namespace dwe::game::partner {

namespace {

using testing::has;
using testing::OriginalRuleset;
using testing::Raising;

FoodEffect meal(std::int32_t energy) {
  FoodEffect food;
  food.item = "plain";
  food.energy = energy;
  return food;
}

} // namespace

TEST_CASE("care.md hunger: a rookie is hungry at the meal hours of its species") {
  OriginalRuleset original;
  Raising raising(original.rules(), "agu");
  // The game starts at 8:00; the test species eats at 8, 13 and 19.
  CHECK(raising.state().hunger.nextHungerHour == 13);
  CHECK_FALSE(has(raising.playUntil(12, 59), EventKind::BecameHungry));
  CHECK(has(raising.playMinutes(1), EventKind::BecameHungry));
}

TEST_CASE("care.md hunger: a baby is hungry every 2 hours and an in-training partner every 3") {
  OriginalRuleset original;
  Raising baby(original.rules(), "bota");
  CHECK(baby.state().hunger.nextHungerHour == 10);
  CHECK(baby.state().hunger.foodLevel == 120);
  Raising inTraining(original.rules(), "koro");
  CHECK(inTraining.state().hunger.nextHungerHour == 9);
  CHECK(inTraining.state().hunger.foodLevel == 60);
}

TEST_CASE("care.md hunger: an unfed window of 90 minutes is a care mistake") {
  OriginalRuleset original;
  Raising raising(original.rules());
  raising.quiet();
  raising.edit([](PartnerState& state) {
    state.hunger.foodLevel = 0;
    state.hunger.energy = 0;
  });
  auto events = raising.playMinutes(89);
  CHECK(has(events, EventKind::BecameHungry));
  CHECK_FALSE(has(events, EventKind::HungerWindowClosed));
  events = raising.playMinutes(2);
  const std::int32_t closed = testing::valueOf(events, EventKind::HungerWindowClosed);
  CHECK(closed == 0);
  CHECK(raising.state().evolution.careMistakes == 1);
  CHECK_FALSE(raising.state().conditions.has(Condition::Hungry));
}

TEST_CASE(
    "care.md hunger: energy falls each hour by the species' use, and at 0 the weight falls every 10 minutes") {
  OriginalRuleset original;
  Raising raising(original.rules());
  raising.quiet();
  raising.edit([](PartnerState& state) { state.hunger.energy = 10; });
  raising.playHours(1);
  CHECK(raising.state().hunger.energy == 7);
  raising.edit([](PartnerState& state) {
    state.hunger.energy = 0;
    state.weight = 20;
  });
  raising.playHours(1);
  CHECK(raising.state().weight == 14);
  CHECK(raising.state().hunger.emptyStomachMinutes == 60);
}

TEST_CASE("care.md hunger: a long tiredness brings the meal 3 minutes closer each hour") {
  OriginalRuleset original;
  Raising raising(original.rules());
  raising.quiet();
  raising.edit([](PartnerState& state) {
    state.hunger.foodLevel = 300;
    state.mood.tiredness = 60;
  });
  raising.playHours(1);
  CHECK(raising.state().hunger.foodLevel == 300 - 60 - 3);
}

TEST_CASE("care.md hunger: a hungry partner that eats enough is fed: happiness +5, discipline +1") {
  OriginalRuleset original;
  Raising raising(original.rules());
  raising.quiet();
  raising.edit([](PartnerState& state) {
    state.hunger.foodLevel = 0;
    state.hunger.energy = 0;
  });
  raising.playMinutes(10);
  REQUIRE(raising.state().conditions.has(Condition::Hungry));
  const std::int32_t happiness = raising.state().mood.happiness;
  const std::int32_t discipline = raising.state().mood.discipline;
  raising.partner().hunger().eat(meal(10), raising.clock());
  CHECK(raising.state().conditions.has(Condition::Hungry));
  raising.partner().hunger().eat(meal(10), raising.clock());
  CHECK_FALSE(raising.state().conditions.has(Condition::Hungry));
  CHECK(raising.state().mood.happiness == happiness + 5);
  CHECK(raising.state().mood.discipline == discipline + 1);
  CHECK(has(raising.partner().takeEvents(), EventKind::HungerWindowClosed));
  // The next meal is the one after the meal last set (13:00 here, set at the start): the original
  // searches from it.
  CHECK(raising.state().hunger.nextHungerHour == 19);
}

TEST_CASE(
    "care.md hunger: feeding a partner that is not hungry costs happiness -3 and discipline -2") {
  OriginalRuleset original;
  Raising raising(original.rules());
  raising.partner().hunger().eat(meal(1), raising.clock());
  CHECK(raising.state().mood.happiness == 47);
  CHECK(raising.state().mood.discipline == 48);
  // Only a meal counts: another item that goes through the food rules leaves the mood alone.
  FoodEffect chip = meal(1);
  chip.meal = false;
  raising.partner().hunger().eat(chip, raising.clock());
  CHECK(raising.state().mood.happiness == 47);
}

TEST_CASE("care.md hunger: the favourite food gives 40 % more energy and +2 happiness") {
  OriginalRuleset original;
  Raising raising(original.rules());
  raising.edit([](PartnerState& state) { state.hunger.energy = 0; });
  FoodEffect favorite = meal(10);
  favorite.item = "meat";
  favorite.meal = false;
  raising.partner().hunger().eat(favorite, raising.clock());
  CHECK(raising.state().hunger.energy == 14);
  CHECK(raising.state().mood.happiness == 52);
}

TEST_CASE(
    "care.md hunger: the favourite food raises every stat, only while the partner is hungry") {
  OriginalRuleset original;
  Raising raising(original.rules());
  raising.quiet();
  const StatBlock before = raising.state().stats.base;
  FoodEffect favorite = meal(1);
  favorite.item = "meat";
  raising.partner().hunger().eat(favorite, raising.clock());
  CHECK(raising.state().stats.base == before);
  raising.edit([](PartnerState& state) {
    state.hunger.foodLevel = 0;
    state.hunger.energy = 0;
  });
  raising.playMinutes(10);
  REQUIRE(raising.state().conditions.has(Condition::Hungry));
  raising.partner().hunger().eat(meal(1), raising.clock());
  CHECK(raising.state().stats.base == before);
  raising.partner().hunger().eat(favorite, raising.clock());
  for (const Stat stat : AllStats) {
    CHECK(raising.state().stats.base[stat] ==
          before[stat] + (stat == Stat::Hp || stat == Stat::Mp ? 10 : 1));
  }
}

TEST_CASE("care.md hunger: the favourite food never makes the partner sick") {
  OriginalRuleset original;
  Raising raising(original.rules());
  FoodEffect rotten = meal(1);
  rotten.sicknessPercent = 100;
  FoodEffect favorite = rotten;
  favorite.item = "meat";
  raising.partner().hunger().eat(favorite, raising.clock());
  CHECK_FALSE(raising.state().conditions.has(Condition::Sick));
  raising.partner().hunger().eat(rotten, raising.clock());
  CHECK(raising.state().conditions.has(Condition::Sick));
}

TEST_CASE("care.md hunger: a hungry partner cheers when it eats enough or its favourite food") {
  OriginalRuleset original;
  Raising raising(original.rules());
  raising.quiet();
  raising.edit([](PartnerState& state) {
    state.hunger.foodLevel = 0;
    state.hunger.energy = 0;
  });
  raising.playMinutes(10);
  REQUIRE(raising.state().conditions.has(Condition::Hungry));
  static_cast<void>(raising.partner().takeEvents());
  // Not enough and not its favourite: no cheer.
  raising.partner().hunger().eat(meal(1), raising.clock());
  CHECK_FALSE(has(raising.partner().takeEvents(), EventKind::Cheered));
  // Its favourite, still not enough: a cheer, and it stays hungry.
  FoodEffect favorite = meal(1);
  favorite.item = "meat";
  raising.partner().hunger().eat(favorite, raising.clock());
  CHECK(raising.state().conditions.has(Condition::Hungry));
  CHECK(has(raising.partner().takeEvents(), EventKind::Cheered));
  // Enough: a cheer as the hunger ends.
  raising.partner().hunger().eat(meal(100), raising.clock());
  CHECK(has(raising.partner().takeEvents(), EventKind::Cheered));
  // Not hungry any more: even the favourite gets no cheer.
  raising.partner().hunger().eat(favorite, raising.clock());
  CHECK_FALSE(has(raising.partner().takeEvents(), EventKind::Cheered));
}

TEST_CASE("care.md hunger: the energy has a cap per species") {
  OriginalRuleset original;
  Raising raising(original.rules());
  raising.partner().hunger().eat(meal(1000), raising.clock());
  CHECK(raising.state().hunger.energy == 60);
}

TEST_CASE("care.md hunger: some items are refused less the more discipline the partner has") {
  OriginalRuleset original;
  Raising raising(original.rules());
  const ItemOffer offer{.item = "disk", .check = RefusalCheck::Discipline};
  auto refusals = [&](std::int32_t discipline) {
    std::int32_t refused = 0;
    for (int offerCount = 0; offerCount < 200; ++offerCount) {
      raising.edit([&](PartnerState& state) {
        state.mood.discipline = discipline;
        state.mood.scoldBoost = ScoldBoost::None;
      });
      refused += raising.partner().hunger().refuses(offer) ? 1 : 0;
    }
    return refused;
  };
  // random(100) < 110 - (discipline + 10..19).
  CHECK(refusals(100) == 0);
  CHECK(refusals(0) > 170);
  CHECK(raising.state().mood.scoldBoost == ScoldBoost::Ready);
  CHECK(raising.partner().hunger().refuses({.item = "evolution", .check = RefusalCheck::Always}));
}

TEST_CASE("care.md hunger: waking searches the next meal from the wake hour") {
  // The American setFoodTimer searches on from nextHungerHour, the meal set before sleeping, and
  // would skip the 8:00 meal here (hungry at 13). The test species eats at 8, 13 and 19, gets
  // sleepy at 22 and wakes at 7.
  constexpr std::int32_t SleepyHour = 22;
  constexpr std::int32_t WakeHour = 7;
  OriginalRuleset original;
  Raising raising(original.rules());
  raising.quiet();
  raising.playUntil(SleepyHour, 0);
  raising.edit([](PartnerState& state) { state.hunger.nextHungerHour = 8; });
  raising.partner().rest().sleep(raising.clock(), {});
  REQUIRE(raising.clock().time().hour == WakeHour);
  CHECK(raising.state().hunger.nextHungerHour == 8);
  CHECK(raising.state().hunger.foodLevel == 60);
}

TEST_CASE(
    "care.md hunger: a partner that is not hungry refuses its favourite food 20 % of the times") {
  OriginalRuleset original;
  Raising raising(original.rules());
  const ItemOffer favorite{.item = "meat"};
  std::int32_t refused = 0;
  for (int offerCount = 0; offerCount < 1000; ++offerCount) {
    raising.edit([](PartnerState& state) { state.hunger.refusedFavorite = false; });
    refused += raising.partner().hunger().refuses(favorite) ? 1 : 0;
  }
  CHECK(refused > 150);
  CHECK(refused < 250);
  // The mark lasts for one offer only (partner_impl.c:1440 clears it first): the next food that is
  // not the favourite is taken.
  raising.edit([](PartnerState& state) { state.hunger.refusedFavorite = true; });
  CHECK_FALSE(raising.partner().hunger().refuses({.item = "plain"}));
  CHECK_FALSE(raising.state().hunger.refusedFavorite);
}

TEST_CASE("care.md hunger: an item past the discipline roll is still refused as an unwanted "
          "favourite") {
  // partner_impl.c: partnerWillRefuseItem goes on to the favourite food's check after the
  // discipline roll: a species whose favourite is a discipline-checked item turns it down 20 % of
  // the times when it is not hungry, however disciplined.
  OriginalRuleset original;
  Raising raising(original.rules());
  const ItemOffer favorite{.item = "meat", .check = RefusalCheck::Discipline};
  const ItemOffer other{.item = "plain", .check = RefusalCheck::Discipline};
  std::int32_t refused = 0;
  std::int32_t otherRefused = 0;
  for (int offerCount = 0; offerCount < 1000; ++offerCount) {
    raising.edit([](PartnerState& state) { state.mood.discipline = 100; });
    refused += raising.partner().hunger().refuses(favorite) ? 1 : 0;
    otherRefused += raising.partner().hunger().refuses(other) ? 1 : 0;
  }
  CHECK(refused > 150);
  CHECK(refused < 250);
  CHECK(otherRefused == 0);
}

TEST_CASE("care.md hunger: the meal clock stands still while the partner is in a care scene") {
  OriginalRuleset original;
  Raising raising(original.rules(), "agu");
  const std::int32_t food = raising.state().hunger.foodLevel;
  // partner.c: partnerTickNormal is the only state that runs tickConditions.
  const CareContext careScene{.partnerNormal = false};
  CHECK_FALSE(has(raising.playUntil(13, 30, careScene), EventKind::BecameHungry));
  CHECK(raising.state().hunger.foodLevel == food);
  CHECK(has(raising.playUntil(19, 0), EventKind::BecameHungry));
}

} // namespace dwe::game::partner
