#pragma once

#include <dwe/assets/map_document.hpp>
#include <dwe/core/log.hpp>
#include <dwe/game/field/field.hpp>
#include <dwe/game/field/script_warps.hpp>
#include <dwe/scene/components.hpp>
#include <dwe/scene/world.hpp>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <numbers>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

#include "fixture.hpp"

namespace dwe::game::field::testing {

using assets::CollisionCell;
using assets::MapCollision;
using assets::MapDocument;
using scene::Motion;

inline constexpr float Tick = 1.0F / 60.0F;
inline constexpr float Pi = std::numbers::pi_v<float>;
inline constexpr std::uint8_t Blocked = assets::MapCollision::BlockedBit;

inline void run(Field& field, float seconds, float tick = Tick) {
  const int ticks = static_cast<int>(std::lround(seconds / tick));
  for (int i = 0; i < ticks; ++i) {
    field.tick(tick);
  }
}

inline assets::SpawnPoint at(float x, float z, float yaw = 0.0F) {
  return {.position = {x, 0.0F, z}, .yaw = yaw};
}

// The log's lines from its construction on, through a sink of its own.
class LogLines {
public:
  LogLines() {
    core::addLogSink([lines = lines_](core::LogLevel /*level*/, std::string_view message) {
      lines->emplace_back(message);
    });
  }

  [[nodiscard]] std::size_t count(std::string_view text) const {
    return static_cast<std::size_t>(std::ranges::count_if(
        *lines_, [text](const std::string& line) { return line.contains(text); }));
  }

  [[nodiscard]] bool contains(std::string_view text) const { return count(text) > 0; }

private:
  std::shared_ptr<std::vector<std::string>> lines_ = std::make_shared<std::vector<std::string>>();
};

inline float partnerDistance(const Field& field) {
  const glm::vec3 delta = field.partner().position - field.player().position;
  return std::hypot(delta.x, delta.z);
}

// The door of a house: stepping on cells of value 51 takes the player to exit 2 of town while
// trigger 203 is clear.
inline ScriptWarp houseDoor() {
  return {.map = "house",
          .via = WarpVia::Step,
          .section = 51,
          .targetMap = "town",
          .targetExit = 2,
          .scriptGuard = {},
          .guard = {.terms = {GuardBranch{
                        .tests = {GuardTest{.test = "trigger", .trigger = 203, .clear = true}},
                        .holds = true}},
                    .unstructured = false},
          .setsFlags = {},
          .source = "test"};
}

inline TriggerState triggersSet(std::vector<std::int32_t> set) {
  return [set = std::move(set)](std::int32_t trigger) -> std::optional<bool> {
    return std::ranges::contains(set, trigger);
  };
}

// Walks toward the camera (world +Z) from the middle of the house until a map change or 5 seconds.
inline std::optional<MapChange> walkSouth(Field& field, const assets::MapDocument& house) {
  field.enterMapAt(house, at(0.0F, 1200.0F));
  field.setInput({.stick = {0.0F, -1.0F}});
  std::optional<MapChange> change;
  for (int i = 0; i < 300 && !change; ++i) {
    field.tick(Tick);
    change = field.takeMapChange();
  }
  return change;
}

// A story's triggers the tests write and the field reads, live.
struct TestStory {
  std::set<std::int32_t> set;
  std::vector<std::pair<std::int32_t, bool>> writes;

  [[nodiscard]] TriggerState reader() const {
    return [this](std::int32_t trigger) -> std::optional<bool> { return set.contains(trigger); };
  }

  TriggerWriter writer() {
    return [this](std::int32_t trigger, bool on) {
      writes.emplace_back(trigger, on);
      if (on) {
        set.insert(trigger);
      } else {
        set.erase(trigger);
      }
    };
  }
};

// The house's door to the castle, which the story opens with trigger 203.
inline ScriptWarp castleDoor() {
  ScriptWarp door = houseDoor();
  door.targetMap = "castle";
  door.targetExit = 1;
  std::get<GuardBranch>(door.guard.terms.front()).tests.front().clear = false;
  door.setsFlags = {{.trigger = 9, .set = true}};
  return door;
}

// Ticks until a map change or 5 seconds.
inline std::optional<MapChange> tickToChange(Field& field) {
  std::optional<MapChange> change;
  for (int i = 0; i < 300 && !change; ++i) {
    field.tick(Tick);
    change = field.takeMapChange();
  }
  return change;
}

// Adds an NPC record standing at world (x, z) to the map; its slot is the record's index.
inline std::size_t addNpc(assets::MapDocument& map, float x, float z, std::int32_t scriptId) {
  assets::MapNpc npc;
  npc.typeId = 1;
  npc.position = {static_cast<std::int32_t>(x), 0, static_cast<std::int32_t>(-z)};
  npc.scriptId = scriptId;
  npc.hp = 10;
  npc.currentHp = 10;
  map.npcs.push_back(npc);
  return map.npcs.size() - 1;
}

inline float groundDistance(glm::vec3 a, glm::vec3 b) {
  return std::hypot(a.x - b.x, a.z - b.z);
}

inline bool spawnNpc(Field& field, std::size_t slot) {
  return field.npcs().spawn(
      {.slot = slot, .species = 1, .autotalk = false, .model = "npc", .radius = 100.0F});
}

inline GroundSquare squareAt(glm::vec3 position, float half) {
  return {.centre = {position.x, position.z}, .half = half};
}

inline void placeAt(scene::World& world, scene::Entity entity, float x, float z) {
  scene::place(world.registry().get<scene::Transform>(entity), {x, 0.0F, z}, 0.0F);
}

} // namespace dwe::game::field::testing
