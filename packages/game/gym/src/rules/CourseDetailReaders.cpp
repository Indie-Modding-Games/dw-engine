#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "rules/GymYamlReaders.hpp"

namespace dwe::game::gym::yaml {
namespace {

void readSwing(YamlReader& reader, const YamlNode& node, OffenseCourse& course);

// Where the partner faces, the objects it works and the dust of its hits.
template <typename Course>
void readPlace(YamlReader& reader, const YamlNode& node, Course& course) {
  course.facing = integerOf(reader, node, "facing");
  course.objects = readGroup(reader, reader.field(node, "objects"));
  course.particles = readPoints3(reader, reader.field(node, "particles"));
}

HpCourse readHp(YamlReader& reader, const YamlNode& node) {
  HpCourse course;
  if (!reader.expectKeys(node, "the hp course",
                         {"facing", "objects", "work_animation", "beat_frames", "beat_move",
                          "jitter", "beat_sound_every", "beat_sound", "return_move", "clouds"},
                         {"arrival_sound", "shown"})) {
    return course;
  }
  course.arrivalSound = readOptionalFlag(reader, node, "arrival_sound", true);
  course.shown = readOptionalGroup(reader, node, "shown");
  course.facing = integerOf(reader, node, "facing");
  course.objects = readGroup(reader, reader.field(node, "objects"));
  course.workAnimation = integerOf(reader, node, "work_animation");
  course.beatFrames = readPositive(reader, reader.field(node, "beat_frames"));
  course.beatMove = readMove(reader, reader.field(node, "beat_move"));
  course.jitter = integerOf(reader, node, "jitter");
  course.beatSoundEvery = readPositive(reader, reader.field(node, "beat_sound_every"));
  course.beatSound = integerOf(reader, node, "beat_sound");
  course.returnMove = readMove(reader, reader.field(node, "return_move"));
  for (const YamlNode& cloud : reader.sequence(reader.field(node, "clouds"), "the clouds")) {
    course.clouds.push_back(readCloud(reader, cloud));
  }
  return course;
}

MpCourse readMp(YamlReader& reader, const YamlNode& node) {
  MpCourse course;
  if (!reader.expectKeys(node, "the mp course",
                         {"waypoint", "facing", "objects", "hidden", "shown", "head_lift",
                          "work_animation", "leave_animation"},
                         {"loop_sound", "restart_work"})) {
    return course;
  }
  course.restartWork = readOptionalFlag(reader, node, "restart_work", false);
  course.waypoint = readPoint(reader, reader.field(node, "waypoint"));
  course.facing = integerOf(reader, node, "facing");
  course.objects = readGroup(reader, reader.field(node, "objects"));
  course.hidden = readGroup(reader, reader.field(node, "hidden"));
  course.shown = readGroup(reader, reader.field(node, "shown"));
  course.headLift = integerOf(reader, node, "head_lift");
  course.workAnimation = integerOf(reader, node, "work_animation");
  course.loopSound = reader.optionalInteger<std::int32_t>(node, "loop_sound");
  course.leaveAnimation = integerOf(reader, node, "leave_animation");
  return course;
}

OffenseSwap readSwap(YamlReader& reader, const YamlNode& node) {
  if (!reader.expectKeys(
          node, "the offense swap",
          {"frames", "hit_shown", "hit_hidden", "hit_restarted", "undo_shown", "undo_hidden"},
          {"hold_each_punch"})) {
    return {};
  }
  return {.hitShown = readGroup(reader, reader.field(node, "hit_shown")),
          .hitHidden = readGroup(reader, reader.field(node, "hit_hidden")),
          .hitRestarted = readGroup(reader, reader.field(node, "hit_restarted")),
          .undoShown = readGroup(reader, reader.field(node, "undo_shown")),
          .undoHidden = readGroup(reader, reader.field(node, "undo_hidden")),
          .frames = readPositive(reader, reader.field(node, "frames")),
          .holdEachPunch = readOptionalFlag(reader, node, "hold_each_punch", false)};
}

OffenseCourse readOffense(YamlReader& reader, const YamlNode& node) {
  OffenseCourse course;
  // The bag swings, or the hit swaps objects (the other spots).
  const bool swaps = node.isMapping() && node.find("swap") != nullptr;
  const bool ok =
      swaps ? reader.expectKeys(
                  node, "the offense course",
                  {"facing", "objects", "particles", "hit_sound", "leave_animation", "swap"})
            : reader.expectKeys(node, "the offense course",
                                {"facing", "objects", "particles", "hit_sound", "recoil_frames",
                                 "recoil_move", "rebound_frames", "swing_frames", "swing_base",
                                 "swing_divisor", "leave_animation"});
  if (!ok) {
    return course;
  }
  readPlace(reader, node, course);
  course.hitSound = integerOf(reader, node, "hit_sound");
  if (swaps) {
    course.swap = readSwap(reader, reader.field(node, "swap"));
  } else {
    readSwing(reader, node, course);
  }
  course.leaveAnimation = integerOf(reader, node, "leave_animation");
  return course;
}

void readSwing(YamlReader& reader, const YamlNode& node, OffenseCourse& course) {
  course.recoilFrames = integerOf(reader, node, "recoil_frames");
  course.recoilMove = readMove(reader, reader.field(node, "recoil_move"));
  course.reboundFrames = integerOf(reader, node, "rebound_frames");
  course.swingFrames = readPositive(reader, reader.field(node, "swing_frames"));
  course.swingBase = integerOf(reader, node, "swing_base");
  const YamlNode& divisor = reader.field(node, "swing_divisor");
  if (reader.expectKeys(divisor, "the swing divisor", {"x", "y"})) {
    course.swingDivisor = {.x = readPositive(reader, reader.field(divisor, "x")),
                           .y = readPositive(reader, reader.field(divisor, "y"))};
  }
}

DefenseCourse readDefense(YamlReader& reader, const YamlNode& node) {
  DefenseCourse course;
  if (!reader.expectKeys(node, "the defense course",
                         {"facing", "objects", "particles", "loop_sound", "work_animation", "push",
                          "dust_behind", "swings"})) {
    return course;
  }
  readPlace(reader, node, course);
  course.loopSound = integerOf(reader, node, "loop_sound");
  course.workAnimation = integerOf(reader, node, "work_animation");
  course.push = integerOf(reader, node, "push");
  course.dustBehind = integerOf(reader, node, "dust_behind");
  for (const YamlNode& swing : reader.sequence(reader.field(node, "swings"), "the swings")) {
    if (!reader.expectKeys(swing, "a swing", {"dx", "limit", "push"})) {
      continue;
    }
    const auto dx = integerOf(reader, swing, "dx");
    if (reader.ok() && dx == 0) {
      reader.fail(swing, "a swing must move");
    }
    course.swings.push_back({.dx = dx,
                             .limit = integerOf(reader, swing, "limit"),
                             .push = reader.boolean(reader.field(swing, "push"))});
  }
  if (reader.ok() && course.swings.empty()) {
    reader.fail(node, "the defense course needs a swing");
  }
  return course;
}

SpeedCourse readSpeed(YamlReader& reader, const YamlNode& node) {
  if (!reader.expectKeys(node, "the speed course",
                         {"facing", "run_animation", "lap_frames", "restart"})) {
    return {};
  }
  SpeedCourse course{.facing = integerOf(reader, node, "facing"),
                     .runAnimation = integerOf(reader, node, "run_animation"),
                     .lapFrames = readPositive(reader, reader.field(node, "lap_frames"))};
  // restart: {x: ...} or {z: ...}: the one coordinate a lap starts again at.
  const YamlNode& restart = reader.field(node, "restart");
  if (reader.expectKeys(restart, "the lap's restart", {}, {"x", "z"})) {
    const auto x = reader.optionalInteger<std::int32_t>(restart, "x");
    const auto z = reader.optionalInteger<std::int32_t>(restart, "z");
    if (x.has_value() == z.has_value()) {
      reader.fail(restart, "a lap starts again at x or at z");
    }
    course.restartAxis = z ? Axis::Z : Axis::X;
    course.restart = z.value_or(x.value_or(0));
  }
  return course;
}

TreadmillCourse readTreadmill(YamlReader& reader, const YamlNode& node) {
  if (!reader.expectKeys(
          node, "the treadmill course",
          {"waypoint", "facing", "run_animation", "loop_sound", "shown", "leave_spot"})) {
    return {};
  }
  return {.waypoint = readPoint(reader, reader.field(node, "waypoint")),
          .facing = integerOf(reader, node, "facing"),
          .runAnimation = integerOf(reader, node, "run_animation"),
          .loopSound = integerOf(reader, node, "loop_sound"),
          .shown = readGroup(reader, reader.field(node, "shown")),
          .leaveSpot = readPoint(reader, reader.field(node, "leave_spot"))};
}

DefensePulseCourse readDefensePulse(YamlReader& reader, const YamlNode& node) {
  if (!reader.expectKeys(node, "the defense pulse course",
                         {"facing", "hidden", "shown", "particles", "hit_sound", "work_animation",
                          "hit_after_frames", "recover_frames"})) {
    return {};
  }
  return {.facing = integerOf(reader, node, "facing"),
          .hidden = readGroup(reader, reader.field(node, "hidden")),
          .shown = readGroup(reader, reader.field(node, "shown")),
          .particles = readPoints3(reader, reader.field(node, "particles")),
          .hitSound = integerOf(reader, node, "hit_sound"),
          .workAnimation = integerOf(reader, node, "work_animation"),
          .hitAfterFrames = readPositive(reader, reader.field(node, "hit_after_frames")),
          .recoverFrames = readPositive(reader, reader.field(node, "recover_frames"))};
}

DefenseDropCourse readDefenseDrop(YamlReader& reader, const YamlNode& node) {
  if (!reader.expectKeys(node, "the defense drop course",
                         {"work_animation", "falling", "drop", "until_row", "hit", "particles",
                          "hit_sound", "recover_frames"})) {
    return {};
  }
  DefenseDropCourse course{.workAnimation = integerOf(reader, node, "work_animation"),
                           .falling = readGroup(reader, reader.field(node, "falling")),
                           .drop = integerOf(reader, node, "drop"),
                           .untilRow = integerOf(reader, node, "until_row"),
                           .hit = readGroup(reader, reader.field(node, "hit")),
                           .particles = readPoints3(reader, reader.field(node, "particles")),
                           .hitSound = integerOf(reader, node, "hit_sound"),
                           .recoverFrames =
                               readPositive(reader, reader.field(node, "recover_frames"))};
  if (reader.ok() && (course.drop <= 0 || course.falling.count < 1)) {
    reader.fail(node, "the drop needs an object that falls");
  }
  return course;
}

BrainCourse readBrain(YamlReader& reader, const YamlNode& node, const BrainLearning& learning) {
  BrainCourse course;
  course.learning = learning;
  // The tamer teaches, or the map's first character does (teacher).
  const bool teacher = node.isMapping() && node.find("teacher") != nullptr;
  const bool ok =
      teacher ? reader.expectKeys(node, "the brain course",
                                  {"tamer_spot", "tamer_walk", "tamer_stand", "partner_stand",
                                   "partner_learn", "learn_every_frames", "teacher"})
              : reader.expectKeys(node, "the brain course",
                                  {"tamer_spot", "tamer_walk", "tamer_stand", "tamer_teach",
                                   "partner_stand", "partner_learn", "teach_every_frames",
                                   "teach_sound", "learn_every_frames"});
  if (!ok) {
    return course;
  }
  course.tamerSpot = readPoint(reader, reader.field(node, "tamer_spot"));
  course.tamerWalk = integerOf(reader, node, "tamer_walk");
  course.tamerStand = integerOf(reader, node, "tamer_stand");
  course.partnerStand = integerOf(reader, node, "partner_stand");
  course.partnerLearn = integerOf(reader, node, "partner_learn");
  if (teacher) {
    const YamlNode& block = reader.field(node, "teacher");
    if (reader.expectKeys(block, "the teacher",
                          {"animation", "sound", "sound_every_frames", "done_animation"})) {
      course.teacher = BrainTeacher{
          .animation = integerOf(reader, block, "animation"),
          .sound = integerOf(reader, block, "sound"),
          .soundEveryFrames = readPositive(reader, reader.field(block, "sound_every_frames")),
          .doneAnimation = integerOf(reader, block, "done_animation")};
    }
  } else {
    course.tamerTeach = integerOf(reader, node, "tamer_teach");
    course.teachEveryFrames = readPositive(reader, reader.field(node, "teach_every_frames"));
    course.teachSound = integerOf(reader, node, "teach_sound");
  }
  course.learnEveryFrames = readPositive(reader, reader.field(node, "learn_every_frames"));
  return course;
}

} // namespace

BrainLearning readLearning(YamlReader& reader, const YamlNode& node) {
  BrainLearning learning;
  if (!reader.expectKeys(
          node, "the brains learning",
          {"order_thresholds", "move_thresholds", "move_cap", "moves_by_special", "weights"})) {
    return learning;
  }
  learning.orderThresholds =
      readIntegers(reader, reader.field(node, "order_thresholds"), "the order thresholds");
  learning.moveThresholds =
      readIntegers(reader, reader.field(node, "move_thresholds"), "the move thresholds");
  learning.moveCap = integerOf(reader, node, "move_cap");
  for (const YamlNode& moves :
       reader.sequence(reader.field(node, "moves_by_special"), "the moves by special")) {
    learning.movesBySpecial.push_back(readIntegers(reader, moves, "a special's moves"));
  }
  for (const YamlNode& row : reader.sequence(reader.field(node, "weights"), "the weights")) {
    std::array<std::int32_t, 3> weights{};
    std::size_t slot = 0;
    for (const YamlNode& weight : reader.sequence(row, "a rank's weights", weights.size())) {
      weights.at(slot++) = reader.integer<std::int32_t>(weight);
    }
    learning.weights.push_back(weights);
  }
  for (const auto& moves : learning.movesBySpecial) {
    if (reader.ok() && moves.size() > learning.weights.size()) {
      reader.fail(node, "every move of a special needs a rank in the weights");
    }
  }
  return learning;
}

// The course's own choreography, under the key that names its kind.
CourseDetail readDetail(YamlReader& reader, const YamlNode& node, std::string_view kind,
                        const BrainLearning& learning) {
  const YamlNode& detail = reader.field(node, kind);
  if (kind == "hp") {
    return readHp(reader, detail);
  }
  if (kind == "mp") {
    return readMp(reader, detail);
  }
  if (kind == "offense") {
    return readOffense(reader, detail);
  }
  if (kind == "defense") {
    return readDefense(reader, detail);
  }
  if (kind == "speed") {
    return readSpeed(reader, detail);
  }
  if (kind == "brain") {
    return readBrain(reader, detail, learning);
  }
  if (kind == "defense_pulse") {
    return readDefensePulse(reader, detail);
  }
  if (kind == "defense_drop") {
    return readDefenseDrop(reader, detail);
  }
  return readTreadmill(reader, detail);
}

} // namespace dwe::game::gym::yaml
