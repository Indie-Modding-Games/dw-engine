#pragma once

#include <GrowingBox.hpp>
#include <GymCourseFlow.hpp>
#include <StatCountup.hpp>

#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace dwe::game::gym::testing {

// The actors as the course sees them: every walk arrives at once.
class FakeActorPorts : public GymPorts {
public:
  void setTraining(bool training) override { trainings.push_back(training); }
  void animate(Actor actor, std::int32_t animation) override {
    if (actor == Actor::Tamer) {
      tamerClips.push_back(animation);
    }
    // startAnimation resets animFlag: a new clip carries its actor again.
    if (actor == Actor::Partner) {
      partnerClips.push_back(animation);
      partnerHeld = false;
    }
  }
  void holdInPlace(Actor actor, bool held) override {
    if (actor == Actor::Partner) {
      partnerHeld = held;
    }
  }
  void face(Actor /*actor*/, std::int32_t /*angle*/) override {}
  bool animationEnded(Actor /*actor*/) override { return false; }
  void faceEachOther() override {}
  void lookAt(Actor actor, Actor target) override {
    if (actor == Actor::Tamer && target == Actor::Partner) {
      ++tamerLooks;
    }
  }
  bool walk(Actor /*actor*/, std::optional<Point> spot) override {
    walkedTo.push_back(spot);
    return true;
  }

  std::vector<bool> trainings;
  int tamerLooks = 0;
  // Whether the partner's clip plays in place (animFlag 2).
  bool partnerHeld = false;
  std::vector<std::int32_t> tamerClips;
  std::vector<std::int32_t> partnerClips;
  std::vector<std::optional<Point>> walkedTo;
};

// The map objects and the partner: the partner stays on screen unless told otherwise.
class FakeFieldPorts : public FakeActorPorts {
public:
  void storeObjects(const ObjectGroup& /*group*/) override {}
  void restoreObjects(const ObjectGroup& /*group*/) override { row = 0; }
  void moveObjects(const ObjectGroup& /*group*/, ObjectMove move) override { row += move.y; }
  void showObjects(const ObjectGroup& group, bool shown) override {
    shows.emplace_back(group.first, shown);
  }
  void restartObjects(const ObjectGroup& group) override { restarts.push_back(group.first); }
  std::optional<std::int32_t> objectRow(std::int32_t /*object*/) override { return row; }
  std::optional<std::int32_t> partnerHeadRow() override { return headRow; }
  std::optional<Point> partnerPosition() override { return Point{}; }
  void movePartner(Point /*delta*/) override {}
  bool partnerOnScreen() override { return onScreen; }
  void placePartner(Axis axis, std::int32_t value) override { placed.emplace_back(axis, value); }
  std::string partnerSpecies() override { return "agumon"; }

  bool onScreen = true;
  std::optional<std::int32_t> headRow;
  std::int32_t row = 0;
  std::vector<std::pair<std::int32_t, bool>> shows;
  std::vector<std::int32_t> restarts;
  std::vector<std::pair<Axis, std::int32_t>> placed;
};

// The whole field: the sounds it heard, and an award gives one point of speed.
class FakePorts final : public FakeFieldPorts {
public:
  void moveCamera(std::optional<Point> /*spot*/, std::int32_t /*speed*/) override {}
  void playSound(std::int32_t /*slot*/, std::int32_t sound) override { sounds.push_back(sound); }
  std::optional<std::int64_t> loopSound(std::int32_t /*slot*/, std::int32_t /*sound*/) override {
    ++loops;
    playing.push_back(loops);
    return loops;
  }
  void stopSound(std::int64_t handle) override {
    ++stops;
    std::erase(playing, handle);
  }
  void addCloud(Point /*at*/) override {}
  void addParticle(Point3 /*at*/) override {}
  void removeClouds() override {}
  void closeTextbox() override { ++textboxesClosed; }
  std::int32_t randomBelow(std::int32_t /*limit*/) override { return 0; }
  Award award(const CourseRules& /*course*/, std::int32_t /*slotTenths*/) override {
    ++awards;
    return Award{.before = {}, .gains = {0, 0, 0, 0, 1, 0}};
  }

  int awards = 0;
  int textboxesClosed = 0;
  std::int64_t loops = 0;
  // The looping voices still sounding.
  std::vector<std::int64_t> playing;
  int stops = 0;
  std::vector<std::int32_t> sounds;
};

inline GymRules gymRules() {
  GymRules gym;
  gym.count = {.delayFrames = 100, .soundSlot = 0, .sound = 22, .hpMpMax = 9999, .statMax = 999};
  CourseRules speed;
  speed.id = "speed";
  speed.map = "trai00";
  speed.cycleFrames = 1200;
  speed.detail = SpeedCourse{};
  gym.courses.push_back(speed);
  return gym;
}

// The gym's first course, without the roulette.
inline CourseRun runOf(const GymRules& gym) {
  return CourseRun{gym, gym.courses.front(), false};
}

// Steps whole frames: one tick of one frame's length.
inline void frames(CourseRun& run, FakePorts& ports, int count, const GymInput& input = {}) {
  for (int frame = 0; frame < count; ++frame) {
    run.tick(ports, 1.0, 1.0, input);
  }
}

} // namespace dwe::game::gym::testing
