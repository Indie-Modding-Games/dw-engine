#pragma once

#include <StoryPorts.hpp>
#include <Ui.hpp>

#include <cstddef>
#include <string>
#include <string_view>

#include "flow/options/NamingCursor.hpp"
#include "flow/options/NamingGrid.hpp"
#include "flow/options/NamingLetters.hpp"
#include "flow/options/NamingTypes.hpp"
#include "new_game_scene_rules.hpp"

namespace dwe::app {

// What the naming box was set up with and is asking for.
struct NamingSetup {
  NamingRules rules;
  SceneSounds sounds;
  game::story::SoundPort* sound = nullptr;
  // The letters a name may have: the ruleset's, or LongNameLength with the option.
  std::size_t length = 0;
  NameTarget target = NameTarget::Tamer;
  bool open = false;
};

// The naming box's grid, cursor and name, and the sounds their changes play (tickNamingBox).
class NamingEditor {
public:
  NamingEditor(ui::Ui& ui, const NamingSetup& setup)
      : ui_(&ui), setup_(&setup), grid_(ui, setup.rules),
        letters_(ui, setup.rules.fullDeleteTakesTwo) {}

  void open(std::string_view name);
  void write(const std::string& letter);
  void deleteLast();
  // OK: true once it took a name that is not empty, or no name for a partner that may stay unnamed.
  bool accept();
  // tickNamingBox: the square (`extra`) clears the whole name.
  void clear();
  // Confirm on the cursor: writes its letter, or does what Back or OK does.
  bool confirm();
  // Puts the cursor on a button (alt on Back, Start on OK).
  void goTo(NamingButton button);
  void move(std::string_view action);
  void turnPage(int step);
  void refuse() const;
  [[nodiscard]] std::string name() const { return letters_.text(); }
  [[nodiscard]] NamingCursor& cursor() { return cursor_; }
  [[nodiscard]] const NamingGrid& grid() const { return grid_; }
  void publish() const;

private:
  ui::Ui* ui_;
  const NamingSetup* setup_;
  NamingGrid grid_;
  NamingLetters letters_;
  NamingCursor cursor_;
};

} // namespace dwe::app
