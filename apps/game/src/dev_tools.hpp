#pragma once

#include <InputState.hpp>

#include <span>
#include <string_view>

namespace dwe::app {

// The developer tools (docs/modules/apps/game.md, «Developer tools»): the debug console
// (F1 or the key left of 1) and the map overlay (F3), behind one switch of the hidden developer
// menu. While it is off their keys do nothing. A package (DWE_PACKAGE) starts with it
// off and a development build with it on, until the player chooses.
inline constexpr std::string_view DevToolsSetting = "dev_tools";
#ifdef DWE_PACKAGE
inline constexpr bool DevToolsDefault = false;
#else
inline constexpr bool DevToolsDefault = true;
#endif

// The hidden developer menu opens only with Ctrl+Shift+F9 pressed together (F9 going
// down while both are held), whatever the developer tools option says.
[[nodiscard]] bool developerMenuAsked(const input::InputState& input);

// The chord read once per tick. Ctrl is also cancel, so typing the chord over the open menu
// closes it on Ctrl: until Ctrl is let go, F9 does not open it again.
class DeveloperMenuChord {
public:
  [[nodiscard]] bool asked(const input::InputState& input, bool menuOpen);

private:
  bool wasOpen_ = false;
  bool spent_ = false;
};

// Whether the developer menu may run a console line: a single call, name("argument"), of one of
// the commands the menu offers (give_item, story_set, partner_set, clock_speed, date, evolve,
// learn_all, heal, warp, sleep, toilet), so a document cannot run any other code through it.
[[nodiscard]] bool devMenuLineAllowed(std::string_view line);
// Whether a console line is a single call, name("argument"), of one of `commands`, its argument
// plain text: no quote or backslash that could close the string and go on with more code, nor a
// line break.
[[nodiscard]] bool plainCommandLine(std::string_view line,
                                    std::span<const std::string_view> commands);

} // namespace dwe::app
