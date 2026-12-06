
#include <optional>

#include "course/CourseSteps.hpp"

namespace dwe::game::gym::steps {

// trn_speed.c: TRN_tickSpeedTraining, at the gym (instance 0) and on the savanna (instance 6,
// whose laps start again along z).
void speedFrame(CourseSteps& run, GymPorts& ports, const SpeedCourse& speed,
                const GymInput& input) {
  switch (run.state) {
  case 0:
    begin(run, ports);
    setState(run, 1);
    break;
  case 1:
    if (arrived(run, ports)) {
      startSpin(run);
      ports.face(Actor::Partner, speed.facing);
      ports.animate(Actor::Partner, speed.runAnimation);
      setState(run, 2);
    }
    break;
  case 2:
    // The original never sets animFlag 2 here: the run clip's root motion alone carries the
    // partner across (anim.c: applyRootMomentum), so nothing else moves it.
    ++run.regs.counter;
    // A lap: once it ran off screen, it starts across again.
    if (!ports.partnerOnScreen() && run.regs.counter % speed.lapFrames == 0) {
      placePartner(run, ports, speed.restartAxis, speed.restart);
      ports.animate(Actor::Partner, speed.runAnimation);
    }
    if (!sessionOver(run, input)) {
      break;
    }
    closeSession(run, ports);
    playEndSound(run, ports);
    returnCamera(run, ports);
    setState(run, 3);
    break;
  case 3:
    restOnceCounted(run, 4);
    break;
  case 4:
    if (rested(run)) {
      startWalking(run, ports, 5);
    }
    break;
  case 5:
    if (backAtTamer(ports)) {
      finish(run, ports);
    }
    break;
  default:
    break;
  }
}

} // namespace dwe::game::gym::steps
