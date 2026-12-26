#include "gym_batch.hpp"

#include <glm/geometric.hpp>

#include <algorithm>
#include <initializer_list>

namespace dwe::app {
namespace {

using game::partner::Condition;
using game::partner::Conditions;

Conditions among(const Conditions& shown, std::initializer_list<Condition> wanted) {
  Conditions found;
  for (const Condition condition : wanted) {
    if (shown.has(condition)) {
      found.set(condition);
    }
  }
  return found;
}

} // namespace

Conditions gymBatchNeeds(const Conditions& shown) {
  return among(shown, {Condition::Hungry, Condition::NeedsToilet, Condition::Sleepy});
}

Conditions gymBatchUnfit(const Conditions& shown) {
  return among(shown, {Condition::Tired, Condition::Sulking, Condition::Injured, Condition::Sick});
}

void GymBatch::setSessions(int sessions) {
  sessions_ = std::clamp(sessions, GymSessionsMin, GymSessionsMax);
}

void GymBatch::begin(std::string_view course, std::string_view map) {
  course_ = course;
  map_ = map;
  left_ = sessions_ - 1;
  count_ = {.done = 1, .total = sessions_};
  anchor_.reset();
  question_ = {};
  stopped_ = GymBatchStop::None;
}

void GymBatch::stop(GymBatchStop why) {
  if (left_ > 0) {
    stopped_ = why;
  }
  left_ = 0;
  question_.asks.clearAll();
}

void GymBatch::answer(bool trainOn) {
  if (question_.asks.none()) {
    return;
  }
  if (!trainOn) {
    stop(GymBatchStop::PartnerFirst);
    return;
  }
  for (const Condition need : {Condition::Hungry, Condition::NeedsToilet, Condition::Sleepy}) {
    if (question_.asks.has(need)) {
      question_.allowed.set(need);
    }
  }
  question_.asks.clearAll();
}

std::optional<std::string> GymBatch::next(const GymBatchMoment& moment) {
  if (left_ == 0) {
    return std::nullopt;
  }
  if (moment.map != map_) {
    stop(GymBatchStop::MapChanged);
    return std::nullopt;
  }
  if (!anchor_) {
    anchor_ = moment.player;
  } else if (glm::distance(*anchor_, moment.player) > GymBatchLeash) {
    stop(GymBatchStop::WalkedAway);
    return std::nullopt;
  }
  if (!moment.fieldIdle || !question_.asks.none()) {
    question_.waited = 0.0;
    return std::nullopt;
  }
  if (!gymBatchUnfit(moment.conditions).none()) {
    stop(GymBatchStop::PartnerUnfit);
    return std::nullopt;
  }
  Conditions needs = gymBatchNeeds(moment.conditions);
  for (const Condition need : {Condition::Hungry, Condition::NeedsToilet, Condition::Sleepy}) {
    if (question_.allowed.has(need)) {
      needs.clear(need);
    }
  }
  if (!needs.none()) {
    question_.waited += moment.seconds;
    if (question_.waited >= (moment.noticeShown ? GymBatchNoticeSeconds : GymBatchSettleSeconds)) {
      question_.asks = needs;
    }
    return std::nullopt;
  }
  --left_;
  ++count_.done;
  anchor_.reset();
  question_.waited = 0.0;
  return course_;
}

} // namespace dwe::app
