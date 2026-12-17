
#include <cstddef>
#include <optional>

#include "course/CourseSteps.hpp"

namespace dwe::game::gym::steps {
namespace {

// The original's states: walking to the log, the swings, walking back to it, the count, the rest
// and walking back to the tamer.
constexpr std::int32_t WalkTo = 1;
constexpr std::int32_t Swinging = 2;
constexpr std::int32_t BackToLog = 10;
constexpr std::int32_t Counting = 12;
constexpr std::int32_t Resting = 13;
constexpr std::int32_t Leaving = 14;

void defenseSwingFrame(CourseSteps& run, GymPorts& ports, const DefenseCourse& defense,
                       const GymInput& input) {
  ++run.regs.counter;
  if (input.cancel || input.cancelHeld) {
    run.regs.counter = run.course->cycleFrames;
  }
  const DefenseSwing& swing = defense.swings.at(run.regs.swing);
  if (swing.push) {
    ports.movePartner(Point{.x = defense.push, .z = 0});
    ports.face(Actor::Partner, defense.facing);
    ports.animate(Actor::Partner, defense.workAnimation);
    if (const auto at = ports.partnerPosition()) {
      ports.addCloud(Point{.x = at->x, .z = at->z - defense.dustBehind});
    }
  }
  if (!moveObjectsTo(run, ports, defense.objects, swing.dx, swing.limit)) {
    return;
  }
  if (run.regs.swing == 0) {
    // The log hits: dust, and its sound until the session ends.
    particles(ports, defense.particles);
    // The original starts it again each round; one voice of it plays at a time.
    stopLoop(run, ports);
    run.loop = ports.loopSound(run.gym->soundSlot, defense.loopSound);
  }
  if (++run.regs.swing < defense.swings.size()) {
    return;
  }
  ports.restoreObjects(defense.objects);
  run.regs.shift = 0;
  startWalking(run, ports, BackToLog);
}

void backAtLog(CourseSteps& run, GymPorts& ports, const DefenseCourse& defense,
               const GymInput& input) {
  if (input.cancel || input.cancelHeld) {
    run.regs.counter = run.course->cycleFrames;
  }
  if (!arrived(run, ports)) {
    return;
  }
  // Cancel only cut the swings short above: the session itself has no cancel here.
  if (sessionOver(run, GymInput{})) {
    closeSession(run, ports);
    playEndSound(run, ports);
    stopLoop(run, ports);
    returnCamera(run, ports);
    setState(run, Counting);
  } else {
    ports.face(Actor::Partner, defense.facing);
    ports.animate(Actor::Partner, defense.workAnimation);
    run.regs.swing = 0;
    setState(run, Swinging);
  }
}

} // namespace

// trn_def.c: TRN_tickDefenseTraining. The original numbers each swing as a state (2 to 9); here
// they are the rules' list.
void defenseFrame(CourseSteps& run, GymPorts& ports, const DefenseCourse& defense,
                  const GymInput& input) {
  switch (run.state) {
  case 0:
    ports.storeObjects(defense.objects);
    run.regs.shift = 0;
    begin(run, ports);
    setState(run, WalkTo);
    break;
  case WalkTo:
    if (arrived(run, ports)) {
      startSpin(run);
      ports.face(Actor::Partner, defense.facing);
      ports.animate(Actor::Partner, defense.workAnimation);
      run.regs.swing = 0;
      setState(run, Swinging);
    }
    break;
  case Swinging:
    defenseSwingFrame(run, ports, defense, input);
    break;
  case BackToLog:
    backAtLog(run, ports, defense, input);
    break;
  case Counting:
    restOnceCounted(run, Resting);
    break;
  case Resting:
    if (rested(run)) {
      startWalking(run, ports, Leaving);
    }
    break;
  case Leaving:
    if (backAtTamer(ports)) {
      ports.restoreObjects(defense.objects);
      finish(run, ports);
    }
    break;
  default:
    break;
  }
}

} // namespace dwe::game::gym::steps
