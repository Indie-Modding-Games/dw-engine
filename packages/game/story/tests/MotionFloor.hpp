#pragma once

#include <ScriptMotion.hpp>

#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <utility>
#include <vector>

// The open floor the scripted-move tests run on: the player and the NPCs a test puts there, and a
// camera that only records its pans.
namespace dwe::game::story::tests {

inline constexpr float FrameSeconds = 1.0F / 30.0F;

// The characters; drive moves a character by its velocity each frame.
class FloorCharacters : public ScriptCharactersPort {
public:
  struct Actor {
    std::int64_t slot = 0;
    glm::vec3 position{0.0F};
    float yaw = 0.0F;
    glm::vec3 velocity{0.0F};
    std::int64_t animation = -1;
  };
  std::map<std::int64_t, Actor> actors;
  // What wouldTouchCharacter answers for everyone.
  bool touching = false;
  // Units per second of every walk clip.
  float speed = 900.0F;
  // Units per second the field walks and runs everyone.
  float walkFieldSpeed = 0.0F;
  float runFieldSpeed = 0.0F;

  void step() {
    for (auto& [id, actor] : actors) {
      actor.position += actor.velocity * FrameSeconds;
    }
  }

  [[nodiscard]] std::optional<std::int64_t> slotOf(std::int64_t character) const override {
    const auto found = actors.find(character);
    return found == actors.end() ? std::nullopt : std::optional{found->second.slot};
  }
  [[nodiscard]] glm::vec3 position(std::int64_t character) const override {
    return actors.at(character).position;
  }
  [[nodiscard]] float yaw(std::int64_t character) const override {
    return actors.at(character).yaw;
  }
  void turn(std::int64_t character, float yaw) override { actors.at(character).yaw = yaw; }
  void place(std::int64_t character, glm::vec3 position) override {
    actors.at(character).position = position;
  }
  void drive(std::int64_t character, glm::vec3 velocity, Glide /*glide*/) override {
    actors.at(character).velocity = velocity;
  }
  void animate(std::int64_t character, std::int64_t animation) override {
    actors.at(character).animation = animation;
  }
  [[nodiscard]] float groundSpeed(std::int64_t /*character*/,
                                  std::int64_t /*animation*/) const override {
    return speed;
  }
  [[nodiscard]] float fieldSpeed(std::int64_t /*character*/, bool running) const override {
    return running ? runFieldSpeed : walkFieldSpeed;
  }
  [[nodiscard]] bool wouldTouchCharacter(std::int64_t /*character*/) const override {
    return touching;
  }
  void resetOrigin(std::int64_t /*character*/) override {}
};

// The camera and a map with no objects.
class FloorScene : public ScriptScenePort {
public:
  // The camera's pans asked for (focus, seconds), and whether one is still under way.
  std::vector<std::pair<glm::vec3, float>> pans;
  bool panning = false;

  void panCamera(glm::vec3 focus, float seconds) override { pans.emplace_back(focus, seconds); }
  [[nodiscard]] bool cameraPanning() const override { return panning; }
  void shiftCamera(glm::vec3 /*by*/) override {}
  [[nodiscard]] bool turnMapObject(std::int64_t /*object*/, std::int64_t /*direction*/) override {
    return true;
  }
  [[nodiscard]] std::optional<glm::ivec2>
  mapSpritePosition(std::int64_t /*object*/) const override {
    return std::nullopt;
  }
  void placeMapSprite(std::int64_t /*object*/, glm::ivec2 /*position*/) override {}
};

class Floor final : public FloorCharacters, public FloorScene {};

// Runs up to `limit` frames of the original on the floor, stops early once `done` says so, and
// gives the frames it ran.
inline int runFrames(ScriptMotion& motion, FloorCharacters& floor, int limit,
                     const std::function<bool()>& done = {}) {
  int frame = 0;
  for (; frame < limit && !(done && done()); ++frame) {
    motion.scriptFrame();
    floor.step();
  }
  return frame;
}

// Runs the floor until `who`'s scripted move ends, at most `limit` frames, and gives the wait.
inline std::function<bool()> runMoveOf(ScriptMotion& motion, FloorCharacters& floor,
                                       std::int64_t who, int limit) {
  auto done = motion.waits().waitFor(who);
  runFrames(motion, floor, limit, done);
  return done;
}

} // namespace dwe::game::story::tests
