#include "LoopCarer.hpp"

#include <BattleCombatant.hpp>
#include <InventoryAdapter.hpp>
#include <ItemTable.hpp>
#include <Partner.hpp>
#include <SessionActivities.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <cstddef>
#include <optional>
#include <string>
#include <utility>

namespace dwe::sim::looptest {
namespace {

// A bound on one battle, far above any real one: a battle still going after it fails the test.
constexpr std::int64_t BattleFrameBound = 20LL * 60 * 30;
// The battles the loop fights at least, whatever the aimed form asks for.
constexpr std::int32_t LoopBattles = 2;
// The carer puts the food and the medicines it gives in the bag a stack at a time.
constexpr std::int32_t ItemStack = 10;

} // namespace

bool hasEvent(const std::vector<partner::PartnerEvent>& events, partner::EventKind kind) {
  return std::ranges::any_of(
      events, [kind](const partner::PartnerEvent& event) { return event.kind == kind; });
}

game::inventory::UseOutcome CheckedCare::give(std::string_view id) {
  const std::optional<assets::ItemHandle> handle = game_->inventory->items().handleOf(id);
  if (!handle) {
    FAIL("no item ", id);
    return game::inventory::UseOutcome::NotInBag;
  }
  const assets::ItemHandle item = *handle;
  if (game_->inventory->inventory().countOf(item) == 0) {
    static_cast<void>(game_->inventory->inventory().add(item, ItemStack));
  }
  const auto used = game_->inventory->parts().partnerUse.use(*session_, item);
  REQUIRE_MESSAGE(used.has_value(), errorOf(used));
  return used->outcome;
}

void CheckedCare::cure(partner::Condition condition, std::string_view medicine) {
  // The partner may refuse it; the carer tries again next turn.
  if (give(medicine) == game::inventory::UseOutcome::Used) {
    CHECK_FALSE(session_->partner().state().conditions.has(condition));
    ++tally_.cures;
  }
}

void CheckedCare::feed() {
  const partner::PartnerState before = session_->partner().state();
  const std::optional<std::string>& food = session_->partner().species().favoriteFood;
  REQUIRE(food.has_value());
  const assets::ItemEntry* item = game_->inventory->items().find(food.value_or(std::string{}));
  REQUIRE(item != nullptr);
  REQUIRE(give(item->id) == game::inventory::UseOutcome::Used);
  const partner::PartnerState& after = session_->partner().state();
  // A meal fills the partner up (partner_impl.c: partnerHandleFoodFeed).
  CHECK(after.hunger.energy > before.hunger.energy);
  ++tally_.meals;
}

void CheckedCare::useToilet() {
  session_->care().useToilet();
  const partner::PartnerState& after = session_->partner().state();
  CHECK_FALSE(after.conditions.has(partner::Condition::NeedsToilet));
  CHECK(hasEvent(session_->care().takePartnerEvents(), partner::EventKind::UsedToilet));
  ++tally_.toilets;
}

void CheckedCare::sleep() {
  const std::int64_t before = session_->clock().elapsedFrames();
  const auto slept = session_->activities().sleep({});
  REQUIRE_MESSAGE(slept.has_value(), errorOf(slept));
  // Sleeping moves the clock to the wake hour and wakes the partner (partner_impl.c:
  // handleSleep).
  CHECK(session_->clock().elapsedFrames() > before);
  CHECK(hasEvent(session_->care().takePartnerEvents(), partner::EventKind::Slept));
  CHECK_FALSE(session_->partner().state().conditions.has(partner::Condition::Sleepy));
  ++tally_.sleeps;
}

void CheckedCare::train(const Course& course, partner::Stat stat) {
  const partner::PartnerState before = session_->partner().state();
  const auto trained =
      session_->activities().train({.place = course.place, .course = course.course->id});
  REQUIRE_MESSAGE(trained.has_value(), errorOf(trained));
  const partner::PartnerState& after = session_->partner().state();
  // A session raises the trained stat by what it gave and tires the partner (trn_reward.c).
  CHECK(trained->gains[stat] > 0);
  CHECK(after.stats.base[stat] == before.stats.base[stat] + trained->gains[stat]);
  CHECK(after.mood.tiredness > before.mood.tiredness);
  ++tally_.trainings;
}

void CheckedCare::scold() {
  const partner::PartnerState before = session_->partner().state();
  session_->care().scold();
  const partner::PartnerState& after = session_->partner().state();
  // A scold raises the discipline and costs happiness (partner_impl.c: handlePraiseScold).
  CHECK(after.mood.discipline > before.mood.discipline);
  CHECK(after.mood.happiness < before.mood.happiness);
  ++tally_.scolds;
}

void CheckedCare::fight(const session::BattleRequest& battle) {
  const partner::PartnerState before = session_->partner().state();
  auto fightNow = game_->battle->start(*session_, battle);
  REQUIRE_MESSAGE(fightNow.has_value(), errorOf(fightNow));
  while (!fightNow->finished() && fightNow->state().frame < BattleFrameBound) {
    fightNow->step();
  }
  const std::optional<game::battle::BattleResult>& ended = fightNow->result();
  REQUIRE(ended.has_value());
  const game::battle::BattleResult result = ended.value_or(game::battle::BattleResult{});
  const auto aftermath = game_->battle->finish(*session_, result);
  REQUIRE_MESSAGE(aftermath.has_value(), errorOf(aftermath));
  REQUIRE_FALSE(hasEvent(session_->care().takePartnerEvents(), partner::EventKind::Died));
  const partner::PartnerState& after = session_->partner().state();
  // The battle's result is the partner's (battle_ui.c: battleStatsGainsAndDrops, tamer.c:
  // startBattle): the stat raises as the partner took them and HP of the end; a victory counts
  // for the evolution, a defeat costs lives.
  for (const partner::Stat stat : partner::AllStats) {
    CHECK(after.stats.base[stat] == before.stats.base[stat] + aftermath->statGains[stat]);
  }
  CHECK(after.stats.currentHp == std::min(result.partnerHp, after.stats.base[partner::Stat::Hp]));
  if (result.outcome == game::battle::Outcome::Victory) {
    CHECK(after.evolution.battles > before.evolution.battles);
    CHECK(std::ranges::any_of(aftermath->statGains.values,
                              [](std::int32_t gain) { return gain > 0; }));
    ++tally_.victories;
  } else if (result.outcome == game::battle::Outcome::Defeat) {
    CHECK(after.life.lives == before.life.lives - result.livesLost);
  }
  ++tally_.battles;
}

LoopCarer::LoopCarer(HeadlessGame& game, const AimedForm& aim, Course course,
                     session::BattleRequest battle, Medicines medicines)
    : session_(game.session.get()), startSpecies_(game.session->partner().state().species),
      aim_(aim), course_(std::move(course)), battle_(std::move(battle)),
      medicines_(std::move(medicines)), care_(game) {}

void LoopCarer::turn(double seconds) {
  session_->tick(seconds);
  const auto events = session_->care().takePartnerEvents();
  // Good care keeps the partner alive: a death would start the loop again from a reborn baby.
  REQUIRE_FALSE(hasEvent(events, partner::EventKind::Died));
  partner::Partner& raised = session_->partner();
  // Once it evolved the carer only watches.
  if (raised.state().species != startSpecies_) {
    return;
  }
  const partner::Conditions& conditions = raised.state().conditions;
  if (conditions.has(partner::Condition::Sick)) {
    care_.cure(partner::Condition::Sick, medicines_.sickness);
  } else if (conditions.has(partner::Condition::Injured)) {
    care_.cure(partner::Condition::Injured, medicines_.injury);
  } else if (conditions.has(partner::Condition::Hungry)) {
    care_.feed();
  } else if (conditions.has(partner::Condition::NeedsToilet)) {
    care_.useToilet();
  } else if (raised.rest().canSleep()) {
    care_.sleep();
  } else if (wantsTraining()) {
    care_.train(course_, aim_.stat);
  } else if (wantsDiscipline()) {
    care_.scold();
  } else if (wantsBattle()) {
    care_.fight(battle_);
  }
}

bool LoopCarer::wantsTraining() const {
  const partner::PartnerState& state = session_->partner().state();
  const std::int32_t minimum =
      minimumsOf(*aim_.requirement).at(static_cast<std::size_t>(aim_.stat));
  const std::int32_t overwork = session_->rules().partnerRules().training.overworkTiredness;
  return state.stats.base[aim_.stat] < minimum &&
         state.mood.tiredness + course_.course->tiredness < overwork;
}

bool LoopCarer::wantsDiscipline() const {
  const std::int32_t goal = aim_.requirement->discipline;
  return goal != evolution::NoRequirement && session_->partner().state().mood.discipline < goal;
}

bool LoopCarer::wantsBattle() const {
  const partner::PartnerState& state = session_->partner().state();
  const evolution::Requirement& requirement = *aim_.requirement;
  const bool asksBattles =
      requirement.battles != evolution::NoRequirement && !requirement.battlesAreMaximum;
  const std::int32_t goal = asksBattles ? std::max(requirement.battles, LoopBattles) : LoopBattles;
  const std::int32_t overwork = session_->rules().partnerRules().training.overworkTiredness;
  return care_.tally().battles < goal && state.mood.tiredness < overwork &&
         !state.conditions.has(partner::Condition::Injured);
}

} // namespace dwe::sim::looptest
