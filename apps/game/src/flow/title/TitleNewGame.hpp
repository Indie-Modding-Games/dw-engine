#pragma once

#include <dwe/assets/virtual_file_system.hpp>
#include <dwe/game/modes/mode_catalog.hpp>
#include <dwe/ui/ui.hpp>

#include <cstdint>
#include <optional>
#include <string_view>

#include "app_flow.hpp"
#include "flow/title/RandomizerStep.hpp"
#include "new_game_mode.hpp"
#include "options.hpp"

namespace dwe::app {

class TitleMenu;

// A new game's questions before it starts (all additions): its mode (ui/new_game_mode, only when
// the packs have more than one), its rules (ui/new_game_rules) and, for a mode that offers it, the
// randomizer (ui/new_game_randomizer). The chosen game goes to `start`; back goes to the menu.
class TitleNewGame {
public:
  TitleNewGame(const assets::VirtualFileSystem& files, const Options& options, ui::Ui& ui,
               game::modes::ModeCatalog modes, TitleMenu& menu, std::optional<PlayStart>& start);

  // A chosen game starts, or a new one asks its mode and rules first.
  void begin(std::optional<PlayStart> start);
  // The documents' commands. A value of the wrong kind does nothing.
  void chooseRules(const ui::UiValue& ruleset);
  void pickMode(const ui::UiValue& mode);
  void randomizerAction(const ui::UiValue& action);
  // Back from the mode or the rules (that document) to where the game was chosen.
  void back(std::string_view document);

  // Whether a new game first asks its mode and its rules: always for the player; a test route only
  // when it says so (new_game_rules), the others start the original's story with the command
  // line's ruleset.
  void setAsksRules(bool asks) { config_.asksRules = asks; }
  // Whether a new game of a mode that offers it asks the randomizer: always for the player; a test
  // route only when it says so (new_game_randomizer).
  void setAsksRandomizer(bool asks) { config_.asksRandomizer = asks; }
  [[nodiscard]] RandomizerStep& randomizer() { return randomizer_; }
  [[nodiscard]] const RandomizerStep& randomizer() const { return randomizer_; }

private:
  struct Config {
    // The command line's --seed, which a route's randomizer seed starts from.
    std::optional<std::uint64_t> fixedSeed;
    bool asksRules = true;
    bool asksRandomizer = true;
    // Whether the packs have the ruleset with the Mega step, and the rulesets of every species
    // as a partner, which the rules offer.
    bool megaOffered = false;
    bool allOffered = false;
  };
  struct Ends {
    TitleMenu& menu;
    std::optional<PlayStart>& start;
  };

  // The new game waiting goes on in a mode: it asks its rules, or starts.
  void chooseMode(std::string_view mode);
  void showRules();
  // The mode and rules are chosen: a mode that offers it asks the randomizer, then the game starts.
  void finish();
  void cancel();

  ui::Ui* ui_;
  NewGameModes modes_;
  RandomizerStep randomizer_;
  // The new game waiting for its mode or its rules.
  std::optional<PlayStart> pending_;
  Config config_;
  Ends ends_;
};

} // namespace dwe::app
