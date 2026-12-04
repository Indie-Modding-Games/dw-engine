#pragma once

#include <dwe/game/field/field.hpp>

#include <cstdint>
#include <optional>

namespace dwe::app {

struct FieldCast;

class PlayerSceneClip {
public:
  explicit PlayerSceneClip(FieldCast& cast) : cast_(cast) {}
  // The fishing's hold on the player (FishingScreen): one of the original's clips in place of the
  // walk's, nothing to give the player back to the field.
  void setPlayerClip(std::optional<std::uint32_t> clip);
  // A scene's clip of the player (by the original's id, startAnimation) held as setPlayerClip
  // holds it, but running while the field waits for the scene, as the partner's scene clip does;
  // nothing gives the player back to its motion.
  void playPlayerSceneClip(std::optional<std::uint32_t> clip);
  // Whether the clip setPlayerClip gave still plays.
  [[nodiscard]] bool playerClipPlaying() const;
  // The clip a scene holds the player in (setPlayerClip, playPlayerSceneClip) and the partner's
  // scene clip (playPartnerClip), with how often one started: what the other players of a co-op
  // game draw on them (apps/docs/architecture/multiplayer.md).
  [[nodiscard]] std::optional<game::field::PlayedClip> playerHeldClip() const;
  // Whether that clip has reached the end of its first pass, one that repeats too (animFrame ==
  // frameCount); true without a clip.
  [[nodiscard]] bool playerClipPlayedThrough() const;
  [[nodiscard]] bool holdsSceneClip() const { return playerSceneClip_; }

private:
  FieldCast& cast_;
  // Whether the player's held clip is a scene's (playPlayerSceneClip), which runs while paused.
  bool playerSceneClip_ = false;
  std::uint32_t playerClipStarts_ = 0;
};

} // namespace dwe::app
