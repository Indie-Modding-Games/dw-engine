#include "GymCourse.hpp"

#include <format>
#include <string>
#include <utility>

#include "field/FieldFeature.hpp"

namespace dwe::app {
namespace {

constexpr std::string_view GymCourseUnknown = "game: gym: no course {} on {}";

} // namespace

GymCourse::GymCourse(const GymScreenDesc& desc)
    : desc_(&desc), ports_(std::make_unique<GymPorts>(desc, rules_, notices_)) {}

GymCourse::~GymCourse() {
  ports_->stopHeldSounds();
}

core::Result<GymStart> GymCourse::prepare(std::string_view course) {
  auto rules = game::gym::readGymRules(desc_->session->rules().store().current());
  if (!rules) {
    return std::unexpected{rules.error()};
  }
  rules_ = std::move(*rules);
  // TRN_setup*Training and TRN2_setup*Training: each training map has its own courses; off them
  // no course starts. Rather than leave the story waiting forever, the course fails and the story
  // goes on.
  const std::string& map = desc_->scene->field().terrain().mapId();
  const game::gym::CourseRules* found = rules_.findCourse(map, course);
  if (found == nullptr) {
    return core::fail(std::vformat(GymCourseUnknown, std::make_format_args(course, map)));
  }
  // TRN_setup*Training: readPStat(0xf6) == 1 puts the roulette over the course.
  auto slots = desc_->story->state().variable(rules_.slotVariable);
  if (!slots) {
    return std::unexpected{slots.error()};
  }
  return GymStart{.course = found->id, .withSlots = *slots == 1};
}

bool GymCourse::launch(std::string_view course, bool withSlots, std::uint8_t spot) {
  const game::gym::CourseRules* found =
      rules_.findCourse(desc_->scene->field().terrain().mapId(), course);
  if (found == nullptr) {
    return false;
  }
  ports_->setSpot(spot);
  notices_.clear();
  presses_.recordPublished = false;
  run_ = std::make_unique<game::gym::CourseRun>(rules_, *found, withSlots);
  return true;
}

void GymCourse::pressCancel(bool pressed, bool held) {
  presses_.cancelPressed = pressed;
  presses_.cancelHeld = held;
}

GymCourseTick GymCourse::tick(double seconds, const game::field::FieldInput& intent) {
  if (run_ == nullptr) {
    return {};
  }
  const double framesPerSecond = desc_->session->clock().rules().framesPerSecond;
  const bool pressed = intent.cancelTarget || std::exchange(presses_.cancelPressed, false);
  // A cancel before the award ends the session early, and the batch with it; one that skips the
  // stats' count does not.
  const GymCourseTick told{.cancelledEarly = pressed && !run_->record().award.has_value()};
  run_->tick(*ports_, seconds, 1.0 / framesPerSecond,
             {.confirm = intent.confirm,
              .cancel = pressed,
              .cancelHeld = pressed || std::exchange(presses_.cancelHeld, false)});
  return {.cancelledEarly = told.cancelledEarly,
          .awarded =
              run_->record().award.has_value() && !std::exchange(presses_.recordPublished, true)};
}

bool GymCourse::takeFinished() {
  if (run_ == nullptr || !run_->finished()) {
    return false;
  }
  run_.reset();
  return true;
}

void GymCourse::abort() {
  ports_->setTraining(false);
  ports_->stopHeldSounds();
  run_.reset();
}

} // namespace dwe::app
