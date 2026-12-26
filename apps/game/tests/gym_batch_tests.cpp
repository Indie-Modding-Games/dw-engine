// Batch training: a course the story starts runs several sessions in a row
// (apps/docs/modules/apps/game.md, «Gym sessions»).

#include <doctest/doctest.h>

#include <initializer_list>
#include <optional>
#include <string>
#include <string_view>

#include "gym_batch.hpp"

namespace dwe::app {
namespace {

using game::partner::Condition;

constexpr std::string_view Course = "speed";
constexpr std::string_view Map = "gym-map";

GymBatchMoment idle() {
  return {.fieldIdle = true, .conditions = {}, .map = Map};
}

GymBatchMoment showing(std::initializer_list<Condition> conditions) {
  GymBatchMoment moment = idle();
  moment.seconds = GymBatchSettleSeconds;
  for (const Condition condition : conditions) {
    moment.conditions.set(condition);
  }
  return moment;
}

// Frames of a hungry partner with or without a notice over the field, until the batch asks; the
// seconds it took, or the whole time given when it never did.
double secondsToAsk(GymBatch& batch, bool noticeShown, double limit) {
  constexpr double Frame = 1.0 / 60.0;
  GymBatchMoment moment = showing({Condition::Hungry});
  moment.noticeShown = noticeShown;
  moment.seconds = Frame;
  double waited = 0.0;
  while (waited < limit && batch.asks().none()) {
    CHECK_FALSE(batch.next(moment).has_value());
    waited += Frame;
  }
  return waited;
}

} // namespace

TEST_CASE("at the original's one session a course never starts again") {
  GymBatch batch;
  batch.begin(Course, Map);
  CHECK(batch.left() == 0);
  CHECK_FALSE(batch.next(idle()).has_value());
}

TEST_CASE("a batch runs its course again each time the field is idle, as many times as asked") {
  GymBatch batch;
  batch.setSessions(3);
  batch.begin(Course, Map);
  CHECK(batch.left() == 2);
  CHECK(batch.next(idle()) == std::optional<std::string>{Course});
  CHECK(batch.next(idle()) == std::optional<std::string>{Course});
  CHECK_FALSE(batch.next(idle()).has_value());
}

TEST_CASE("a batch waits while something holds the field") {
  GymBatch batch;
  batch.setSessions(2);
  batch.begin(Course, Map);
  GymBatchMoment busy = idle();
  busy.fieldIdle = false;
  CHECK_FALSE(batch.next(busy).has_value());
  CHECK(batch.left() == 1);
  CHECK(batch.next(idle()) == std::optional<std::string>{Course});
}

TEST_CASE("a need between two sessions is asked about once, and training on finishes the batch") {
  GymBatch batch;
  batch.setSessions(4);
  batch.begin(Course, Map);
  const GymBatchMoment hungry = showing({Condition::Hungry});
  CHECK_FALSE(batch.next(hungry).has_value());
  CHECK(batch.asks().only(Condition::Hungry));
  CHECK(batch.count().done == 1);
  CHECK(batch.count().total == 4);
  // Nothing starts under the question.
  CHECK_FALSE(batch.next(hungry).has_value());
  CHECK(batch.left() == 3);
  batch.answer(true);
  CHECK(batch.next(hungry) == std::optional<std::string>{Course});
  // The same need is not asked about again; another one is, alone.
  CHECK(batch.next(hungry) == std::optional<std::string>{Course});
  const GymBatchMoment both = showing({Condition::Hungry, Condition::NeedsToilet});
  CHECK_FALSE(batch.next(both).has_value());
  CHECK(batch.asks().only(Condition::NeedsToilet));
  batch.answer(true);
  CHECK(batch.next(both) == std::optional<std::string>{Course});
  CHECK(batch.count().done == 4);
  CHECK(batch.stopped() == GymBatchStop::None);
  // The next batch asks again.
  batch.begin(Course, Map);
  CHECK_FALSE(batch.next(hungry).has_value());
  CHECK(batch.asks().only(Condition::Hungry));
}

TEST_CASE("the question waits for a free field, and seeing to the partner first ends the batch") {
  GymBatch batch;
  batch.setSessions(3);
  batch.begin(Course, Map);
  GymBatchMoment busy = showing({Condition::Sleepy, Condition::Hungry});
  busy.fieldIdle = false;
  CHECK_FALSE(batch.next(busy).has_value());
  CHECK(batch.asks().none());
  CHECK_FALSE(batch.next(showing({Condition::Sleepy, Condition::Hungry})).has_value());
  CHECK(batch.asks().has(Condition::Sleepy));
  CHECK(batch.asks().has(Condition::Hungry));
  batch.answer(false);
  CHECK(batch.asks().none());
  CHECK(batch.stopped() == GymBatchStop::PartnerFirst);
  CHECK_FALSE(batch.next(idle()).has_value());
}

TEST_CASE(
    "the question waits for the notice of the first pile, which comes up once the field is free") {
  constexpr double OneTick = 1.0 / 30.0;
  constexpr double Notice = 3.5;
  GymBatch batch;
  batch.setSessions(3);
  batch.begin(Course, Map);
  secondsToAsk(batch, false, OneTick);
  CHECK(batch.asks().none());
  secondsToAsk(batch, true, Notice);
  CHECK(batch.asks().none());
  CHECK(secondsToAsk(batch, false, 1.0) < OneTick);
  CHECK(batch.asks().only(Condition::Hungry));
}

TEST_CASE("a chain of notices does not hold the question back for ever, nor a stop at all") {
  GymBatch batch;
  batch.setSessions(3);
  batch.begin(Course, Map);
  CHECK(secondsToAsk(batch, true, 60.0) == doctest::Approx(GymBatchNoticeSeconds).epsilon(0.02));
  CHECK(batch.asks().only(Condition::Hungry));

  batch.begin(Course, Map);
  GymBatchMoment tired = showing({Condition::Tired});
  tired.noticeShown = true;
  tired.seconds = 0.0;
  CHECK_FALSE(batch.next(tired).has_value());
  CHECK(batch.stopped() == GymBatchStop::PartnerUnfit);
}

TEST_CASE("a batch that asks stops on another map") {
  GymBatch batch;
  batch.setSessions(5);
  batch.begin(Course, Map);
  GymBatchMoment needs = showing({Condition::NeedsToilet});
  CHECK_FALSE(batch.next(needs).has_value());
  needs.map = "town";
  CHECK_FALSE(batch.next(needs).has_value());
  CHECK(batch.stopped() == GymBatchStop::MapChanged);
  CHECK(batch.asks().none());
  CHECK_FALSE(batch.next(idle()).has_value());
}

TEST_CASE("a partner that cannot train ends a batch, which knows how many sessions it ran") {
  for (const Condition state :
       {Condition::Tired, Condition::Sulking, Condition::Injured, Condition::Sick}) {
    GymBatch batch;
    batch.setSessions(5);
    batch.begin(Course, Map);
    CHECK(batch.next(idle()) == std::optional<std::string>{Course});
    // Even with a need the player could answer for.
    CHECK_FALSE(batch.next(showing({state, Condition::Hungry})).has_value());
    CHECK(batch.stopped() == GymBatchStop::PartnerUnfit);
    CHECK(batch.asks().none());
    CHECK(gymBatchUnfit(showing({state, Condition::Hungry}).conditions).only(state));
    CHECK(batch.count().done == 2);
    CHECK(batch.count().total == 5);
    CHECK_FALSE(batch.next(idle()).has_value());
  }
}

TEST_CASE("a cancel or a walk away stops a batch for good") {
  GymBatch batch;
  batch.setSessions(5);

  batch.begin(Course, Map);
  batch.cancel();
  CHECK(batch.stopped() == GymBatchStop::Cancelled);
  CHECK_FALSE(batch.next(idle()).has_value());

  // Where the player stands after a session is the mark; a step past the leash ends the batch.
  batch.begin(Course, Map);
  CHECK(batch.stopped() == GymBatchStop::None);
  GymBatchMoment busy = idle();
  busy.fieldIdle = false;
  CHECK_FALSE(batch.next(busy).has_value());
  GymBatchMoment near = busy;
  near.player = {GymBatchLeash - 1.0F, 0.0F};
  CHECK_FALSE(batch.next(near).has_value());
  CHECK(batch.left() == 4);
  GymBatchMoment far = busy;
  far.player = {GymBatchLeash + 1.0F, 0.0F};
  CHECK_FALSE(batch.next(far).has_value());
  CHECK(batch.stopped() == GymBatchStop::WalkedAway);
  CHECK_FALSE(batch.next(idle()).has_value());
}

TEST_CASE("each session marks again where the player stands") {
  GymBatch batch;
  batch.setSessions(3);
  batch.begin(Course, Map);
  CHECK(batch.next(idle()) == std::optional<std::string>{Course});
  // The next session left the player somewhere else: that is the new mark.
  GymBatchMoment moved = idle();
  moved.player = {2000.0F, 0.0F};
  CHECK(batch.next(moved) == std::optional<std::string>{Course});
}

TEST_CASE("the number of sessions stays between one and five") {
  GymBatch batch;
  batch.setSessions(0);
  CHECK(batch.sessions() == GymSessionsMin);
  batch.setSessions(9);
  CHECK(batch.sessions() == GymSessionsMax);
}

} // namespace dwe::app
