#pragma once

#include <CareRules.hpp>
#include <NeedDeadlines.hpp>
#include <NeedGauges.hpp>
#include <Partner.hpp>
#include <PartnerEffects.hpp>
#include <PartnerSpecies.hpp>
#include <PartnerState.hpp>

#include <cstdint>
#include <string>

namespace dwe::session {

// A value with the range it moves in, for a bar of the UI.
struct CareMeter {
  std::int32_t value = 0;
  std::int32_t min = 0;
  std::int32_t max = 0;

  // Where the value is between min and max, from 0 to 1.
  [[nodiscard]] float fill() const;
};

// The care meters of a partner view.
struct PartnerMeters {
  CareMeter happiness;
  CareMeter discipline;
  CareMeter tiredness;
  CareMeter energy;
  CareMeter weight;
  CareMeter virusBar;
  // Game minutes to the next meal and steps to the next need of the toilet.
  std::int32_t minutesToMeal = 0;
  std::int32_t stepsToToilet = 0;
  // How far hunger and the toilet have built up, for the need meters (game::partner::NeedGauges):
  // 0 right after the need was met, max when it is due.
  CareMeter hungerGauge;
  CareMeter toiletGauge;
};

// When the partner wakes up and gets sleepy today (PartnerPara: wakeUpHour, sleepyHour and their
// minutes); the schedule moves when it sleeps late or early.
struct PartnerSchedule {
  std::int32_t wakeHour = 0;
  std::int32_t wakeMinute = 0;
  std::int32_t sleepyHour = 0;
  std::int32_t sleepyMinute = 0;
};

// What the partner has gone through since its last change of level.
struct PartnerRecord {
  std::int32_t careMistakes = 0;
  std::int32_t battles = 0;
  // Hours since the last change of level (evoTimer).
  std::int32_t evolutionHours = 0;
};

// What the partner UI and the tuning panel show of the partner: a read-only copy made from its
// state and rules, so they bind to plain values and never change the partner.
struct PartnerView {
  std::string species;
  // The name the player gave it (PARTNER_ENTITY.name, GameSession::names), empty when none: the one
  // place screens read the partner's own name from.
  std::string nickname;
  game::partner::Level level = game::partner::Level::None;
  bool alive = false;
  std::int32_t ageDays = 0;
  std::int32_t lives = 0;
  std::int32_t lifetimeHoursLeft = 0;

  // The maximum stats, and the HP and MP left.
  game::partner::StatBlock stats;
  std::int32_t currentHp = 0;
  std::int32_t currentMp = 0;

  PartnerMeters meters;
  game::partner::Conditions conditions;
  // How soon each need does lasting harm if left alone, from the clock's time now
  // (game::partner::needDeadlinesOf; GameSession::partnerView fills it, viewOf leaves it empty).
  game::partner::NeedDeadlines needDeadlines;
  // Whether a scold now counts more: right after a refusal or a poop on the ground
  // (MoodState::scoldBoost Ready).
  bool scoldCounts = false;
  // How the partner feels about the map it is on.
  game::partner::AreaResponse area = game::partner::AreaResponse::Neutral;
  PartnerRecord record;
  PartnerSchedule schedule;
};

// The view of a partner under its rules.
PartnerView viewOf(const game::partner::Partner& partner, const game::partner::CareRules& rules);

} // namespace dwe::session
