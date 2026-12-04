#pragma once

#include <dwe/game/field/partner_follow.hpp>
#include <dwe/game/partner/field_animation.hpp>
#include <dwe/game/partner/state.hpp>
#include <dwe/ruleset/random.hpp>
#include <dwe/scene/components.hpp>

#include <cstdint>
#include <optional>

#include "field/actors/FieldActor.hpp"

namespace dwe::app {

struct FieldCast;
struct FieldCore;

// What the partner shows while something else than the field's follow moves it (a care walk,
// making room; partner.c: partnerTickWalking): the motion it last had, the clip it walks or
// stands with, the gesture under way, how long it has stood (STOP_DISTANCE_TIMER) and how many
// plays of its idle clip it stands before the gesture (EMOTION_ANIM_TIMEOUT).
struct PartnerLook {
  std::optional<scene::Motion> motion;
  game::partner::FieldAnimation base = game::partner::FieldAnimation::Idle;
  std::optional<game::partner::FieldAnimation> gesture;
  double standingSeconds = 0.0;
  std::int32_t idlePlays = 1;
};

struct PartnerFollowLookState {
  PartnerLook partnerLook;
  game::partner::Conditions partnerConditions;
  std::int32_t partnerHappiness = 0;
  // The original rolls the wait with randomLimit; any sequence will do.
  ruleset::Random gestureRandom{0};
  // The start count of the follow's clip the partner plays.
  std::uint32_t partnerFollowStarts = 0;
  // Whether the follow drew the partner's last frame.
  bool partnerFollowDrawn = false;
};

class PartnerFollowLook {
public:
  PartnerFollowLook(FieldCore& core, FieldCast& cast, PartnerFollowLookState& state)
      : core_(core), cast_(cast), state_(state) {}
  // The partner's conditions and happiness, which pick the clips it stands, walks and gestures
  // with (partner.c: setPartnerIdle, setPartnerSlowWalking, updateConditionAnimation).
  void setPartnerMood(const game::partner::Conditions& conditions, std::int32_t happiness);
  // The partner's animation for its motion (partner.c: partnerTickWalking).
  // The partner while the field's follow moves it: the clip it picked; false when something
  // else moves it. `followed`: whether the follow drew the partner's last frame too.
  bool animateFollowingPartner(FieldActor& actor, double seconds, bool followed);
  // What the partner's conditions and happiness say to the field's follow.
  [[nodiscard]] game::field::PartnerMood partnerMood() const;
  game::partner::FieldAnimation partnerAnimation(const FieldActor& actor, scene::Motion motion,
                                                 double seconds);

private:
  FieldCore& core_;
  FieldCast& cast_;
  PartnerFollowLookState& state_;
};

} // namespace dwe::app
