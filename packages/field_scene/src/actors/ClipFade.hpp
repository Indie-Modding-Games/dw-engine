#pragma once

#include <AnimationPlayer.hpp>
#include <CoreMath.hpp>
#include <ModelData.hpp>

#include <cstdint>
#include <optional>
#include <span>

namespace dwe::app {

struct FieldActor;
struct FieldCore;

// How long the drawing takes from one clip to the next, by the clip that starts (the original's
// frames are 1/20 s): 2.5 frames on the field and between the battle's stances, 2 into a
// technique, none into a hit so that the blow lands sharp.
inline constexpr float FieldClipFadeSeconds = 0.125F;
inline constexpr float StanceClipFadeSeconds = 0.125F;
inline constexpr float TechniqueClipFadeSeconds = 0.1F;
inline constexpr float HitClipFadeSeconds = 0.0F;

[[nodiscard]] float clipFadeSeconds(std::optional<std::uint32_t> clip, bool fighter);

// What a character would be drawn with had nothing to fade: its clip's time and pose, the player's
// or, for a held fighter, its ClipTween's.
struct DrawnClip {
  double time = 0.0;
  std::span<const assets::NodeTransform> nodes;
  // The clip to draw at that time instead of `nodes` (SmoothClips); none draws them.
  const assets::AnimationClip* clip = nullptr;
};

// One drawn frame of a character, for ClipFade::follow.
struct FadeStep {
  // The time the clips ran since the last drawn frame, and how far past it this one is drawn (a
  // held fighter's, between two ticks).
  double seconds = 0.0;
  double ahead = 0.0;
  // Where the character stands.
  glm::vec3 place{0.0F};
  // The drawn frame's number: one missed in between means the character was not on screen.
  std::uint64_t frame = 0;
  // The scene cut to something else this frame.
  bool cut = false;
  // Held by a battle.
  bool fighter = false;
  // The smooth_motion setting: without it nothing fades, nor does a fade under way go on.
  bool smooth = true;
};

// Smooth motion's short blend from the pose on screen to a clip that starts. anim.c:
// startAnimation switches clips at once, and so does the player, whose time and pose the logic
// reads; only the drawing fades.
class ClipFade {
public:
  // A step farther than this is a jump, drawn at once: on the field, what a script's placing takes
  // for one plus what the fastest mover covers; in a battle, PoseGlide's.
  static constexpr float JumpDistance = 50.0F;
  static constexpr float FastestMove = 3000.0F;

  // After the drawn frame moved `player` on.
  void follow(const assets::ModelData& model, const animation::AnimationPlayer& player,
              const DrawnClip& drawn, const FadeStep& step);
  // Whether it has a pose of its own to draw of the clip `player` plays: a blend, or another clip.
  [[nodiscard]] bool draws(const animation::AnimationPlayer& player) const {
    return (fade_.running() || replaces_) && player.clip() == clip_;
  }
  // The pose on screen, and its joint matrices while it draws.
  [[nodiscard]] const animation::SkinPose& body() const { return body_.value(); }

private:
  [[nodiscard]] bool jumped(const FadeStep& step) const;

  animation::PoseFade fade_;
  const assets::AnimationClip* clip_ = nullptr;
  double clipTime_ = 0.0;
  double ahead_ = 0.0;
  glm::vec3 place_{0.0F};
  std::uint64_t frame_ = 0;
  bool replaces_ = false;
  std::optional<animation::SkinPose> body_;
};

// Runs the actor's fade after its clip moved on by `seconds`.
void fadeActorClip(const FieldCore& core, FieldActor& actor, double seconds);

} // namespace dwe::app
