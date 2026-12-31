#pragma once

#include <GameClock.hpp>

#include <cstdint>
#include <optional>

namespace dwe::session {

struct SessionParts;

// Co-op (docs/architecture/coop-training.md): how far the partner has lived past the world's
// clock. A training course takes its partner's next hour, which the partner does not live again on
// the world's clock (the lead, "Robust sessions" in coop-training.md); a guest's own night does the
// same. Outside co-op there is no lead.
class SessionPartnerLead {
public:
  explicit SessionPartnerLead(SessionParts& parts);

  // A new share of the clock starts without a lead.
  void reset(bool shared);
  // A training course holds its player and partner (tamerSetState(8)). In co-op the world's clock
  // runs on meanwhile and the course takes the partner's next hour. A course let go without its
  // award gives that hour back.
  void holdForCourse(bool held);
  [[nodiscard]] bool heldForCourse() const { return courseHeld_; }
  // How many frames the partner has lived past the world's clock (0 alone).
  [[nodiscard]] std::int64_t leadFrames() const;
  // The lead in whole minutes, rounded up, as a player's game tells it.
  [[nodiscard]] std::int32_t leadMinutes() const;

  // The part of a clock advance the partner did not live already.
  [[nodiscard]] ruleset::ClockAdvance unlived(const ruleset::ClockAdvance& advance) const;
  // Starts the partner's day at each of the world's midnights the advance crossed while the
  // partner led the world (the care it lived ahead skipped them).
  void startSkippedDays(const ruleset::ClockAdvance& advance, const ruleset::ClockAdvance& care);
  // The world skips this many frames: the partner skips the whole hours past its lead.
  void skipPast(std::int64_t frames);
  // The partner has lived up to this frame of the world's clock (a guest that went back to it or
  // skipped hours).
  void livedTo(std::int64_t frame);
  // The world's days up to this frame were started.
  void daysTo(std::int64_t frame);
  // Where a training course's hour starts on the partner's own time, and the award that took it.
  [[nodiscard]] std::int64_t trainingStart() const;
  void trained(std::int64_t start);

private:
  SessionParts* parts_;
  bool shared_ = false;
  bool courseHeld_ = false;
  bool courseAwarded_ = false;
  std::int64_t livedUntil_ = 0;
  std::int64_t daysUntil_ = 0;
  std::optional<std::int64_t> courseFrom_;
};

} // namespace dwe::session
