#include "GymScreen.hpp"

#include <CoreLog.hpp>

#include <format>
#include <utility>

#include "field/FieldFeature.hpp"

namespace dwe::app {
namespace {

std::string_view batchStopReason(GymBatchStop why) {
  switch (why) {
  case GymBatchStop::Cancelled:
    return "the session was cancelled";
  case GymBatchStop::MapChanged:
    return "the map changed";
  case GymBatchStop::PartnerUnfit:
    return "the partner is sulking, injured or sick";
  case GymBatchStop::WalkedAway:
    return "the player walked away from the machine";
  case GymBatchStop::None:
    break;
  }
  return "no reason";
}

using game::gym::CourseRules;

constexpr std::string_view GymChoiceUnknown = "game: gym: no course for choice {} on {}";

} // namespace

GymScreen::GymScreen(const GymScreenDesc& desc) : desc_(desc), course_(desc_), boxes_(desc_) {}

void GymScreen::loadLibrary() {
  core::logDebug("[port:gym] loadTrainingLibrary (map.c:5457)");
  complete_ = false;
}

core::Result<void> GymScreen::startChosen() {
  auto rules = game::gym::readGymRules(desc_.session->rules().store().current());
  if (!rules) {
    return std::unexpected{rules.error()};
  }
  auto choice = desc_.story->state().variable(rules->courseVariable);
  if (!choice) {
    return std::unexpected{choice.error()};
  }
  const std::string& map = desc_.scene->field().terrain().mapId();
  const CourseRules* course = rules->courseOfChoice(map, *choice);
  if (course == nullptr) {
    return core::fail(std::vformat(GymChoiceUnknown, std::make_format_args(*choice, map)));
  }
  core::logDebug("[port:gym] call_routine 7 (script_interp.c:1682): choice {}, course {}", *choice,
                 course->id);
  auto started = start(course->id);
  if (started) {
    batch_.begin(course->id, map);
  }
  return started;
}

void GymScreen::continueBatch(GymBatchMoment moment) {
  if (course_.run() != nullptr) {
    return;
  }
  const game::field::Field& field = desc_.scene->field();
  moment.map = field.terrain().mapId();
  moment.player = {field.actors().host().state().position.x,
                   field.actors().host().state().position.z};
  moment.fieldIdle = moment.fieldIdle && boxes_.closed();
  const int left = batch_.left();
  const bool waited = batch_.waitingForCare();
  const auto course = batch_.next(moment);
  if (left > 0 && batch_.left() == 0 && !course) {
    core::logInfo("gym: the batch stops with {} sessions left: {}", left,
                  batchStopReason(batch_.stopped()));
  }
  if (batch_.waitingForCare() != waited) {
    core::logInfo("gym: the batch {} the partner's needs",
                  batch_.waitingForCare() ? "waits for" : "goes on after");
  }
  if (!course) {
    return;
  }
  core::logInfo("gym: next session of the batch on {}, {} more after it", *course, batch_.left());
  if (auto started = start(*course); !started) {
    core::logWarning("{}", started.error().message);
    batch_.cancel();
  }
}

core::Result<void> GymScreen::start(std::string_view course) {
  if (course_.run() != nullptr || coop_.waiting()) {
    return {};
  }
  auto found = course_.prepare(course);
  if (!found) {
    return std::unexpected{found.error()};
  }
  complete_ = false;
  if (coop_.linked()) {
    coop_.want(found->course, found->withSlots);
    return {};
  }
  course_.launch(found->course, found->withSlots, 0);
  return {};
}

bool GymScreen::takeComplete() {
  return std::exchange(complete_, false);
}

std::string GymScreen::courseId() const {
  return course_.run() != nullptr ? course_.run()->course().id : std::string{};
}

void GymScreen::tick(double seconds, const game::field::FieldInput& intent) {
  follow(coop_.follow(course_));
  if (course_.run() != nullptr) {
    const GymCourseTick told = course_.tick(seconds, intent);
    if (told.cancelledEarly) {
      batch_.cancel();
    }
    if (told.awarded) {
      boxes_.publishRecord(*course_.run());
    }
    coop_.tellPhase(*course_.run());
  }
  boxes_.tick(seconds, course_.run());
  if (course_.takeFinished()) {
    complete_ = true;
    coop_.idle();
  }
}

void GymScreen::follow(GymGateOutcome outcome) {
  if (outcome == GymGateOutcome::Ended) {
    batch_.cancel();
  }
  if (outcome == GymGateOutcome::Ended || outcome == GymGateOutcome::Failed) {
    complete_ = true;
  }
}

} // namespace dwe::app
