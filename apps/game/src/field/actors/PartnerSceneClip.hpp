#pragma once

#include <dwe/game/field/field.hpp>

#include <glm/vec3.hpp>

#include <cstdint>
#include <optional>

namespace dwe::app {

struct FieldCast;
struct FieldCore;
struct PartnerFollowLookState;

struct PartnerSceneClipState {
  // The partner's scene clip, and whether its actor plays it already (a new model's does not).
  std::optional<std::uint32_t> partnerClip;
  std::uint32_t partnerClipStarts = 0;
  bool partnerClipStarted = false;
  bool partnerClipPlays = false;
  bool partnerClipMoves = false;
  // Where the partner stood when a clip played once started (playPartnerClipOnce).
  std::optional<glm::vec3> partnerClipOnceAt;
};

class PartnerSceneClip {
public:
  PartnerSceneClip(FieldCore& core, FieldCast& cast, PartnerFollowLookState& partnerFollowLookState,
                   PartnerSceneClipState& state)
      : core_(core), cast_(cast), partnerFollowLookState_(partnerFollowLookState), state_(state) {}
  // Plays this clip of the partner (by the original's id, startAnimation) instead of the one its
  // motion picks, until nothing gives the partner back to its motion. A clip the model lacks is
  // logged and the partner keeps its motion. With `moves` the clip's root motion carries the
  // partner over the ground, turned to where it faces (anim.c: applyRootMomentum), as the sleep's
  // lie-down does; without it the partner stays where it stands.
  void playPartnerClip(std::optional<std::uint32_t> clipId, bool moves = false);
  // Whether the partner's scene clip has reached the end of its first pass (animFrame ==
  // frameCount), one that repeats too.
  [[nodiscard]] bool partnerClipFinished() const;
  // Frames of the original left in the partner's scene clip, all its rounds counted (anim.c:
  // frameCount - animFrame): infinite before it starts, 0 or less once it has ended, and 0 for a
  // clip the model lacks.
  [[nodiscard]] double partnerClipFramesLeft() const;
  // Plays the partner's clip once with no scene waiting for it, as the original's partner does
  // back in its normal state (partner_impl.c: partnerHandleFoodFeed, clip 0xb): the partner goes
  // back to its motion once the clip ends or the field moves it.
  void playPartnerClipOnce(std::uint32_t clipId);
  [[nodiscard]] std::optional<game::field::PlayedClip> partnerSceneClip() const;
  void animatePartnerClip(double seconds);
  void releasePartnerClipOnce();

private:
  FieldCore& core_;
  FieldCast& cast_;
  PartnerFollowLookState& partnerFollowLookState_;
  PartnerSceneClipState& state_;
};

} // namespace dwe::app
