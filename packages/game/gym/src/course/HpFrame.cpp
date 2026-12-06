#include <cstdint>
#include <optional>

#include "course/CourseSteps.hpp"

namespace dwe::game::gym::steps {

// trn_hp.c: TRN_tickHpTraining.
void hpFrame(CourseSteps& run, GymPorts& ports, const HpCourse& hp, const GymInput& input) {
  switch (run.state) {
  case 0:
    ports.storeObjects(hp.objects);
    begin(run, ports);
    setState(run, 1);
    break;
  case 1:
    if (arrived(run, ports)) {
      startSpin(run);
      ports.animate(Actor::Partner, hp.workAnimation);
      ports.face(Actor::Partner, hp.facing);
      ports.showObjects(hp.shown, true);
      if (hp.arrivalSound) {
        ports.playSound(run.gym->soundSlot, hp.beatSound);
      }
      setState(run, 2);
    }
    break;
  case 2: {
    // The push plays in place (animFlag 2), but each beat lets one frame of its root motion
    // through: the partner leans a step into the machine (anim.c: applyRootMomentum).
    ports.holdInPlace(Actor::Partner, true);
    if (run.regs.counter % hp.beatFrames == 0 && run.regs.counter <= run.course->cycleFrames) {
      ports.holdInPlace(Actor::Partner, false);
      ports.moveObjects(hp.objects, hp.beatMove);
    }
    const std::int32_t jitter = run.regs.counter % 2 == 0 ? hp.jitter : -hp.jitter;
    ports.moveObjects(hp.objects, ObjectMove{.x = jitter, .y = 0});
    if (run.regs.counter % hp.beatSoundEvery == 0) {
      ports.playSound(run.gym->soundSlot, hp.beatSound);
    }
    for (const CloudLine& line : hp.clouds) {
      cloudLine(run, ports, line);
    }
    ++run.regs.counter;
    if (!sessionOver(run, input)) {
      break;
    }
    run.regs.counter %= run.course->cycleFrames;
    playEndSound(run, ports);
    run.regs.counter /= hp.beatFrames;
    ports.animate(Actor::Partner, run.course->doneAnimation);
    award(run, ports);
    ports.showObjects(hp.shown, false);
    returnCamera(run, ports);
    setState(run, 3);
    break;
  }
  case 3:
    restOnceCounted(run, 4);
    break;
  case 4:
    if (rested(run)) {
      startWalking(run, ports, 5);
    }
    break;
  case 5: {
    // The beats are undone one frame early, as the original does; the stored positions come back
    // at the end anyway.
    if (--run.regs.counter > 0) {
      ports.moveObjects(hp.objects, hp.returnMove);
    }
    const bool back = backAtTamer(ports);
    if (back && run.regs.counter <= 0) {
      ports.restoreObjects(hp.objects);
      finish(run, ports);
    }
    break;
  }
  default:
    break;
  }
}

} // namespace dwe::game::gym::steps
