#pragma once

#include <CoreLog.hpp>
#include <Field.hpp>
#include <FieldScriptWarps.hpp>
#include <MapDocument.hpp>
#include <SceneComponents.hpp>
#include <SceneWorld.hpp>

#include <doctest/doctest.h>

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

// Runs the player on a stick for a time.
inline void runHost(Field& field, glm::vec2 stick, float seconds) {
  field.actors().host().setInput({.stick = stick, .run = true});
  run(field, seconds);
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

// A field on the plain room, its player at the origin.
struct RoomField {
  RoomField() { field.enterMapAt(map, at(0.0F, 0.0F)); }

  scene::World world;
  Field field{world, originalRules()};
  const MapDocument map = roomMap("room");
};

struct PartnerWalk {
  bool ran = false;
  bool walked = false;
};

// Ticks while the partner walks, up to a number of frames, and tells how it moved.
inline PartnerWalk tickWhileWalking(Field& field, int frames) {
  PartnerWalk walk;
  for (int i = 0; i < frames && field.actors().care().walking(); ++i) {
    field.tick(Tick);
    walk.ran = walk.ran || field.actors().partner().state().motion == Motion::Run;
    walk.walked = walk.walked || field.actors().partner().state().motion == Motion::Walk;
  }
  return walk;
}

// A town whose exit 2 leads to exit 0 of the house, with no cells of that exit yet.
inline MapDocument houseBoundTown() {
  MapDocument town = roomMap("town");
  town.warps[2].targetMapId = "house";
  town.warps[2].targetExit = 0;
  return town;
}

// The town with the cells of exit 2 at z -1000 to -800.
inline MapDocument townWithExit() {
  MapDocument town = houseBoundTown();
  fill(town, {.column = 50, .row = 40}, {.column = 52, .row = 41}, 112);
  return town;
}

// The same town, entered through exit 2 at the original's (0, 0, 300), facing world +Z.
inline MapDocument townWithSpawnExit() {
  MapDocument town = townWithExit();
  town.warps[2].spawn = {0, 0, 300};
  town.warps[2].targetMap = 218;
  return town;
}

// Walk and run clips that never move the partner.
inline assets::ClipMotions stillPartnerClips() {
  return {{2, {.steps = {{}, {}}, .repeatFrom = 1}}, {4, {.steps = {{}, {}}, .repeatFrom = 1}}};
}

// How near the partner stops when it walks, and when it runs, up to the player.
inline float partnerWalkRange(const Field& field) {
  return field.rules().partner.walkDistance * field.rules().partner.mover.radius;
}

inline float partnerRunRange(const Field& field) {
  return field.rules().partner.runDistance * field.rules().partner.mover.radius;
}

// The yaw that faces the partner to the player.
inline float yawToPlayer(const Field& field) {
  return assets::yawOfDirection(field.actors().host().state().position -
                                field.actors().partner().state().position);
}

inline float partnerDistance(const Field& field) {
  const glm::vec3 delta =
      field.actors().partner().state().position - field.actors().host().state().position;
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

// Ticks until a map change or a number of frames (5 seconds by default).
inline std::optional<MapChange> tickToChange(Field& field, int frames = 300) {
  std::optional<MapChange> change;
  for (int i = 0; i < frames && !change; ++i) {
    field.tick(Tick);
    change = field.transition().takeMapChange();
  }
  return change;
}

// The house, whose door cells (value 51) are by its south wall.
inline MapDocument houseWithDoor() {
  MapDocument house = roomMap("house");
  fill(house, {.column = 46, .row = 65}, {.column = 53, .row = 66}, 51);
  return house;
}

// Walks toward the camera (world +Z) from the middle of the house until a map change or 5 seconds.
inline std::optional<MapChange> walkSouth(Field& field, const assets::MapDocument& house) {
  field.enterMapAt(house, at(0.0F, 1200.0F));
  field.actors().host().setInput({.stick = {0.0F, -1.0F}});
  return tickToChange(field);
}

// Ticks a number of frames and gives the trigger steps taken on them.
inline std::vector<TriggerStep> tickSteps(Field& field, int frames) {
  std::vector<TriggerStep> steps;
  for (int i = 0; i < frames; ++i) {
    field.tick(Tick);
    steps.insert(steps.end(), field.triggers().events().triggerSteps().begin(),
                 field.triggers().events().triggerSteps().end());
  }
  return steps;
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

// The room with a pillar of 3 x 3 wall cells around world (1050, 1050).
inline MapDocument pillarRoom() {
  MapDocument map = roomMap("room");
  fill(map, {.column = 59, .row = 59}, {.column = 61, .row = 61}, Blocked);
  return map;
}

inline float groundDistance(glm::vec3 a, glm::vec3 b) {
  return std::hypot(a.x - b.x, a.z - b.z);
}

inline bool spawnNpc(Field& field, std::size_t slot) {
  return field.npcs().spawn(
      {.slot = slot, .species = 1, .autotalk = false, .model = "npc", .radius = 100.0F});
}

// A field on the pillar room with NPC 6 standing in the pillar's middle, the player at
// world (-1000, -1000).
struct PillarNpcField {
  PillarNpcField() {
    MapDocument map = pillarRoom();
    const std::size_t slot = addNpc(map, 1050.0F, 1050.0F, 6);
    field.enterMapAt(map, at(-1000.0F, -1000.0F));
    REQUIRE(spawnNpc(field, slot));
  }

  scene::World world;
  Field field{world, originalRules()};
};

// A field on the room with NPC 7 at world (1000, 0), whose path has more parts than its one
// waypoint, the player at world (-1500, 1500).
struct PathNpcField {
  PathNpcField() {
    MapDocument map = roomMap("room");
    slot = addNpc(map, 1000.0F, 0.0F, 7);
    map.npcs[slot].aiSections = {0, 0, 1, -1, -1, -1, -1, -1};
    map.npcs[slot].waypoints = {{1, 0, 0}};
    field.enterMapAt(map, at(-1500.0F, 0.0F, 1500.0F));
    REQUIRE(spawnNpc(field, slot));
  }

  scene::World world;
  Field field{world, originalRules()};
  std::size_t slot = 0;
};

inline GroundSquare squareAt(glm::vec3 position, float half) {
  return {.centre = {position.x, position.z}, .half = half};
}

inline void placeAt(scene::World& world, scene::Entity entity, float x, float z) {
  scene::place(world.registry().get<scene::Transform>(entity), {x, 0.0F, z}, 0.0F);
}

} // namespace dwe::game::field::testing
