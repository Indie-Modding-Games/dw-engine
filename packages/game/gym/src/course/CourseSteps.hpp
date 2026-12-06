#pragma once

#include <GymCoursePorts.hpp>
#include <GymCourseTypes.hpp>
#include <GymRules.hpp>
#include <SessionRecorder.hpp>
#include <TrainingHud.hpp>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

namespace dwe::game::gym::steps {

// The original's training registers a course steps with.
struct Registers {
  // MAIN_D_8013537A: frames into the session; the HP course then keeps the beats to undo.
  std::int32_t counter = 0;
  // MAIN_D_8013537E: frames into a swing or punch.
  std::int32_t step = 0;
  // MAIN_D_8013537C.
  std::int32_t rest = 0;
  // How far the objects moved in x since they were stored.
  std::int32_t shift = 0;
  std::size_t swing = 0;
};

// A run's course as its frames step it: the rules, the numbered TRAINING_STATE, the registers,
// the boxes over the session and its record.
struct CourseSteps {
  CourseSteps(const GymRules& rules, const CourseRules& courseRules, bool withSlots);

  const GymRules* gym;
  const CourseRules* course;
  std::int32_t state = 0;
  bool finished = false;
  // tamer.c: tamerSetState(8): the player watches the partner train.
  bool watching = false;
  Registers regs;
  TrainingHud hud;
  SessionRecorder recorder;
  // The course's looping sound, while it plays.
  std::optional<std::int64_t> loop;
};

void setState(CourseSteps& run, std::int32_t state);
// The steps every course shares.
void begin(CourseSteps& run, GymPorts& ports);
// TRN_startSlotSpin: the partner is at the machine.
void startSpin(CourseSteps& run);
void award(CourseSteps& run, GymPorts& ports);
// The session ran its frames, or the player cancelled.
[[nodiscard]] bool sessionOver(const CourseSteps& run, const GymInput& input);
// The same, with the counter past its frames (trn2_def_*.c set it to 1200 on cancel).
[[nodiscard]] bool sessionOverCounted(const CourseSteps& run);
[[nodiscard]] bool counted(const CourseSteps& run);
[[nodiscard]] bool rested(CourseSteps& run);
void finish(CourseSteps& run, GymPorts& ports);
// thunkStopSoundMask of the course's looping sound, if one plays.
void stopLoop(CourseSteps& run, GymPorts& ports);
// placePartner, a jump the record's path leaves out.
void placePartner(CourseSteps& run, GymPorts& ports, Axis axis, std::int32_t value);
// createParticleFX at each point.
void particles(GymPorts& ports, const std::vector<Point3>& points);
void cloudLine(const CourseSteps& run, GymPorts& ports, const CloudLine& line);
// moveMapObjectsWithLimit: moves the objects, true once the first reaches `limit` from where
// they were stored, in the direction of the move.
bool moveObjectsTo(CourseSteps& run, GymPorts& ports, const ObjectGroup& group, std::int32_t dx,
                   std::int32_t limit);

// The partner walks to the course's spot, true once there.
[[nodiscard]] bool arrived(const CourseSteps& run, GymPorts& ports);
// The partner walks back to the tamer, true once there.
[[nodiscard]] bool backAtTamer(GymPorts& ports);
// The session's award, and the partner's done clip.
void closeSession(CourseSteps& run, GymPorts& ports);
void playEndSound(const CourseSteps& run, GymPorts& ports);
// createCameraMovement back to the tamer.
void returnCamera(const CourseSteps& run, GymPorts& ports);
// Once the stats box counted, the rest starts and the run goes on to `next`.
bool restOnceCounted(CourseSteps& run, std::int32_t next);
// The partner's walk clip, and the run goes on to `next`.
void startWalking(CourseSteps& run, GymPorts& ports, std::int32_t next);

// Each course's frame, as its trn_*.c: TRN_tick*Training.
void hpFrame(CourseSteps& run, GymPorts& ports, const HpCourse& hp, const GymInput& input);
void mpFrame(CourseSteps& run, GymPorts& ports, const MpCourse& mp, const GymInput& input);
void offenseFrame(CourseSteps& run, GymPorts& ports, const OffenseCourse& offense,
                  const GymInput& input);
void defenseFrame(CourseSteps& run, GymPorts& ports, const DefenseCourse& defense,
                  const GymInput& input);
void speedFrame(CourseSteps& run, GymPorts& ports, const SpeedCourse& speed, const GymInput& input);
void brainFrame(CourseSteps& run, GymPorts& ports, const BrainCourse& brain, const GymInput& input);
void defensePulseFrame(CourseSteps& run, GymPorts& ports, const DefensePulseCourse& defense,
                       const GymInput& input);
void defenseDropFrame(CourseSteps& run, GymPorts& ports, const DefenseDropCourse& defense,
                      const GymInput& input);
void treadmillFrame(CourseSteps& run, GymPorts& ports, const TreadmillCourse& treadmill,
                    const GymInput& input);

} // namespace dwe::game::gym::steps
