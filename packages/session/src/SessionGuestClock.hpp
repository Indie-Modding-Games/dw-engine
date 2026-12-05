#pragma once

#include <GameClock.hpp>
#include <SessionSharedClock.hpp>

#include <cstdint>
#include <optional>
#include <utility>

namespace dwe::session {

class SessionPartnerLead;
struct SessionParts;

// A co-op guest's clock: it follows the world's (the host's) as it hears it.
class SessionGuestClock {
public:
  void hear(const WorldTime& time) { follower_.hear(time); }
  [[nodiscard]] bool heard() const { return follower_.heard(); }
  void pass(double realSeconds) { follower_.pass(realSeconds); }
  void reset();
  // The guest's own clock is far past the world's (its partner slept).
  [[nodiscard]] bool ahead(const ruleset::GameClock& clock) const;
  // How many real seconds the guest still waits for the world; none while the world stands.
  [[nodiscard]] std::optional<double> secondsAhead(const ruleset::GameClock& clock) const;
  // The world's frame as last heard, run on to now.
  [[nodiscard]] std::optional<std::int64_t> worldFrames(const ruleset::GameClock& clock) const;
  // The clock took the world's time in one step (it joined, went back or skipped hours) since the
  // last call.
  [[nodiscard]] bool takeJump() { return std::exchange(jumped_, false); }
  // Moves the guest's clock on with the world's.
  ruleset::ClockAdvance follow(SessionParts& parts, SessionPartnerLead& lead, double realSeconds);

private:
  ruleset::ClockAdvance skipHours(SessionParts& parts, SessionPartnerLead& lead,
                                  const ClockFollow& step, bool first);

  WorldClockFollower follower_;
  bool followed_ = false;
  bool jumped_ = false;
};

} // namespace dwe::session
