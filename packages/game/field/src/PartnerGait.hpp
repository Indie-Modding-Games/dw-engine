#pragma once

#include <PartnerBody.hpp>
#include <PartnerFrame.hpp>

#include <cstdint>
#include <functional>

namespace dwe::game::field {

// The partner's clip by its distance to the player (partner.c: partnerTickWalking): it runs when
// far, walks when near and stands close by, where after a while it plays its gesture.
class PartnerGait {
public:
  // partner.c: EMOTION_ANIM_TIMEOUT: once it stops it stands from 1 to `plays` plays of its idle
  // clip before its gesture (randomLimit(5) + 1).
  void setGestureWait(std::int32_t plays) { gesturePlays_ = plays; }
  // Standing, as a script or a map change puts it.
  void reset();
  // PARTNER_ANIMATION: the clip it wants from now on.
  void want(std::int32_t clip) { wanted_ = clip; }
  // One frame at `closeness` (PartnerSteps::closeness); `stepMeetsPlayer` tells whether the clip's
  // next step runs into the player.
  void tick(const PartnerFrame& frame, std::int32_t closeness, PartnerBody& body,
            const std::function<bool()>& stepMeetsPlayer);

private:
  void run(const PartnerMood& mood, PartnerBody& body);
  void walk(const PartnerMood& mood, PartnerBody& body);
  void stand(const PartnerFrame& frame, PartnerBody& body,
             const std::function<bool()>& stepMeetsPlayer);
  void setIdle(const PartnerMood& mood, PartnerBody& body);
  void setSlowWalking(const PartnerMood& mood, PartnerBody& body);
  void updateConditionAnimation(const PartnerMood& mood, PartnerBody& body);
  void pickEmotionWait(const PartnerFrame& frame);

  // PARTNER_ANIMATION: the clip partnerTickWalking wants.
  std::int32_t wanted_ = PartnerIdleClip;
  // IS_STANDING_STILL, STOP_DISTANCE_TIMER, EMOTION_ANIM_TIMEOUT.
  std::int32_t standing_ = 0;
  std::int32_t stopFrames_ = 0;
  std::int32_t emotionPlays_ = -1;
  std::int32_t gesturePlays_ = 5;
};

} // namespace dwe::game::field
