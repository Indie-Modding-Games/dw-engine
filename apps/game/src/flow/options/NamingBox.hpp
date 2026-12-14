#pragma once

#include <InputState.hpp>
#include <StoryPorts.hpp>
#include <Ui.hpp>

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>

#include "flow/options/NamingEditor.hpp"
#include "flow/options/NamingTypes.hpp"
#include "new_game_scene_rules.hpp"
#include "story/commands/StoryCommands.hpp"

namespace dwe::app {

// What the keyboard and the UI's naming commands gave since the last tick.
struct NamingAsked {
  std::string text;
  std::size_t erases = 0;
  bool accept = false;
};

struct NamingKeys {
  std::string typed;
  bool enter = false;
  // Whether the keyboard typed since the cursor last moved: Return then takes the name.
  bool typing = false;
  std::optional<NamingAsked> asked;
};

// The naming box (script_menu.c: setupNameSelectorBox, setupNameDisplayBox, tickNamingBox): two
// sides of letters, `columns` wide, with Back and OK beside them and the name above, at most
// `length` letters. Confirm writes the letter under the cursor (the last one again once the name is
// full, and the cursor goes to OK); cancel takes the last letter back; alt goes to Back and menu to
// OK; extra clears the whole name; OK takes a name that is not empty. The movement keys repeat
// while held. The keyboard can also type the name: typed letters of the grid (and spaces) are
// written, and Return takes the name once something was typed. The pointer (the engine's, the
// original has none) moves the cursor onto the cell or button it moves over, silently; a click on
// a cell writes it and on Back or OK does what confirm there does; a click elsewhere does nothing.
// It publishes naming_box.* settings and takes the field's buttons, not the UI's focus.
//
// An engine addition for the languages with other alphabets
// (apps/docs/modules/apps/game.md#names-in-every-language): the language's pages of letters come
// before the ruleset's rows, and the page keys (tab_previous, tab_next) or a click on the page
// arrows turn them; any page's letters may be written or typed, Korean letters join into syllables
// (hangul_input.hpp), and in the languages that type through an input method any Chinese, Japanese
// or Korean character the fonts draw is taken too.
class NamingBox {
public:
  NamingBox(ui::Ui& ui, NamingRules rules, SceneSounds sounds);
  ~NamingBox();
  NamingBox(const NamingBox&) = delete;
  NamingBox& operator=(const NamingBox&) = delete;
  NamingBox(NamingBox&&) = delete;
  NamingBox& operator=(NamingBox&&) = delete;

  // Where the box's sounds play (playSound); none plays without it.
  void setSound(game::story::SoundPort* sound) { setup_.sound = sound; }

  // The "Long names" option (names of up to LongNameLength letters, or the ruleset's length) and
  // the "Optional partner name" one. They apply from the next open().
  void choose(const NamingChoices& choices);
  [[nodiscard]] std::size_t length() const { return setup_.length; }

  // Opens the box with the name so far (initializeNamingBuffer copies the current name).
  void open(NameTarget target, std::string_view name);
  void close();
  [[nodiscard]] bool isOpen() const { return setup_.open; }
  // What the keyboard typed since the last tick (UTF-8), and whether Return was pressed; the next
  // press() takes it.
  void type(std::string_view text, bool enter);
  // The UI API's naming asks (story/commands/StoryCommands.hpp: naming_write, naming_erase,
  // naming_accept), which the next press() takes before the buttons: the letters are written as
  // typed ones (a letter the grid lacks is refused), then the erases, then OK. False with the box
  // closed.
  bool ask(const NamingAsk& ask);
  // One engine tick of the player's buttons; true once OK took the name.
  bool press(const input::InputState& input);
  // The name typed, as one text.
  [[nodiscard]] std::string name() const;

private:
  ui::UiScreens* ui_;
  NamingSetup setup_;
  NamingEditor editor_;
  NamingKeys keys_;
};

} // namespace dwe::app
