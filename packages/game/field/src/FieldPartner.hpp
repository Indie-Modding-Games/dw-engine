#pragma once

#include <ClipMotion.hpp>
#include <FieldBodies.hpp>
#include <FieldInput.hpp>
#include <FollowBody.hpp>
#include <PartnerCues.hpp>
#include <PartnerPlacement.hpp>

#include <cstddef>
#include <cstdint>
#include <optional>

namespace dwe::game::field {

class Field;

// The host's partner on the field, following the player (PartnerFollow) on frames of the original.
class FieldPartner {
public:
  FieldPartner(Field& field, const FieldBodies& bodies);

  [[nodiscard]] CharacterState state() const;
  [[nodiscard]] scene::Entity entity() const { return bodies_->partner; }
  // The partner's clips by the original's animation ids, with the root motion it walks by
  // (anim.c: applyRootMomentum). Without them it walks and runs at its rules' speeds.
  void setClips(assets::ClipMotions clips);
  // The clip the partner plays while it follows the player, or while a script holds it (its idle
  // clip 0 from the hold's start, partner.c: partnerTickIdle), by the original's id; nothing while
  // something else moves it (a care scene, making room).
  [[nodiscard]] std::optional<PartnerClip> followClip() const;
  // Starts the partner's `clip` on its frame `frame` where it stands, with `fraction` of a unit
  // carried (the original's axes, 1/32768ths): where a trace of the original catches it in the
  // middle of a clip (the console's place command).
  void playFrom(std::int32_t clip, std::size_t frame, OriginalPoint fraction);
  // The frames' follow steps; between frames the partner keeps its last clip.
  void moveFrames(std::int32_t frames);
  [[nodiscard]] auto& follow(this auto& self) { return self.body_.follow(); }
  [[nodiscard]] auto& body(this auto& self) { return self.body_; }
  // Whether the follow moved the partner on its last frame.
  [[nodiscard]] auto& following(this auto& self) { return self.following_; }
  [[nodiscard]] auto& cues(this auto& self) { return self.cues_; }
  [[nodiscard]] auto& placement(this auto& self) { return self.placement_; }

private:
  Field* field_;
  const FieldBodies* bodies_;
  FollowBody body_;
  bool following_ = false;
  PartnerCues cues_;
  PartnerPlacement placement_;
};

} // namespace dwe::game::field
