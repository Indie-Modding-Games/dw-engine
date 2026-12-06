
#include <optional>

#include "course/CourseSteps.hpp"

namespace dwe::game::gym::steps {

// trn2_def_map108.c: TRN2_tickDefenseTrainingMap108: the partner stands guard while the scenery's
// sprites play, and takes a hit every few frames.
void defensePulseFrame(CourseSteps& run, GymPorts& ports, const DefensePulseCourse& defense,
                       const GymInput& input) {
  switch (run.state) {
  case 0:
    begin(run, ports);
    setState(run, 1);
    break;
  case 1:
    // The walk clip goes on until the first hit.
    if (arrived(run, ports)) {
      ports.face(Actor::Partner, defense.facing);
      ports.showObjects(defense.hidden, false);
      ports.showObjects(defense.shown, true);
      ports.restartObjects(defense.shown);
      run.regs.step = 0;
      setState(run, 2);
      startSpin(run);
    }
    break;
  case 2:
    ++run.regs.counter;
    if (++run.regs.step == defense.hitAfterFrames) {
      ports.animate(Actor::Partner, defense.workAnimation);
      particles(ports, defense.particles);
      ports.playSound(run.gym->soundSlot, defense.hitSound);
      run.regs.step = 0;
      setState(run, 3);
    }
    break;
  case 3:
    // Only this state looks at cancel and the session's end.
    if (++run.regs.step >= defense.recoverFrames) {
      ports.restartObjects(defense.shown);
      run.regs.step = 0;
      setState(run, 2);
    }
    if (input.cancel || input.cancelHeld) {
      run.regs.counter = run.course->cycleFrames;
    }
    ++run.regs.counter;
    if (sessionOverCounted(run)) {
      ports.showObjects(defense.hidden, true);
      ports.showObjects(defense.shown, false);
      closeSession(run, ports);
      returnCamera(run, ports);
      playEndSound(run, ports);
      setState(run, 4);
    }
    break;
  case 4:
    restOnceCounted(run, 5);
    break;
  case 5:
    if (rested(run)) {
      ports.lookAt(Actor::Partner, Actor::Tamer);
      startWalking(run, ports, 6);
    }
    break;
  case 6:
    if (backAtTamer(ports)) {
      finish(run, ports);
    }
    break;
  default:
    break;
  }
}

namespace {

// Down until its row reaches the limit, then the hit.
void dropFrame(CourseSteps& run, GymPorts& ports, const DefenseDropCourse& defense) {
  ++run.regs.counter;
  // moveMapObjectsWithLimit(.., 0, drop, 0, untilRow): down until its row reaches the limit.
  ports.moveObjects(defense.falling, ObjectMove{.x = 0, .y = defense.drop});
  const std::optional<std::int32_t> row = ports.objectRow(defense.falling.first);
  if (!row || *row >= defense.untilRow) {
    particles(ports, defense.particles);
    ports.showObjects(defense.falling, false);
    ports.showObjects(defense.hit, true);
    ports.restartObjects(defense.hit);
    run.regs.step = 0;
    ports.playSound(run.gym->soundSlot, defense.hitSound);
    setState(run, 3);
  }
}

void takeHitFrame(CourseSteps& run, GymPorts& ports, const DefenseDropCourse& defense,
                  const GymInput& input) {
  // The partner takes the hit where it stands (animFlag 2), until its guard clip starts again.
  ports.holdInPlace(Actor::Partner, true);
  if (++run.regs.step >= defense.recoverFrames) {
    ports.lookAt(Actor::Partner, Actor::Tamer);
    ports.animate(Actor::Partner, defense.workAnimation);
    ports.restoreObjects(defense.falling);
    ports.storeObjects(defense.falling);
    ports.showObjects(defense.falling, true);
    ports.showObjects(defense.hit, false);
    setState(run, 2);
  }
  if (input.cancel || input.cancelHeld) {
    run.regs.counter = run.course->cycleFrames;
  }
  if (sessionOverCounted(run)) {
    closeSession(run, ports);
    returnCamera(run, ports);
    playEndSound(run, ports);
    setState(run, 4);
  }
}

} // namespace

// trn2_def_map99.c: TRN2_tickDefenseTrainingMap99: something drops onto the partner, who faces
// the tamer on guard; only the falling frames count towards the session.
void defenseDropFrame(CourseSteps& run, GymPorts& ports, const DefenseDropCourse& defense,
                      const GymInput& input) {
  switch (run.state) {
  case 0:
    ports.storeObjects(defense.falling);
    begin(run, ports);
    setState(run, 1);
    break;
  case 1:
    if (arrived(run, ports)) {
      ports.lookAt(Actor::Partner, Actor::Tamer);
      ports.animate(Actor::Partner, defense.workAnimation);
      ports.showObjects(defense.falling, true);
      run.regs.step = 0;
      setState(run, 2);
      startSpin(run);
    }
    break;
  case 2:
    dropFrame(run, ports, defense);
    break;
  case 3:
    takeHitFrame(run, ports, defense, input);
    break;
  case 4:
    if (restOnceCounted(run, 5)) {
      ports.showObjects(defense.falling, false);
      ports.showObjects(defense.hit, false);
    }
    break;
  case 5:
    if (rested(run)) {
      ports.lookAt(Actor::Partner, Actor::Tamer);
      startWalking(run, ports, 6);
    }
    break;
  case 6:
    if (backAtTamer(ports)) {
      ports.restoreObjects(defense.falling);
      finish(run, ports);
    }
    break;
  default:
    break;
  }
}

// trn2_reward.c: TRN2_tickSpeedTraining: the partner runs in place on the treadmill.
void treadmillFrame(CourseSteps& run, GymPorts& ports, const TreadmillCourse& treadmill,
                    const GymInput& input) {
  switch (run.state) {
  case 0:
    begin(run, ports);
    setState(run, 1);
    break;
  case 1:
    if (ports.walk(Actor::Partner, treadmill.waypoint)) {
      run.loop = ports.loopSound(run.gym->soundSlot, treadmill.loopSound);
      ports.showObjects(treadmill.shown, true);
      setState(run, 2);
    }
    break;
  case 2:
    if (arrived(run, ports)) {
      ports.face(Actor::Partner, treadmill.facing);
      ports.animate(Actor::Partner, treadmill.runAnimation);
      setState(run, 3);
      startSpin(run);
    }
    break;
  case 3:
    // The run clip plays without carrying the partner (animFlag 2): it runs in place.
    ports.holdInPlace(Actor::Partner, true);
    ++run.regs.counter;
    if (!sessionOver(run, input)) {
      break;
    }
    ports.showObjects(treadmill.shown, false);
    closeSession(run, ports);
    playEndSound(run, ports);
    stopLoop(run, ports);
    returnCamera(run, ports);
    setState(run, 4);
    break;
  case 4:
    restOnceCounted(run, 5);
    break;
  case 5:
    if (rested(run)) {
      startWalking(run, ports, 6);
    }
    break;
  case 6:
    if (ports.walk(Actor::Partner, treadmill.leaveSpot)) {
      finish(run, ports);
    }
    break;
  default:
    break;
  }
}

} // namespace dwe::game::gym::steps
