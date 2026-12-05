
#include <optional>

#include "course/CourseSteps.hpp"

namespace dwe::game::gym::steps {

// trn_mp.c: TRN_tickMpTraining, and trn2_mp.c: TRN2_tickMpTraining (no lit part, no loop).
void mpFrame(CourseSteps& run, GymPorts& ports, const MpCourse& mp, const GymInput& input) {
  switch (run.state) {
  case 0:
    ports.storeObjects(mp.objects);
    begin(run, ports);
    setState(run, 1);
    break;
  case 1:
    if (ports.walk(Actor::Partner, mp.waypoint)) {
      setState(run, 2);
    }
    break;
  case 2:
    if (arrived(run, ports)) {
      startSpin(run);
      ports.showObjects(mp.hidden, false);
      ports.showObjects(mp.shown, true);
      // The lit part sits over the partner's head, wherever its model puts it.
      if (const auto head = ports.partnerHeadRow()) {
        ports.moveObjects(mp.objects, ObjectMove{.x = 0, .y = *head - mp.headLift});
      }
      ports.face(Actor::Partner, mp.facing);
      ports.animate(Actor::Partner, mp.workAnimation);
      if (mp.loopSound) {
        run.loop = ports.loopSound(run.gym->soundSlot, *mp.loopSound);
      }
      setState(run, 3);
    }
    break;
  case 3:
    ++run.regs.counter;
    // trn2_mp.c: animFrame <= frameCount always holds, so the pose starts over every frame.
    if (mp.restartWork) {
      ports.animate(Actor::Partner, mp.workAnimation);
    }
    if (!sessionOver(run, input)) {
      break;
    }
    award(run, ports);
    ports.showObjects(mp.hidden, true);
    ports.showObjects(mp.shown, false);
    ports.restoreObjects(mp.objects);
    returnCamera(run, ports);
    ports.animate(Actor::Partner, mp.leaveAnimation);
    playEndSound(run, ports);
    stopLoop(run, ports);
    setState(run, 4);
    break;
  case 4:
    if (ports.walk(Actor::Partner, mp.waypoint)) {
      ports.animate(Actor::Partner, run.course->doneAnimation);
      setState(run, 5);
    }
    break;
  case 5:
    restOnceCounted(run, 6);
    break;
  case 6:
    // The partner stays by the machine and follows the tamer again from there.
    if (rested(run)) {
      finish(run, ports);
    }
    break;
  default:
    break;
  }
}

} // namespace dwe::game::gym::steps
