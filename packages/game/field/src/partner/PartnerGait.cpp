#include <PartnerGait.hpp>

namespace dwe::game::field {

namespace {

using Loops = PartnerPlaying::Loops;

bool walking(const PartnerPlaying& clip) {
  return clip.id == PartnerWalkClip || clip.id == PartnerWalkTiredClip;
}

bool standing(const PartnerPlaying& clip) {
  return clip.id == PartnerIdleClip || clip.id == PartnerIdleTiredClip;
}

void finishPass(PartnerPlaying& clip) {
  if (clip.loops == Loops::Forever) {
    clip.loops = Loops::LastPass;
  }
}

} // namespace

void PartnerGait::reset() {
  standing_ = 0;
  stopFrames_ = 0;
  wanted_ = PartnerIdleClip;
}

void PartnerGait::setIdle(const PartnerMood& mood, PartnerBody& body) {
  // partner.c: setPartnerIdle (from the trial version on, it also starts again a partner that was
  // not standing still).
  if ((wanted_ != PartnerIdleClip && wanted_ != PartnerIdleTiredClip) || standing_ != 2) {
    wanted_ = mood.tired ? PartnerIdleTiredClip : PartnerIdleClip;
    body.start(wanted_);
  }
}

void PartnerGait::setSlowWalking(const PartnerMood& mood, PartnerBody& body) {
  wanted_ = mood.tired ? PartnerWalkTiredClip : PartnerWalkClip;
  body.start(wanted_);
}

void PartnerGait::updateConditionAnimation(const PartnerMood& mood, PartnerBody& body) {
  if (mood.gesture) {
    wanted_ = *mood.gesture;
  } else {
    setIdle(mood, body);
  }
}

void PartnerGait::pickEmotionWait(const PartnerFrame& frame) {
  emotionPlays_ = (frame.randomBelow ? frame.randomBelow(gesturePlays_) : 0) + 1;
}

void PartnerGait::run(const PartnerMood& mood, PartnerBody& body) {
  PartnerPlaying& clip = body.playing();
  if (walking(clip) && !mood.unhappy) {
    finishPass(clip);
    if (clip.loops == Loops::None) {
      wanted_ = PartnerRunClip;
    }
  } else if (clip.id != PartnerRunClip && !mood.unhappy) {
    wanted_ = PartnerRunClip;
  } else {
    wanted_ = mood.unhappy ? PartnerWalkClip : PartnerRunClip;
    if (wanted_ != clip.id) {
      body.start(wanted_);
    }
  }
  standing_ = 1;
}

void PartnerGait::walk(const PartnerMood& mood, PartnerBody& body) {
  PartnerPlaying& clip = body.playing();
  if (clip.id == PartnerRunClip) {
    setSlowWalking(mood, body);
  } else if (!walking(clip)) {
    finishPass(clip);
    if (!clip.running) {
      setSlowWalking(mood, body);
    }
  } else if (clip.loops == Loops::None) {
    setSlowWalking(mood, body);
  }
  emotionPlays_ = -1;
  standing_ = 1;
}

void PartnerGait::stand(const PartnerFrame& frame, PartnerBody& body,
                        const std::function<bool()>& stepMeetsPlayer) {
  const PartnerMood& mood = frame.mood;
  // start() renews the clip in place, so this stays the clip under way.
  PartnerPlaying& clip = body.playing();
  if (standing(clip) && standing_ != 2) {
    updateConditionAnimation(mood, body);
  }
  if (clip.id > PartnerIdleTiredClip && clip.id <= PartnerRunClip) {
    clip.held = 0;
    const bool meetsPlayer = stepMeetsPlayer();
    finishPass(clip);
    if (clip.loops == Loops::None || meetsPlayer) {
      pickEmotionWait(frame);
      setIdle(mood, body);
      stopFrames_ = 0;
    }
  }
  if (standing(clip) &&
      stopFrames_ > static_cast<std::int32_t>(body.clipLength(clip.id)) * emotionPlays_) {
    updateConditionAnimation(mood, body);
  }
  if (!standing(clip) && !clip.running) {
    pickEmotionWait(frame);
    setIdle(mood, body);
    stopFrames_ = 0;
  }
  ++stopFrames_;
  standing_ = 2;
}

void PartnerGait::tick(const PartnerFrame& frame, std::int32_t closeness, PartnerBody& body,
                       const std::function<bool()>& stepMeetsPlayer) {
  // partner.c: partnerTickWalking.
  switch (closeness) {
  case 0:
    run(frame.mood, body);
    break;
  case 1:
    walk(frame.mood, body);
    break;
  default:
    stand(frame, body, stepMeetsPlayer);
    break;
  }
  if (wanted_ != body.playing().id) {
    body.start(wanted_);
    stopFrames_ = 0;
  }
}

} // namespace dwe::game::field
