#pragma once

#include <dwe/assets/digimon_table.hpp>

#include <string>
#include <string_view>

#include "play/session/SessionCommands.hpp"

namespace dwe::app {

class Autotest;
struct PlayParts;

// The queued console and script commands on the game being played (give_item, warp, story_set,
// battle_win, evolve, save...), run once per frame before the map change and the HUD.
class PlayConsole {
public:
  explicit PlayConsole(PlayParts& parts) : parts_(parts) {}

  // Runs and empties the queued commands; true when one changed what the script warps' guards
  // read.
  bool apply(SessionCommands& commands, Autotest* autotest, const assets::DigimonTable* species);

private:
  bool applyItemCommands(SessionCommands& commands);
  void writeStory(const std::string& what);
  void applyPartnerCommands(SessionCommands& commands, const assets::DigimonTable* species);
  void applyBattleCommands(SessionCommands& commands, const assets::DigimonTable* species);
  bool applyGameCommands(SessionCommands& commands, Autotest* autotest,
                         const assets::DigimonTable* species);
  void warpTo(std::string_view where);

  PlayParts& parts_;
};

} // namespace dwe::app
