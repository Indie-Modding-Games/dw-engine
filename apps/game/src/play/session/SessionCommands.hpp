#pragma once

#include <dwe/script/script_vm.hpp>

#include <optional>
#include <string>
#include <vector>

#include "autotest/Autotest.hpp"
#include "care_commands.hpp"
#include "save_command.hpp"

namespace dwe::app {

// The console's and the scripts' commands on the game being played (give_item, use_item, drop_item,
// battle, evolve, the care commands and save). The script VM outlives the games, so they are bound
// once and queued here; the game being played applies them between frames.
struct SessionCommands {
  std::optional<std::string> gift;
  std::optional<std::string> use;
  std::optional<std::string> groundDrop;
  std::optional<std::string> battle;
  // battle_win, battle_lose and battle_time_up("<side>") on the battle being fought.
  struct FightCheats {
    bool win = false;
    bool lose = false;
    std::optional<std::string> timeUp;
  };
  FightCheats fight;
  std::optional<std::string> evolution;
  CareCommands care;
  SaveCommand save;
  bool saveMachine = false;
  std::optional<std::string> gym;
  // model_characters("on"|"off"): the 3D characters option for this game, not saved.
  std::optional<bool> modelCharacters;
  // place("<who> <x> <z> <rotation>") commands, in order (place_command.hpp).
  std::vector<std::string> placements;
  // story_set("trigger <n> on|off" | "var <n> <value>") commands, in order (story_set_command.hpp).
  std::vector<std::string> storyWrites;
  // partner_set("<value> <amount>") commands, in order (partner_set_command.hpp).
  std::vector<std::string> partnerWrites;
  // learn_move("<move>") commands, in order (partner_events.hpp).
  std::vector<std::string> lessons;
  // learn_all(""): every technique of the partner's species learned (partner_events.hpp).
  bool learnAll = false;
  // warp("<map> [exit]"): the player goes to that map's exit as a script's map change takes him
  // (WarpCommand).
  std::optional<std::string> warp;

  void bind(script::ScriptVm& scripts);
  // Forgets what was queued with no game to apply it to, and says so; a route that asked for a save
  // fails.
  void drop(Autotest* autotest);
};

} // namespace dwe::app
