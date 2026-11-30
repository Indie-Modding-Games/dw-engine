#pragma once

#include <dwe/assets/map_document.hpp>
#include <dwe/core/math.hpp>
#include <dwe/game/field/rules.hpp>
#include <dwe/scene/components.hpp>
#include <dwe/scene/world.hpp>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <utility>
#include <vector>

// The map's NPCs on the field (overworld.c: loadMapDigimon, scriptSetDigimon,
// NPCEntityTickOverworld; map.c: entityCheckCollision, collisionGrace): the story puts them on the
// map from the map's NPC records, they walk their waypoint paths, block and are blocked by the
// other characters, and report the touches and talks that run their script section.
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

struct NpcSurroundings {
  GroundSquare player;
  GroundSquare partner;
  std::vector<GroundSquare> otherPlayers;
  // Whether the player moves freely (TAMER_STATE 0): only then does an NPC's touch count.
  bool playerFree = false;
};

// The first entity instance an NPC takes: 0 is the player and 1 the partner (overworld.c:
// ENTITY_TABLE, the scripts' move slots).
inline constexpr std::size_t FirstNpcInstance = 2;

class FieldNpcs {
public:
  // The world must outlive the NPCs.
  FieldNpcs(scene::World& world, NpcRules rules, float frameSeconds);

  // A new map: the NPCs of the last one go (overworld.c: removeMapEntities) and the map's records
  // are the ones the story can put on the map.
  void enterMap(std::span<const assets::MapNpc> records);

  // The map's NPC record in a slot, or nothing.
  [[nodiscard]] const assets::MapNpc* record(std::size_t slot) const;

  // Puts the record's NPC on the map at its place, replacing the one in that slot. False, and
  // nothing changes, when the record is of another species or there is no such record.
  bool spawn(const NpcSpawn& spawn);
  // Takes an NPC off the map (scriptUnloadEntity). False when no NPC has that script id.
  bool unload(std::int32_t scriptId);
  // set_autotalk. False when no NPC has that script id.
  bool setAutotalk(std::int32_t scriptId, bool autotalk);
  // The entity of an NPC on the map, by script id (script_value.c: scriptIdToEntityId).
  [[nodiscard]] std::optional<scene::Entity> entityOf(std::int32_t scriptId) const;
  // Where an NPC on the map stands now, in world axes, by script id.
  [[nodiscard]] std::optional<glm::vec3> positionOf(std::int32_t scriptId) const;
  // The record of the NPC on the map with that script id, or nothing: a map can hold several
  // records with one script id (a shop's keepers), and only the spawned one is the character
  // (script_value.c: getSpeakerName reads ENTITY_TABLE[scriptIdToEntityId(id)]->type).
  [[nodiscard]] const assets::MapNpc* recordOf(std::int32_t scriptId) const;
  // Its entity instance, FirstNpcInstance + its record's slot (the scripts' move slot).
  [[nodiscard]] std::optional<std::size_t> instanceOf(std::int32_t scriptId) const;

  // The same by the NPC's slot (its map record), for what tells apart NPCs that share a script id
  // (a map's wild NPCs of one species): the battle's fighters, which are entities (btl.c:
  // handleBattleStart fills COMBAT_DATA.player.entityIds). Nothing when that slot's NPC is not on
  // the map.
  [[nodiscard]] std::optional<scene::Entity> entityAt(std::size_t slot) const;
  [[nodiscard]] std::optional<glm::vec3> positionAt(std::size_t slot) const;
  // Takes the slot's NPC off the map; false when it is not on it.
  bool unloadAt(std::size_t slot);
  // A battle takes the slot's NPC off the map until the map loads again (btl.c:
  // handleBattleStart:277, battle_setup.c:316, battle_main.c:783-808: isOnMap 0): unloadAt, and
  // the slot is remembered (goneUntilReload) until a script puts it back or the map changes.
  bool takeOffUntilReload(std::size_t slot);
  // The slots a battle took off this visit of the map, ascending (the save keeps them).
  [[nodiscard]] std::span<const std::size_t> goneUntilReload() const { return gone_; }
  // A load of a game saved on this map (an engine rule: the original saves only where no battle
  // took anyone off): the slots the save kept stay off for the rest of the visit, as if the game
  // had never left it. Those on the map go now and nothing spawns them again until the map
  // changes, the map-head section's spawns included.
  void keepOffUntilReload(std::span<const std::size_t> slots);
  // restartPath by slot.
  bool restartPathAt(std::size_t slot);
  // The slot of the NPC on an entity, or nothing.
  [[nodiscard]] std::optional<std::size_t> slotOf(scene::Entity entity) const;

  [[nodiscard]] std::vector<NpcPose> poses() const;
  // A co-op guest shows the host's pose: path and reactions stop until let go; a script's hold or
  // animation still comes first. False when no NPC is in the pose's slot.
  bool mirror(const NpcPose& pose);
  bool releaseMirror(std::size_t slot);
  void releaseMirrors();
  [[nodiscard]] bool mirrored(std::size_t slot) const;

  // Holds an NPC still for a script, or lets it go (overworld.c: setMovementEnabled, stopAnim):
  // held, it stands idle; holding it starts its path over (clearMapAITable). False when no NPC has
  // that script id.
  bool hold(std::int32_t scriptId, bool held);
  // The same for every NPC on the map (setMovementEnabled(-1, ...)).
  void holdAll(bool held);
  // A script plays the NPC's animation `animation` (overworld.c: setActiveAnim, NPC_ACTIVE_ANIM):
  // while it is not 0 the NPC's own tick leaves it to the script. False when no NPC has that
  // script id.
  bool setScriptedAnimation(std::int32_t scriptId, std::int32_t animation);

  // Whether the NPC on this entity shows in the window (entity.isOnScreen, which overworld.c:
  // NPCEntityTickOverworld works out at the end of each of its ticks with entityIsOffScreen). One
  // that does not is out of every collision and touch until it shows again (utils2.c: isInvisible,
  // as map.c: entityCheckCollision asks it). An NPC shows until the field's view says otherwise.
  void setOnScreen(scene::Entity entity, bool onScreen);

  // The NPCs with HP left (map.c: entityCheckCollision skips the others), by slot, on screen or
  // not: the state trace lists them all.
  [[nodiscard]] std::vector<NpcBody> bodies() const;
  // The animation a script left on an NPC (setScriptedAnimation), or nothing without such an NPC.
  [[nodiscard]] std::optional<std::int32_t> scriptedAnimationOf(std::int32_t scriptId) const;
  // Whether a script holds an NPC still (hold), or nothing without such an NPC.
  [[nodiscard]] std::optional<bool> heldOf(std::int32_t scriptId) const;
  // Starts an NPC's path and reaction to the player over, as a hold does (clearMapAITable), after
  // something else moved it. False when no NPC has that script id.
  bool restartPath(std::int32_t scriptId);
  // Whether an NPC was put on the map or let go since the last call: the field then checks that
  // nobody stands in anybody (Field::releaseHandoff).
  [[nodiscard]] bool takeArrivals() { return std::exchange(arrivals_, false); }

  // Whether a character moving from `from` to `to` walks into an NPC (map.c:
  // entityCheckEntityCollision): its square at `to` overlaps an NPC's it was not getting away from.
  [[nodiscard]] bool blocks(glm::vec3 from, glm::vec3 to, float half) const;
  // Whether a character's square at `at` overlaps a solid NPC's.
  [[nodiscard]] bool overlaps(glm::vec3 at, float half) const;

  // The player's side (tamer.c: checkMapInteraction): the NPC under the player's square, reaching
  // talkReach further the way it faces when confirm is pressed while standing. A touch when it has
  // autotalk, a talk when confirm is pressed and it has not. With `generous` (Field::
  // setGenerousTalk), a confirm reaches GenerousTalkAround further on every side and
  // GenerousTalkAhead the way it faces, standing or not.
  void touchFromPlayer(GroundSquare player, glm::vec2 facing, bool standing, bool confirm,
                       bool generous = false);
  // Whether a confirm pressed now, standing, would talk to an NPC (touchFromPlayer, no contact).
  [[nodiscard]] bool canTalkTo(GroundSquare player, glm::vec2 facing, bool generous = false) const;

  // One tick of every NPC: its waypoint path, its move with the collision of the map and the other
  // characters, and its touch of the player.
  void tick(float seconds, const assets::MapCollision& collision,
            const NpcSurroundings& surroundings);

  // Starts a tick of every NPC's transform, so it is drawn between this tick's start and end.
  void beginTick();

  // The touches and talks since clearContacts.
  [[nodiscard]] std::span<const NpcContact> contacts() const { return contacts_; }
  void clearContacts() { contacts_.clear(); }

private:
  // What stopped an NPC's last move (NPC_COLLISION_STATE: -1, 0, 1, 2-9, 10).
  enum class Blocker : std::uint8_t { None, Player, Partner, Npc, Wall };

  struct Npc {
    std::size_t slot = 0;
    std::int32_t scriptId = 0;
    scene::Entity entity{};
    float half = 0.0F;
    bool autotalk = false;
    // map.c: entityCheckCollision skips NPCs with no HP left.
    bool solid = true;
    // entity.isOnScreen: off screen, utils2.c: isInvisible takes it out of the collision too.
    bool onScreen = true;
    // The waypoint path (MapDigimonEntity.path, hasWaypointTarget, waypointWaitTimer).
    std::size_t activeSection = 0;
    bool hasTarget = false;
    float waitSeconds = 0.0F;
    glm::vec3 target{};
    scene::Motion motion = scene::Motion::Idle;
    Blocker blocker = Blocker::None;
    // Held by a script (MapDigimonEntity.stopAnim) and the script's animation (NPC_ACTIVE_ANIM).
    bool held = false;
    std::int32_t scriptedAnimation = 0;
    // How far it is in its reaction to the player (MapDigimonEntity.lookAtTamerState): 0 while it
    // has not seen the player, and its path runs only then.
    std::uint8_t trackState = 0;
    bool mirrored = false;
  };

  // The first NPC the player's square meets, stretched as a confirm stretches it when `stretched`.
  [[nodiscard]] const Npc* inReach(GroundSquare player, glm::vec2 facing, bool stretched,
                                   bool generous) const;
  [[nodiscard]] Npc* find(std::int32_t scriptId);
  [[nodiscard]] const Npc* find(std::int32_t scriptId) const;
  [[nodiscard]] const Npc* findSlot(std::size_t slot) const;
  void remove(std::size_t index);
  void setHeld(Npc& npc, bool held);
  static void restart(Npc& npc);
  void tickPath(Npc& npc, float seconds);
  // overworld.c:1247-1303: the reaction of the NPC's follow mode, if the rules have one.
  [[nodiscard]] static const NpcTrackingMode* trackingOf(const NpcTrackingRules& tracking,
                                                         const assets::MapNpc& record);
  [[nodiscard]] bool sees(const Npc& npc, const assets::MapNpc& record,
                          const NpcTrackingRules& tracking, NpcSpot spot, glm::vec2 player) const;
  // The player the NPC goes after: of those on the map, the nearest it sees, or once it reacts the
  // nearest of all.
  [[nodiscard]] glm::vec2 quarry(const Npc& npc, const assets::MapNpc& record,
                                 const NpcTrackingRules& tracking, NpcSpot spot,
                                 const NpcSurroundings& surroundings) const;
  void track(Npc& npc, const assets::MapNpc& record, const NpcTrackingRules& tracking,
             const NpcTrackingMode& mode, glm::vec2 player, float seconds);
  void look(Npc& npc, const assets::MapNpc& record, const NpcTrackingRules& tracking,
            glm::vec2 player, float seconds);
  void chase(Npc& npc, const assets::MapNpc& record, const NpcTrackingRules& tracking,
             glm::vec2 player, float seconds);
  void follow(Npc& npc, const assets::MapNpc& record, const NpcTrackingRules& tracking,
              NpcGait gait, glm::vec2 player, float seconds);
  // getRotationDifference and rotateEntity at the NPC's turn speed, unless it is blocked.
  void turnTo(Npc& npc, glm::vec3 target, float seconds);
  // Whether the NPC stands on its target's collision cell (getModelTile).
  [[nodiscard]] bool reachedTarget(const Npc& npc) const;
  // Whether it waited this many of the original's frames, counting this tick.
  [[nodiscard]] bool waited(Npc& npc, std::int32_t frames, float seconds) const;
  static void setTrackState(Npc& npc, std::uint8_t state);
  void waitOnPath(Npc& npc, const assets::MapNpc& record, float seconds) const;
  void walkOnPath(Npc& npc, const assets::MapNpc& record, scene::Motion motion, float seconds);
  void move(Npc& npc, float seconds, const assets::MapCollision& collision,
            const NpcSurroundings& surroundings);
  [[nodiscard]] Blocker probe(const Npc& npc, glm::vec2 step, const assets::MapCollision& collision,
                              const NpcSurroundings& surroundings) const;
  void turnFromBlock(Npc& npc, float seconds, const assets::MapCollision& collision,
                     const NpcSurroundings& surroundings);
  [[nodiscard]] GroundSquare squareOf(const Npc& npc) const;
  // Whether the others collide with the NPC (map.c: entityCheckCollision): it has HP left and it
  // is not invisible (utils2.c: isInvisible).
  [[nodiscard]] static bool collides(const Npc& npc) { return npc.solid && npc.onScreen; }
  [[nodiscard]] float speedOf(scene::Motion motion) const;

  scene::World* world_;
  NpcRules rules_;
  float frameSeconds_;
  std::vector<assets::MapNpc> records_;
  std::vector<Npc> npcs_;
  // takeOffUntilReload's slots, and keepOffUntilReload's, which nothing spawns again.
  std::vector<std::size_t> gone_;
  std::vector<std::size_t> keptOff_;
  std::vector<NpcContact> contacts_;
  bool arrivals_ = false;
};

} // namespace dwe::game::field
