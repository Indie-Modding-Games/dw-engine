#pragma once

#include <CoreMath.hpp>
#include <SceneComponents.hpp>
#include <SceneWorld.hpp>

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

// What the field's NPCs are and report: their spawn requests, contacts, squares, bodies and poses.
namespace dwe::game::field {

// The generous talk range (Field::setGenerousTalk, an engine improvement), in world units. Around:
// a running player stops against an NPC up to one frame's step short of it (870 units a second at
// 20 frames, 43.5), so 45 on every side counts standing next to one from any side, whichever way
// the player faces. Ahead: twice the original's 50 (map.c: entityCheckEntityCollision), a step
// short of an NPC's or a sign's side still counts.
inline constexpr float GenerousTalkAround = 45.0F;
inline constexpr float GenerousTalkAhead = 100.0F;
// How far ahead a confirm reads a sign's cell when the player's own is not one: one collision cell.
inline constexpr float GenerousSignAhead = 100.0F;

// Marks an NPC entity: the script id the story names it by (NPCEntity.scriptId).
struct NpcTag {
  std::int32_t scriptId = 0;
};

// What the story asks for to put an NPC on the map (scriptSetDigimon).
struct NpcSpawn {
  // The NPC record of the map (MapDocument::npcs).
  std::size_t slot = 0;
  // The species the script names: the record's must be the same.
  std::int32_t species = 0;
  // Whether touching it runs its section without confirm.
  bool autotalk = false;
  // The .glb drawn for it, and its collision size (DIGIMON_DATA[type].radius).
  std::string model;
  float radius = 0.0F;
};

// How an NPC's section was asked for.
enum class NpcContactCause : std::uint8_t {
  // An NPC with autotalk and the player touched, from either side.
  Touch,
  // The player pressed confirm at an NPC without autotalk.
  Confirm,
};

// The player touched or talked to an NPC: its section of the map's script should run, if no script
// runs (tamer.c: checkMapInteraction, overworld.c:1305-1340).
struct NpcContact {
  std::int32_t scriptId = 0;
  scene::Entity entity{};
  NpcContactCause cause = NpcContactCause::Touch;
};

// A character's collision square on the ground: centre and half its side (DIGIMON_DATA radius).
struct GroundSquare {
  glm::vec2 centre{};
  float half = 0.0F;
};

// Whether two squares overlap: on both axes the centres are no farther apart than the sum of the
// half sides less `slack` (0: touching counts, as map.c: entityCheckEntityCollision).
[[nodiscard]] bool squaresOverlap(const GroundSquare& a, const GroundSquare& b, float slack = 0.0F);

// Whether `moved`, a square that has just stepped by `step`, runs into `other`, as map.c:
// entityCheckEntityCollision tests any walker but the free player: only the edges on the sides it
// moves toward count, so one walking away from a character it stands against goes on. A step
// component under one unit moves no edge (entityMoveForward's whole units).
[[nodiscard]] bool leadingEdgesTouch(const GroundSquare& moved, glm::vec2 step,
                                     const GroundSquare& other);

// A solid NPC's square on the field, for the checks that look at every character.
struct NpcBody {
  std::int32_t scriptId = 0;
  scene::Entity entity{};
  float half = 0.0F;
};

// The other characters an NPC can bump into.
// What a co-op host's field tells the guests' about its NPCs, by slot.
struct NpcPose {
  std::size_t slot = 0;
  glm::vec3 position{};
  float yaw = 0.0F;
  scene::Motion motion = scene::Motion::Idle;

  bool operator==(const NpcPose&) const = default;
};

// Another player of a co-op game on the map; no enemy notices one still `arriving`.
struct OtherPlayerSpot {
  GroundSquare square;
  bool arriving = false;
};

struct NpcSurroundings {
  GroundSquare player;
  GroundSquare partner;
  std::vector<OtherPlayerSpot> otherPlayers;
  // Whether the player moves freely (TAMER_STATE 0): only then does an NPC's touch count.
  bool playerFree = false;
  // Whether the map is still fading in: the player may already move, but does not see it yet.
  bool fadingIn = false;
};

// The first entity instance an NPC takes: 0 is the player and 1 the partner (overworld.c:
// ENTITY_TABLE, the scripts' move slots).
inline constexpr std::size_t FirstNpcInstance = 2;

} // namespace dwe::game::field
