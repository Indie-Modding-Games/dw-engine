#pragma once

#include <CoreMath.hpp>

#include <cstdint>
#include <optional>

// What the story's moves ask of the field: its characters, named by script id, and its camera and
// map objects. The session implements both on the field.
namespace dwe::game::story {

// The script ids of the player and the partner (script_value.c: scriptIdToEntityId); an NPC has
// the id its map gives it.
inline constexpr std::int64_t PlayerScriptId = 0xFD;
inline constexpr std::int64_t PartnerScriptId = 0xFC;

// How a scripted glide goes with the clip the character plays: a walk stands for the walk clip's
// root motion (tamer.c: tickEntityWalkTo only turns the character, the clip carries it); a move
// adds to it (tickEntityMoveTo and tickEntityMoveToAxis step the position while anim.c:
// tickAnimation still applies the clip's root motion).
enum class Glide : std::uint8_t { Walk, Move };

// The characters the story moves.
class ScriptCharactersPort {
public:
  ScriptCharactersPort() = default;
  ScriptCharactersPort(const ScriptCharactersPort&) = delete;
  ScriptCharactersPort& operator=(const ScriptCharactersPort&) = delete;
  ScriptCharactersPort(ScriptCharactersPort&&) = delete;
  ScriptCharactersPort& operator=(ScriptCharactersPort&&) = delete;
  virtual ~ScriptCharactersPort() = default;

  // The move slot of a character on the map: 0 the player, 1 the partner, from 2 the NPCs;
  // nothing when it is not on the map (script_value.c: scriptIdToEntityId).
  [[nodiscard]] virtual std::optional<std::int64_t> slotOf(std::int64_t character) const = 0;
  [[nodiscard]] virtual glm::vec3 position(std::int64_t character) const = 0;
  [[nodiscard]] virtual float yaw(std::int64_t character) const = 0;
  virtual void turn(std::int64_t character, float yaw) = 0;
  virtual void place(std::int64_t character, glm::vec3 position) = 0;
  // Moves the character at `velocity` (world units a second) with no collision until told
  // otherwise; zero stops it.
  virtual void drive(std::int64_t character, glm::vec3 velocity, Glide glide) = 0;
  // Plays the clip with the original's animation id; the script holds the character until it lets
  // go (tamer.c: tamerSetState, partner.c: partnerSetState).
  virtual void animate(std::int64_t character, std::int64_t animation) = 0;
  // How fast the clip's root carries the character over the ground, world units a second: the
  // original walks a scripted character by its animation (anim.c: applyRootMomentum).
  [[nodiscard]] virtual float groundSpeed(std::int64_t character, std::int64_t animation) const = 0;
  // How fast the character walks or runs on the field, world units a second: a scripted walk goes
  // at it when the clip carries nobody (a form whose model lacks the walk plays a stand-in).
  [[nodiscard]] virtual float fieldSpeed(std::int64_t character, bool running) const = 0;
  // Whether the character, one step of its clip further ahead, would touch another character
  // (map.c: entityCheckCollision).
  [[nodiscard]] virtual bool wouldTouchCharacter(std::int64_t character) const = 0;
  // Makes the NPC's place on the map where it stands now, and shifts its route the same
  // (overworld.c: resetEntityOrigin).
  virtual void resetOrigin(std::int64_t character) = 0;
};

// The camera and the map objects the story moves.
class ScriptScenePort {
public:
  ScriptScenePort() = default;
  ScriptScenePort(const ScriptScenePort&) = delete;
  ScriptScenePort& operator=(const ScriptScenePort&) = delete;
  ScriptScenePort(ScriptScenePort&&) = delete;
  ScriptScenePort& operator=(ScriptScenePort&&) = delete;
  virtual ~ScriptScenePort() = default;

  // Pans the camera's focus to `focus` over `seconds` (map.c: tickCameraMovement).
  virtual void panCamera(glm::vec3 focus, float seconds) = 0;
  [[nodiscard]] virtual bool cameraPanning() const = 0;
  // Moves the camera by `by` (map.c: moveCameraByDiff, which a move with the camera calls each
  // frame with the mover's step).
  virtual void shiftCamera(glm::vec3 by) = 0;
  // Ticks one frame of the turn or slide of a 3D object of the map, toward `direction` (-1 or 1);
  // true when it is done (map_object.c: tickRotateDoor).
  [[nodiscard]] virtual bool turnMapObject(std::int64_t object, std::int64_t direction) = 0;
  // The place of a sprite object of the map in background pixels, nothing when the map has no
  // such object; and moving it (overworld.c: MAP_TILE_DATA.objects, tickMoveObjectTo).
  [[nodiscard]] virtual std::optional<glm::ivec2> mapSpritePosition(std::int64_t object) const = 0;
  virtual void placeMapSprite(std::int64_t object, glm::ivec2 position) = 0;
};

// Both, as the field implements them together.
class ScriptActorsPort : public ScriptCharactersPort, public ScriptScenePort {};

// The rules of the scripted moves, from the field rules.
struct MotionRules {
  // One frame of the original.
  float frameSeconds = 0.0F;
  // How far entity_look_at_entity turns a character each frame, in radians.
  float lookTurnPerFrame = 0.0F;
};

} // namespace dwe::game::story
