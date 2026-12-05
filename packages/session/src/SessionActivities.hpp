#pragma once

#include <CoreError.hpp>
#include <Partner.hpp>
#include <PartnerEffects.hpp>

#include <cstdint>
#include <optional>

namespace dwe::session {

struct SessionParts;

// What the partner does over hours of the clock: the sleep and the training courses. In co-op a
// guest's night and a course's hour are the partner's own (SessionPartnerLead).
class SessionActivities {
public:
  explicit SessionActivities(SessionParts& parts);

  // Puts the partner to bed; the clock jumps to its wake hour. Fails if it is not sleepy. sleep is
  // fallAsleep and then wakeUp; the sleep screen calls them apart, because the original saves
  // between them and runs the wake-up evolutions only once the screen faded back in (partner.c:
  // partnerTickSleep).
  core::Result<void> sleep(const game::partner::SleepContext& context);
  core::Result<void> fallAsleep(const game::partner::SleepContext& context);
  void wakeUp();
  // A co-op guest that ends its wait for the world's morning early: its partner keeps only the
  // part of the night's rest the world's clock ran (sleepRegen heals by the hours slept). Until
  // that morning it may go back to bed: fallAsleep then gives back the rest of the night still
  // ahead, without living the night's hours twice (#454).
  void wakeEarly();
  // Whether the partner can go to bed now: sleepy, or a guest's night cut short still runs.
  [[nodiscard]] bool canSleep() const;
  // A training session's award. In co-op its hour is the partner's own and the world's clock stays
  // (TrainingRequest::sharedClock).
  core::Result<game::partner::TrainingResult> train(const game::partner::TrainingRequest& request);

private:
  // A guest's night: when it started and its morning, and the rest it gave.
  struct GuestNight {
    std::int64_t start = 0;
    std::int64_t morning = 0;
    std::int32_t hp = 0;
    std::int32_t mp = 0;
    std::int32_t tiredness = 0;
  };

  [[nodiscard]] bool resumesNight() const;
  void resumeNight();
  void keepGuestNight(const game::partner::PartnerState& before, std::int64_t start);

  SessionParts* parts_;
  std::optional<GuestNight> guestNight_;
  std::optional<GuestNight> brokenNight_;
};

} // namespace dwe::session
