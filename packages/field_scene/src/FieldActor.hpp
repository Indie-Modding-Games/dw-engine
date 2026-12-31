#pragma once

#include <AnimationChibi.hpp>
#include <AnimationPlayer.hpp>
#include <CharacterModel.hpp>
#include <Field.hpp>
#include <FighterFigure.hpp>
#include <ModelRenderer.hpp>
#include <SceneComponents.hpp>
#include <SceneWorld.hpp>

#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

#include <cstdint>
#include <map>
#include <memory>
#include <optional>

#include "actors/ClipFade.hpp"
#include "battle/BattleGlide.hpp"

namespace dwe::app {

class SmoothClips;

// A character drawn from the game pack's models/<name>.yaml.
struct FieldActor {
  assets::CharacterModel character;
  std::unique_ptr<assets::ModelData> model;
  render::ModelHandle handle;
  std::unique_ptr<animation::AnimationPlayer> player;
  scene::Entity entity{};
  // The ground speeds of field/rules for walk and run, which the clips are played to match.
  float walkSpeed = 0.0F;
  float runSpeed = 0.0F;
  std::optional<scene::Motion> motion;
  // The clip the motion plays.
  std::optional<std::uint32_t> motionClip;
  // The clip a script plays on it (game::field::ScriptedActor), while it plays one.
  std::optional<std::uint32_t> scriptedClip;
  std::uint32_t scriptedStarts = 0;
  // A clip that replaces the motion's (setPlayerClip).
  std::optional<std::uint32_t> heldClip;
  // The battle's hold on it (holdFighter), and the slot it was held by.
  std::optional<FighterFigure> fighter;
  std::optional<std::int32_t> fighterSlot;
  // Where smooth motion draws it while held: gliding between the battle's frames, its clip
  // between the ticks.
  PoseGlide fighterGlide{};
  ClipTween clipTween{};
  // Smooth motion's blend into a clip that starts, over either.
  ClipFade clipFade{};
  // The clips smooth motion draws instead of the model's; none draws the model's own.
  std::shared_ptr<const SmoothClips> smoothClips{};
  // Whether it showed on screen when the battle took it: a battle does not run the field's
  // ticks that work out isOnScreen, so its fighters keep that value (playClipSounds).
  bool shownWhenHeld = false;
  // The slot of its own species bank (stats.current.vabId), where its clips' bank 4 sounds play.
  std::int64_t soundSlot = 0;
  // How the chibi style draws it (chibi_style.hpp), whether its model is the original game's,
  // which the style leaves as it is, and whether its species keeps it out of the style.
  animation::ChibiRig chibi{};
  bool originalModel = true;
  bool chibiOptOut = false;
  // The partner made with clips of another species' skeleton (animations/partner_clips): its
  // technique effects name that species' joints, and they go on these of its own.
  std::map<std::int32_t, std::int32_t> effectJoints{};
};
// How an actor is drawn besides its pose: its size, its tint, its palette lifted toward white,
// the bones left out (a bit each) and whether a mist may hide it.
struct ActorLook {
  glm::vec3 scale{1.0F};
  glm::vec4 tint{1.0F};
  glm::vec3 lift{0.0F};
  std::uint64_t hiddenBones = 0;
  bool additive = false;
  // Kept readable in a thick mist (FieldFrame::shownOverMist).
  bool overMist = false;
};
// What loading a character does with an animation whose clip the model lacks: the player needs
// them all; the partner plays another of its own instead (partner_clip_fallbacks.hpp, for the
// enemies' and characters' models the developer's evolve gives it); an NPC is drawn with the
// clips it has, as the original draws any species on a map.
enum class MissingClips : std::uint8_t { Refuse, StandIn, Drop };
// The clips a species' model lacks and the clip played instead (a ruleset's species patches:
// clips), for showPartnerSpecies. Without it a model must have every partner clip.
using ClipStandIns = std::map<std::uint32_t, std::uint32_t>;
// A co-op battle's other partners (docs/architecture/coop-combat.md §4) are held by this
// slot (below the NPCs' and the stage fighters'): player `owner`'s partner, this game's own when
// the scene draws no other player by that id.
[[nodiscard]] constexpr std::int32_t allyFighterSlot(game::field::PlayerId owner) {
  return -2 - static_cast<std::int32_t>(owner);
}

} // namespace dwe::app
