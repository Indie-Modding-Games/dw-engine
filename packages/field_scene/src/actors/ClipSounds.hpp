#pragma once

#include <FieldActor.hpp>
#include <SceneWorld.hpp>
#include <SpeciesBox.hpp>
#include <StoryPorts.hpp>

#include <glm/vec3.hpp>

#include <cstdint>
#include <functional>
#include <optional>
#include <string_view>
#include <utility>

namespace dwe::app {

class FieldCamera;
struct FieldCast;
struct FieldCore;

class ClipSounds {
public:
  ClipSounds(FieldCore& core, FieldCast& cast, FieldCamera& fieldCamera)
      : core_(core), cast_(cast), fieldCamera_(fieldCamera) {}
  // Where the field's clips play their sounds (anim.c: tickAnimation, instruction 0x4000), such as
  // the steps of the walk and run clips, the care scenes' and the battle's: the player's always
  // (its isOnScreen stays 1), the partner's and the NPCs' while their species' box shows on screen
  // (map.c: entityIsOffScreen(entity, 320, 240)), the fighters' if they showed when the battle
  // took them. Without it the clips play silent. The sound port must outlive the scene.
  void attachSound(game::story::SoundPort* sound,
                   std::function<std::optional<SpeciesBox>(std::string_view)> box) {
    sound_ = sound;
    speciesBox_ = std::move(box);
  }
  // The slot a map NPC's clips play their own sounds (bank 4) from: stats.current.vabId, which a
  // battle or a scene sets (eab.c: EAB_tickSpawn). Nothing happens for another entity.
  void setNpcSoundSlot(scene::Entity npc, std::int64_t slot);
  // Whether a world point is out of the camera's view with the original's margin around the
  // screen (map.c: isTileOffScreen).
  [[nodiscard]] bool offScreen(glm::vec3 point) const;
  // Plays the sounds the actor's clip just ran through (attachSound).
  void playClipSounds(const FieldActor& actor);
  // map.c: entityIsOffScreen(entity, 320, 240) == 0: a corner of the box the actor's species makes
  // around it shows in the window.
  [[nodiscard]] bool onScreen(const FieldActor& actor) const;
  // The box of the actor's species (none known: an empty box).
  [[nodiscard]] SpeciesBox boxOf(const FieldActor& actor) const;

private:
  FieldCore& core_;
  FieldCast& cast_;
  FieldCamera& fieldCamera_;
  game::story::SoundPort* sound_ = nullptr;
  std::function<std::optional<SpeciesBox>(std::string_view)> speciesBox_;
};

} // namespace dwe::app
