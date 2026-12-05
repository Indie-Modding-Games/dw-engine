#pragma once

#include <GameClock.hpp>

#include <cstdint>

namespace dwe::session {

class SessionPartnerLead;
struct SessionParts;

// The world's clock as this game runs it: whether it ran, the frames it ran while this game's own
// player stood (a script or a map change of its own), which its partner lives later, and the jump a
// co-op host makes when every player is busy.
class SessionHostClock {
public:
  void reset();
  // Runs the world's clock past a player held by a screen or a script of its own.
  void runPastHeldPlayer(ruleset::GameClock& clock, double realSeconds);
  void addStood(std::int64_t frames) { stoodFrames_ += frames; }
  // The partner lives the frames the world ran while its player stood.
  ruleset::ClockAdvance liveStood(SessionParts& parts, SessionPartnerLead& lead);
  // Runs the clock; a host adds the jump it was asked for.
  ruleset::ClockAdvance advance(ruleset::GameClock& clock, double realSeconds, bool host);
  void jump(std::int64_t frames) { jumpFrames_ += frames; }
  void setRan(bool ran) { ran_ = ran; }
  [[nodiscard]] bool ran() const { return ran_; }
  void setRoamsFree(bool free) { roamsFree_ = free; }
  [[nodiscard]] bool roamsFree() const { return roamsFree_; }

private:
  std::int64_t stoodFrames_ = 0;
  std::int64_t jumpFrames_ = 0;
  bool ran_ = false;
  bool roamsFree_ = false;
};

// Two advances of the clock one after the other.
[[nodiscard]] ruleset::ClockAdvance joined(const ruleset::ClockAdvance& first,
                                           const ruleset::ClockAdvance& second);

} // namespace dwe::session
