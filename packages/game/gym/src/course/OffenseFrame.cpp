
#include <cstdint>
#include <optional>

#include "course/CourseSteps.hpp"

namespace dwe::game::gym::steps {

namespace {

// The states of the swapping offense courses, numbered as trn_off.c's instance 6.
constexpr std::int32_t SwapPunchState = 7;
constexpr std::int32_t SwapWaitState = 8;

void arriveAtBag(CourseSteps& run, GymPorts& ports, const OffenseCourse& offense,
                 const SpeciesAnimation& punch) {
  if (!arrived(run, ports)) {
    return;
  }
  startSpin(run);
  // The punch plays in place (animFlag 2), until a later punch starts it again.
  ports.animate(Actor::Partner, punch.animation);
  ports.holdInPlace(Actor::Partner, true);
  run.regs.step = 0;
  ports.face(Actor::Partner, offense.facing);
  setState(run, offense.swap ? SwapPunchState : 2);
}

void punchFrame(CourseSteps& run, GymPorts& ports, const OffenseCourse& offense,
                const SpeciesAnimation& punch) {
  ++run.regs.step;
  ++run.regs.counter;
  ports.holdInPlace(Actor::Partner, true);
  if (run.regs.step == punch.frames) {
    particles(ports, offense.particles);
    run.regs.step = 0;
    ports.playSound(run.gym->soundSlot, offense.hitSound);
    setState(run, 3);
  }
}

// The bag recoils, rebounds, then shakes less as the swing goes on, one way on even frames and
// back on odd ones.
ObjectMove bagMove(const CourseSteps& run, const OffenseCourse& offense) {
  const std::int32_t step = run.regs.step;
  if (step < offense.recoilFrames) {
    return offense.recoilMove;
  }
  if (step < offense.reboundFrames) {
    return ObjectMove{.x = -offense.recoilMove.x, .y = -offense.recoilMove.y};
  }
  const std::int32_t left = offense.swingBase - step;
  const ObjectMove shake{.x = left / offense.swingDivisor.x, .y = -left / offense.swingDivisor.y};
  return run.regs.counter % 2 == 0 ? shake : ObjectMove{.x = -shake.x, .y = -shake.y};
}

void offenseSwingFrame(CourseSteps& run, GymPorts& ports, const OffenseCourse& offense,
                       const SpeciesAnimation& punch, const GymInput& input) {
  ++run.regs.step;
  ++run.regs.counter;
  ports.moveObjects(offense.objects, bagMove(run, offense));
  if (run.regs.step >= offense.swingFrames) {
    run.regs.step = 0;
    ports.animate(Actor::Partner, punch.animation);
    setState(run, 2);
  }
  // The session can only end during a swing, as in the original.
  if (sessionOver(run, input)) {
    closeSession(run, ports);
    ports.restoreObjects(offense.objects);
    playEndSound(run, ports);
    returnCamera(run, ports);
    setState(run, 4);
  }
}

// trn_off.c states 7 and 8 (instance 6) and trn2_off.c states 2 and 3: the punch, then the
// swapped objects for `frames`, then the punch again.
void offenseSwapFrame(CourseSteps& run, GymPorts& ports, const OffenseCourse& offense,
                      const OffenseSwap& swap, const GymInput& input) {
  const SpeciesAnimation& punch = run.gym->punchOf(ports.partnerSpecies());
  const auto undo = [&] {
    ports.showObjects(swap.undoShown, true);
    ports.showObjects(swap.undoHidden, false);
  };
  if (run.state == SwapPunchState) {
    ++run.regs.step;
    ++run.regs.counter;
    if (swap.holdEachPunch) {
      ports.holdInPlace(Actor::Partner, true);
    }
    if (run.regs.step == punch.frames) {
      particles(ports, offense.particles);
      ports.playSound(run.gym->soundSlot, offense.hitSound);
      ports.showObjects(swap.hitHidden, false);
      ports.showObjects(swap.hitShown, true);
      ports.restartObjects(swap.hitRestarted);
      run.regs.step = 0;
      setState(run, SwapWaitState);
    }
    return;
  }
  if (run.state != SwapWaitState) {
    return;
  }
  ++run.regs.counter;
  ++run.regs.step;
  if (run.regs.step == swap.frames) {
    undo();
    ports.animate(Actor::Partner, punch.animation);
    run.regs.step = 0;
    setState(run, SwapPunchState);
  }
  // The session can only end while the objects are swapped, as in the original.
  if (sessionOver(run, input)) {
    undo();
    closeSession(run, ports);
    returnCamera(run, ports);
    playEndSound(run, ports);
    setState(run, 4);
  }
}

} // namespace

// trn_off.c: TRN_tickOffenseTraining, at the gym (instance 0); the other spots swap objects.
void offenseFrame(CourseSteps& run, GymPorts& ports, const OffenseCourse& offense,
                  const GymInput& input) {
  const SpeciesAnimation& punch = run.gym->punchOf(ports.partnerSpecies());
  switch (run.state) {
  case 0:
    ports.storeObjects(offense.objects);
    begin(run, ports);
    setState(run, 1);
    break;
  case 1:
    arriveAtBag(run, ports, offense, punch);
    break;
  case 2:
    punchFrame(run, ports, offense, punch);
    break;
  case 3:
    offenseSwingFrame(run, ports, offense, punch, input);
    break;
  case 4:
    restOnceCounted(run, 5);
    break;
  case 5:
    if (rested(run)) {
      ports.animate(Actor::Partner, offense.leaveAnimation);
      setState(run, 6);
    }
    break;
  case 6:
    if (backAtTamer(ports)) {
      finish(run, ports);
    }
    break;
  default:
    if (offense.swap) {
      offenseSwapFrame(run, ports, offense, *offense.swap, input);
    }
    break;
  }
}

} // namespace dwe::game::gym::steps
