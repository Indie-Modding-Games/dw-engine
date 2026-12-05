#pragma once

#include <ClipMotion.hpp>
#include <CoreMath.hpp>

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>

namespace dwe::game::field {

// A clip a script plays on a character (ScriptedActor) and how many times one was started.
struct PlayedClip {
  std::uint32_t clip = 0;
  std::uint32_t starts = 0;

  friend bool operator==(const PlayedClip&, const PlayedClip&) = default;
};

// How a script's glide goes with the root motion of the clip the character plays (moveByClip): a
// scripted walk's glide stands for it, a scripted move's adds to it.
enum class ScriptGlide : std::uint8_t { ReplacesClipMotion, AddsToClipMotion };

// A character a script holds (script_interp.c: scriptSetEntityWalking, scriptStartAnimation): it
// glides at `velocity` (world units a second) with no collision, and plays `clip` (the original's
// animation id) instead of the clip of its motion.
struct ScriptedActor {
  glm::vec3 velocity{};
  ScriptGlide glide = ScriptGlide::ReplacesClipMotion;
  std::optional<std::uint32_t> clip;
  // How many times a script started a clip: anim.c: startAnimation restarts even the clip that
  // plays, as each push of the gym's log does.
  std::uint32_t starts = 0;
};

// The root motion of every clip of a character's model (anim.c: tickMomentum): the app gives it
// to the player and the NPCs once their models are in, setPartnerClips to the partner.
struct CharacterClipMotions {
  std::shared_ptr<const assets::ClipMotions> clips;
};

// A clip that carries its character by its root motion (Field::moveByClip): the clip's frame and
// the time toward the next frame.
struct ClipRootMotion {
  std::uint32_t clip = 0;
  std::size_t frame = 0;
  float seconds = 0.0F;
  // anim.c: animFlag 2: the clip plays on, but its root motion does not carry the character.
  bool held = false;
};

// One original frame of a clip's root motion (anim.c: tickAnimation, applyRootMomentum): the step
// of the clip's frame `frame` along the facing `yaw`, in world units. Nothing once a clip that
// does not repeat has ended.
std::optional<glm::vec3> clipRootStep(const assets::ClipMotion& clip, std::size_t frame, float yaw);

} // namespace dwe::game::field
