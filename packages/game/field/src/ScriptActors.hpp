#pragma once

#include <CoreMath.hpp>
#include <FieldBodies.hpp>
#include <SceneWorld.hpp>
#include <ScriptedMotion.hpp>

#include <cstdint>
#include <optional>

namespace dwe::game::field {

// The characters a script holds: their scripted moves, places, facings and clips, and the clips
// that carry them by their root motion.
class ScriptActors {
public:
  explicit ScriptActors(const FieldBodies& bodies) : bodies_(&bodies) {}

  // A held character's scripted move, place, facing and clip. A place farther than half a cell
  // and a turn of more than an eighth are a jump, drawn at once; nearer ones are drawn as a move
  // over the tick.
  void drive(scene::Entity entity, glm::vec3 velocity,
             ScriptGlide glide = ScriptGlide::ReplacesClipMotion);
  void place(scene::Entity entity, glm::vec3 position);
  void turn(scene::Entity entity, float yaw);
  // The clip also carries the character by its root motion (moveByClip), as anim.c's
  // tickAnimation runs on the player, the partner and every NPC each frame.
  void animate(scene::Entity entity, std::uint32_t clip);
  // The held character's motion picks its clip again, as before any animate.
  void releaseClip(scene::Entity entity);
  // The character stands with no clip, glide or root step left on it, still held if it was
  // (tamer.c: setupTamerOnWarp, partner_impl.c: setupPartnerOnWarp: startAnimation 0).
  void stand(scene::Entity entity);
  // `clip` carries the character by its root motion from its first frame, one step each frame of
  // the original, along where it faces and with no collision test (anim.c: startAnimation sets
  // animFlag 1, tickAnimation, applyRootMomentum), until it ends or a script glides the character
  // (drive); only holdClipInPlace stops its steps. The character needs CharacterClipMotions.
  void moveByClip(scene::Entity entity, std::optional<std::uint32_t> clip);
  // The clip the character plays keeps its frames but stops (or starts again) carrying it (anim.c:
  // applyRootMomentum skips the step while animFlag 2 is set). A new clip carries it again, as
  // startAnimation resets animFlag.
  void holdClipInPlace(scene::Entity entity, bool held);
  // The clip a script plays on a character now (ScriptedActor), nothing while its motion picks it.
  [[nodiscard]] std::optional<PlayedClip> clipOf(scene::Entity entity) const;
  // A co-op body plays the clip its owner's script plays on it, or its motion's again with none.
  void showOwnerClip(scene::Entity entity, std::optional<PlayedClip> clip);
  // A character's clip momentum on the ground, forward along its facing (anim.c; map.c:
  // entityMoveForward); none without a clip that carries it or on the clip's first frame.
  [[nodiscard]] glm::vec2 clipMomentum(scene::Entity entity) const;
  // The held characters glide where the script drives them, and the clips carry theirs.
  void tick(float seconds);
  // The characters a clip carries (moveByClip) take their frames' root steps (anim.c:
  // tickAnimation from tamerTickOverworld, partnerTickOverworld and NPCEntityTickOverworld).
  void applyClipRootMotion(float seconds);

private:
  const FieldBodies* bodies_;
};

} // namespace dwe::game::field
