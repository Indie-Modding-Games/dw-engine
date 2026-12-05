#include "course/CourseSteps.hpp"

#include <CoreLog.hpp>

#include <algorithm>
#include <cstdint>
#include <optional>
#include <variant>
#include <vector>

namespace dwe::game::gym::steps {

CourseSteps::CourseSteps(const GymRules& rules, const CourseRules& courseRules, bool withSlots)
    : gym(&rules), course(&courseRules), hud(withSlots) {}

void setState(CourseSteps& run, std::int32_t state) {
  run.state = state;
  core::logDebug("[port:gym] TRN_tick*Training (src/trn): course {}, state {}", run.course->id,
                 state);
}

void begin(CourseSteps& run, GymPorts& ports) {
  ports.setTraining(true);
  // tamerSetState(8) (tamerTickTraining, state 0): the player stands and watches, except at the
  // brains course, which leads the player itself (tamerSetState(-1)).
  run.watching = !std::holds_alternative<BrainCourse>(run.course->detail);
  if (run.watching) {
    ports.animate(Actor::Tamer, run.gym->watchAnimation);
  }
  ports.animate(Actor::Partner, run.course->walkAnimation);
  ports.moveCamera(run.course->spot, run.course->cameraSpeed);
  if (run.course->startSound) {
    ports.playSound(run.gym->soundSlot, *run.course->startSound);
  }
  run.regs.counter = 0;
  run.hud.startSlots(ports, run.gym->slots, run.course->slotSymbol);
}

void startSpin(CourseSteps& run) {
  run.recorder.arrive();
  run.hud.startSpin();
}

void award(CourseSteps& run, GymPorts& ports) {
  run.recorder.award(run.hud.award(ports, run.gym->count, *run.course));
  core::logDebug("[port:gym] TRN_award*TrainingGains (trn_reward.c): course {}", run.course->id);
}

bool sessionOver(const CourseSteps& run, const GymInput& input) {
  if (run.hud.withSlots()) {
    return run.hud.decided();
  }
  return run.regs.counter >= run.course->cycleFrames || input.cancel || input.cancelHeld;
}

bool sessionOverCounted(const CourseSteps& run) {
  if (run.hud.withSlots()) {
    return run.hud.decided();
  }
  return run.regs.counter >= run.course->cycleFrames;
}

bool counted(const CourseSteps& run) {
  return run.hud.counted();
}

bool rested(CourseSteps& run) {
  return ++run.regs.rest >= run.course->restFrames;
}

void finish(CourseSteps& run, GymPorts& ports) {
  // TRN_applyBaseStats (TRN2_applyBaseStats, the same) and TRN_closeUIBox: the session already gave
  // the gains, with the caps the box counts up to.
  ports.setTraining(false);
  run.watching = false;
  stopLoop(run, ports);
  ports.removeClouds();
  run.hud.closeStats();
  run.regs.counter = 0;
  run.finished = true;
  core::logDebug("[port:gym] TRAINING_COMPLETE: course {}", run.course->id);
}

void stopLoop(CourseSteps& run, GymPorts& ports) {
  if (run.loop) {
    ports.stopSound(*run.loop);
    run.loop.reset();
  }
}

void placePartner(CourseSteps& run, GymPorts& ports, Axis axis, std::int32_t value) {
  ports.placePartner(axis, value);
  run.recorder.jump();
}

bool arrived(const CourseSteps& run, GymPorts& ports) {
  return ports.walk(Actor::Partner, run.course->spot);
}

bool backAtTamer(GymPorts& ports) {
  return ports.walk(Actor::Partner, std::nullopt);
}

void closeSession(CourseSteps& run, GymPorts& ports) {
  award(run, ports);
  ports.animate(Actor::Partner, run.course->doneAnimation);
}

void playEndSound(const CourseSteps& run, GymPorts& ports) {
  ports.playSound(run.gym->soundSlot, run.course->endSound);
}

void returnCamera(const CourseSteps& run, GymPorts& ports) {
  ports.moveCamera(std::nullopt, run.course->cameraSpeed);
}

bool restOnceCounted(CourseSteps& run, std::int32_t next) {
  if (!counted(run)) {
    return false;
  }
  run.regs.rest = 0;
  setState(run, next);
  return true;
}

void startWalking(CourseSteps& run, GymPorts& ports, std::int32_t next) {
  ports.animate(Actor::Partner, run.course->walkAnimation);
  setState(run, next);
}

void particles(GymPorts& ports, const std::vector<Point3>& points) {
  for (const Point3& point : points) {
    ports.addParticle(point);
  }
}

void cloudLine(const CourseSteps& run, GymPorts& ports, const CloudLine& line) {
  // trn_reward.c: TRN_createCloudFXLine.
  const auto* hp = std::get_if<HpCourse>(&run.course->detail);
  const std::int32_t counter = run.regs.counter;
  if (hp == nullptr || counter % line.everyFrames != 0) {
    return;
  }
  const std::int32_t reached = std::min(counter, run.course->cycleFrames);
  const std::int32_t drift = (reached / hp->beatFrames) * line.everyFrames;
  Point at = line.start;
  for (std::int32_t i = 0; i < line.count; ++i) {
    const std::int32_t scatter = ports.randomBelow(run.gym->cloudScatter);
    ports.addCloud(Point{.x = at.x + drift - scatter, .z = at.z + drift - scatter});
    at.x += line.step.x;
    at.z += line.step.z;
  }
}

bool moveObjectsTo(CourseSteps& run, GymPorts& ports, const ObjectGroup& group, std::int32_t dx,
                   std::int32_t limit) {
  ports.moveObjects(group, ObjectMove{.x = dx, .y = 0});
  run.regs.shift += dx;
  return dx > 0 ? run.regs.shift >= limit : run.regs.shift <= limit;
}

} // namespace dwe::game::gym::steps
