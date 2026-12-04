#pragma once

#include <dwe/game/battle/coop_scaling.hpp>
#include <dwe/game/save/save_file.hpp>

#include <cstdint>
#include <optional>

#include "evolution_notice.hpp"
#include "movie_rules.hpp"
#include "rule_options.hpp"
#include "save_indicator.hpp"

namespace dwe::app {

// What the play keeps between its frames.
struct PlayFlags {
  std::uint32_t mapSerial = 0;
  // Whether a battle ran last frame: its end may change the bag, the money and the partner.
  bool battleRanLastFrame = false;
  bool evolutionRanLastFrame = false;
  // Whether a command changed what the script warps' guards read (the partner's menu).
  bool guardFactsChanged = false;
  // Whether this tick gave the field the player's walk (tick).
  bool fieldWalks = false;
  // Whether the field's game time ran on the last update (fieldRunning).
  bool fieldRunning = false;
  // Whether the dialog on screen asks to go back to the title screen.
  bool toTitleAsked = false;
  // Whether the dialog on screen asks to save and quit the game.
  bool quitAsked = false;
  // The DS format's panel holds the menus while the field runs on (setPanelPlay).
  bool panelPlay = false;
  bool fieldTookConfirm = false;
  // Whether the dialog on screen is the story lock's message.
  bool lockNoticeShown = false;
  // Whether the game loaded is one saved after the ending (main.c: main, MAIN_STATE 2).
  bool loadedFinishedGame = false;
};

// The play options the game reads every frame (applyPlayOptions).
struct PlayRules {
  // The play options (applyPlayOptions): skip the evolution's scene on confirm or cancel, and the
  // options that change the running game's rules.
  bool skipEvolution = false;
  bool holdToCancelEvolution = true;
  game::battle::CoopLevel coopLevel = game::battle::CoopLevel::Standard;
  RuleOptions ruleOptions;
  bool evolutionTimerInfo = true;
};

// The notices the play shows over the field, and the snapshot a bug report attaches.
struct PlayNotices {
  // Built once the HUD's settings are in, before its document is shown.
  std::optional<SaveIndicator> saveIndicator;
  // The evolution notices (evolution_notice.hpp) and the timer info option, on unless turned off.
  std::optional<EvolutionNotice> evolutionNotice;
  LifeWarning lifeWarning;
  std::optional<std::int64_t> lifeCheckedHour;
  bool lifeShort = false;
  // The last save of a free field (keepFieldSnapshot) and the real seconds since it was taken.
  std::optional<game::save::SaveFile> fieldSnapshot;
  double snapshotSeconds = 0.0;
};

} // namespace dwe::app
