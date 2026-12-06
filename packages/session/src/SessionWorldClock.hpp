#pragma once

#include <GameClock.hpp>
#include <SessionGuestClock.hpp>
#include <SessionHostClock.hpp>
#include <SessionPartnerLead.hpp>
#include <SessionSharedClock.hpp>

#include <cstdint>
#include <optional>
#include <utility>

namespace dwe::session {

struct SessionParts;

// What one tick's clock advance gives: the advance, the frames the world ran while the player stood
// (lived now) and whether game time ran.
struct ClockStep {
  ruleset::ClockAdvance advance;
  ruleset::ClockAdvance stood;
  bool timeRuns = false;
};

// Who keeps this game's clock and how it advances each tick. Co-op
// (apps/docs/architecture/coop-training.md) is an engine addition: a host's clock is the world's, a
// guest's follows the world's as it hears it; Own outside co-op, where nothing here but the clock's
// own advance changes anything.
class SessionWorldClock {
public:
  explicit SessionWorldClock(SessionParts& parts);

  void shareClock(ClockShare share);
  [[nodiscard]] ClockShare clockShare() const { return share_; }
  // Co-op free roam (#450): the host's own map change takes only its player, so the world's clock
  // runs on through it as through a script of its own.
  void setRoamsFree(bool free) { host_.setRoamsFree(free); }
  // A guest: the host's clock as it heard it. Its own clock follows it from then on.
  void hearWorldClock(const WorldTime& time);
  // A guest's own clock is far past the world's (its partner slept): its sleep waits for the world.
  [[nodiscard]] bool aheadOfWorld() const;
  // How many real seconds such a guest still waits for the world; none while the world stands.
  [[nodiscard]] std::optional<double> secondsAheadOfWorld() const;
  // A guest's clock took the world's time in one step (it joined, went back or skipped hours) since
  // the last call: its time of day shows at once, with no fade.
  [[nodiscard]] bool takeWorldJump() { return guest_.takeJump(); }
  // The world's frame as a guest last heard it, run on to now; none before the first word.
  [[nodiscard]] std::optional<std::int64_t> heardWorldFrames() const;
  // The host: its clock as the world's, to tell the guests.
  [[nodiscard]] WorldTime worldTime() const;
  // The co-op host: the world's clock jumps `minutes` on the next tick (every player busy as a
  // session ended).
  void jumpWorld(std::int32_t minutes);
  template <class Self>
  [[nodiscard]] auto& lead(this Self& self) {
    return std::forward_like<Self&>(self.lead_);
  }

  // A tick a screen of the player's own runs instead of the field (a shop, fishing, care).
  // On the co-op host the world's clock runs on; its partner lives it later (coop-training.md T9).
  void tickHeldPlayer(double realSeconds);
  // Each tick: the clock advances, only while the field runs game time, at the clock's speed. The
  // step says what the partner and the systems live of it.
  [[nodiscard]] ClockStep advance(double realSeconds);

private:
  ruleset::ClockAdvance runClock(double realSeconds, bool timeRuns);

  SessionParts* parts_;
  ClockShare share_ = ClockShare::Own;
  SessionPartnerLead lead_;
  SessionGuestClock guest_;
  SessionHostClock host_;
};

} // namespace dwe::session
