#pragma once

#include <ClipMotion.hpp>
#include <PartnerBody.hpp>
#include <PartnerFrame.hpp>
#include <PartnerGait.hpp>
#include <PartnerSteps.hpp>
#include <PartnerTrail.hpp>

#include <cstddef>
#include <cstdint>
#include <utility>

namespace dwe::game::field {

// The partner following the player on the field, frame by frame and in the original's integers
// (map.c: partnerTickCollision, partner.c: partnerTickWalking, anim.c: tickAnimation): it looks
// at the player, or at the oldest cell of its trail while the player is out of its sight, turns
// back when its next step would touch the player, picks its clip by its distance to the player,
// and moves by its clip's root motion along its facing (applyRootMomentum), carrying the fraction
// of a unit as the original does.
class PartnerFollow {
public:
  using Frame = PartnerFrame;

  // `radius` is the partner's (its species' radius in the original's table); `clips` its model's
  // clips by original id. A clip it lacks stands still for a frame.
  explicit PartnerFollow(std::int32_t radius = 120, assets::ClipMotions clips = {});

  void setClips(assets::ClipMotions clips) { body_.setClips(std::move(clips)); }
  void setRadius(std::int32_t radius) { steps_.radius() = radius; }
  [[nodiscard]] std::int32_t radius() const { return steps_.radius(); }
  void setGestureWait(std::int32_t plays) { gait_.setGestureWait(plays); }

  // Puts the partner at `at` facing `rotation` (4096 a turn), on a whole unit, standing (as a
  // script or a map change puts it: startAnimation takes the location as it is).
  void place(OriginalPoint at, std::int32_t rotation);
  // Starts `clip` on its frame `frame` (0 the frame it starts) with `fraction` of a unit
  // (1/32768ths) carried on each axis: a run that starts where a trace of the original starts.
  void playFrom(std::int32_t clip, std::size_t frame, OriginalPoint fraction = {});
  // partner.c: partnerTickIdle: held by a script (partner state 11), the partner starts its idle
  // clip 0 once and stands on it; the clip partnerTickWalking wants (PARTNER_ANIMATION) is kept for
  // when the script lets it go.
  void standHeld() { body_.start(PartnerIdleClip); }

  // One frame of the original (20 a second).
  void tick(const Frame& frame);

  [[nodiscard]] OriginalPoint position() const { return body_.position(); }
  [[nodiscard]] std::int32_t rotation() const { return body_.rotation(); }
  [[nodiscard]] PartnerClip clip() const { return body_.clip(); }
  [[nodiscard]] auto& trail(this auto& self) { return self.trail_; }

private:
  void face(const Frame& frame);

  PartnerSteps steps_;
  PartnerBody body_;
  PartnerGait gait_;
  PartnerTrail trail_;
};

} // namespace dwe::game::field
