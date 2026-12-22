#pragma once

#include <RenderMapScene.hpp>
#include <SaveSlots.hpp>
#include <StoryScenes.hpp>
#include <WeatherClimate.hpp>

#include <cstdint>
#include <optional>
#include <string>

namespace dwe::app {

// How the game starts: where, from which save, with which clock, randomness, weather and helpers.
struct StartOptions {
  // Start with the debug overlay's tuning panel open (--tuning), for manual tests and screenshots.
  bool tuning = false;
  // Start with free exploration on (--explore) for this run, whatever the saved setting
  // (apps/docs/architecture/script-warps.md). Never on by default.
  bool explore = false;
  // Development: every character, the original game's too, goes through the chibi style's
  // detector (--chibi) for this run, whatever the saved setting (chibi_style.hpp); in the model
  // viewer, each character twice: as the original and as the style draws it.
  bool chibi = false;
  // The field's start, instead of field/warps (--start <map>[,<exit>]).
  std::optional<std::string> startMap;
  int startExit = 0;
  // How the game starts: a new game (--new-game, also when nothing is given) or a saved one (--load
  // <slot>, as slot_01 or autosave_01).
  bool newGame = false;
  std::optional<game::save::SlotId> load;
  // The game mode to start (--mode <id>, packages/game/modes): a mode of the new game's list starts
  // a new game in it; a standalone one (the launcher's card expansion) opens its own entry screen
  // instead of the title.
  std::optional<std::string> mode;
  // How a new game's story starts (--new-game-chain original|seeded, or an autotest route's
  // new_game) instead of the ruleset's story_scenes chain: seeded skips the opening.
  std::optional<session::NewGameChain> newGameChain;
  // The game clock's speed (--clock-speed <x>): 1 is the original's (a game minute per real
  // second), 60 a game hour per real second.
  std::optional<double> clockSpeed;
  // The seed of a new game's random numbers (--seed <n>), so that a route plays the same every run;
  // a new seed from the system clock when not given. A loaded game keeps the random state it saved.
  std::optional<std::uint64_t> seed;
  // For an oracle run (--original-rolls <state>): the battles roll with the original's generator
  // from its 32-bit state (decimal or 0x hex), the one the original had as its fight began.
  std::optional<std::uint32_t> originalRolls;
  // The time of day to start at (the clock at 8:00, 16:00 or 20:00); the field rules' start hour
  // when not given.
  std::optional<render::TimeOfDay> time;
  // A weather forced on every map that has weather (--weather clear|cloudy|rain|heavy-rain|snow|
  // heavy-snow|fog|storm|wind|none), for captures; the climate's own weather otherwise.
  std::optional<game::weather::WeatherKind> weather;
  // --weather <id> of a pack's custom weather (field/weather_kinds.yaml) instead of a base one.
  std::string customWeather;
  // A season forced in place of the calendar's (--season spring|summer|autumn|winter|none), for
  // captures: its look and its name, with the Seasons option on.
  std::optional<game::weather::Season> season;
  // --season none: the seasons off, as the option turns them off, for comparisons.
  bool seasonsOff = false;
};

} // namespace dwe::app
