#pragma once

#include <GameCalendar.hpp>
#include <PartnerView.hpp>
#include <ScreenSettings.hpp>

#include <cstdint>
#include <string>
#include <vector>

namespace dwe::app {

// A day of the year as the developer menu's calendar draws it: the text key of the cup it names,
// or nothing, and whether the player may enter one that day.
struct DevMenuDay {
  std::string cup;
  bool open = false;
};

// What the game being played is worth now, for the developer menu's pages (dev_menu.*): every
// value it shows comes from here after its commands ran, never from what a page asked for.
struct DevMenuFacts {
  ruleset::GameTime time;
  std::int32_t daysPerYear = 30;
  double clockSpeed = 1.0;
  // Whether the calendar may be moved: not while other players share its clock.
  bool canJump = true;
  std::int32_t money = 0;
  // The map the player is on.
  std::string map;
  session::PartnerView partner;
  // By the day of the year, from its first.
  std::vector<DevMenuDay> days;
};

// The day of the year, from 1, of the next cup the player may enter after today; 0 for none.
[[nodiscard]] std::int32_t nextOpenCup(const DevMenuFacts& facts);

// The facts as the settings the menu's document reads; days and years count from 1.
[[nodiscard]] screens::ScreenSettings devMenuFactSettings(const DevMenuFacts& facts);

} // namespace dwe::app
