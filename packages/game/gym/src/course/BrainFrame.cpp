#include <optional>

#include "course/CourseSteps.hpp"

namespace dwe::game::gym::steps {

namespace {

void startLesson(GymPorts& ports, const BrainCourse& brain) {
  if (brain.teacher) {
    // Instance 9: the tamer watches; the partner and the teacher face each other.
    ports.lookAt(Actor::Tamer, Actor::Partner);
    ports.lookAt(Actor::Partner, Actor::Teacher);
    ports.lookAt(Actor::Teacher, Actor::Partner);
    ports.animate(Actor::Partner, brain.partnerLearn);
    ports.animate(Actor::Teacher, brain.teacher->animation);
  } else {
    ports.faceEachOther();
    ports.animate(Actor::Tamer, brain.tamerTeach);
    ports.animate(Actor::Partner, brain.partnerLearn);
  }
}

void teacherFrame(const CourseSteps& run, GymPorts& ports, const BrainTeacher& teacher) {
  // The teacher's animation starts over once it ends (animFrame >= frameCount).
  if (ports.animationEnded(Actor::Teacher)) {
    ports.animate(Actor::Teacher, teacher.animation);
  }
  if (run.regs.counter % teacher.soundEveryFrames == 0) {
    ports.playSound(run.gym->soundSlot, teacher.sound);
  }
}

void tamerTeachFrame(const CourseSteps& run, GymPorts& ports, const BrainCourse& brain) {
  if (run.regs.counter % brain.teachEveryFrames == 0) {
    ports.playSound(run.gym->soundSlot, brain.teachSound);
    ports.animate(Actor::Tamer, brain.tamerTeach);
  }
  // The player teaches where it stands (animFlag 2).
  ports.holdInPlace(Actor::Tamer, true);
}

void teachFrame(CourseSteps& run, GymPorts& ports, const BrainCourse& brain,
                const GymInput& input) {
  ++run.regs.counter;
  if (brain.teacher) {
    teacherFrame(run, ports, *brain.teacher);
  } else {
    tamerTeachFrame(run, ports, brain);
  }
  if (run.regs.counter % brain.learnEveryFrames == 0) {
    ports.animate(Actor::Partner, brain.partnerLearn);
  }
  if (!sessionOver(run, input)) {
    return;
  }
  closeSession(run, ports);
  returnCamera(run, ports);
  if (brain.teacher) {
    ports.animate(Actor::Teacher, brain.teacher->doneAnimation);
  }
  playEndSound(run, ports);
  setState(run, 4);
}

} // namespace

// trn_brain.c: TRN_tickBrainsTraining: the tamer walks to its spot, the partner to its desk, and
// the tamer teaches (the gym, instance 0) or the map's first character does (instance 9).
void brainFrame(CourseSteps& run, GymPorts& ports, const BrainCourse& brain,
                const GymInput& input) {
  switch (run.state) {
  case 0:
    ports.setTraining(true);
    ports.animate(Actor::Tamer, brain.tamerWalk);
    ports.animate(Actor::Partner, brain.partnerStand);
    if (run.course->startSound) {
      ports.playSound(run.gym->soundSlot, *run.course->startSound);
    }
    ports.moveCamera(brain.tamerSpot, run.course->cameraSpeed);
    run.regs.counter = 0;
    run.hud.startSlots(ports, run.gym->slots, run.course->slotSymbol);
    setState(run, 1);
    break;
  case 1:
    if (ports.walk(Actor::Tamer, brain.tamerSpot)) {
      // Only the tamer turns: the partner turns as it walks to its desk.
      ports.animate(Actor::Tamer, brain.tamerStand);
      ports.lookAt(Actor::Tamer, Actor::Partner);
      startWalking(run, ports, 2);
    }
    break;
  case 2:
    if (arrived(run, ports)) {
      startSpin(run);
      startLesson(ports, brain);
      setState(run, 3);
    }
    break;
  case 3:
    teachFrame(run, ports, brain, input);
    break;
  case 4:
    restOnceCounted(run, 5);
    break;
  case 5:
    // The partner stays at its desk and follows the tamer again from there.
    if (rested(run)) {
      finish(run, ports);
    }
    break;
  default:
    break;
  }
}

} // namespace dwe::game::gym::steps
