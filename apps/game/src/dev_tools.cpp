#include "dev_tools.hpp"

#include <algorithm>
#include <array>

namespace dwe::app {
namespace {

// The console commands the developer menu's pages write (ui/dev_menu/logic.lua).
constexpr std::array<std::string_view, 9> MenuCommands{"give_item",   "story_set", "partner_set",
                                                       "clock_speed", "evolve",    "learn_all",
                                                       "warp",        "sleep",     "toilet"};

constexpr std::string_view ArgumentOpen = "(\"";
constexpr std::string_view ArgumentClose = "\")";

} // namespace

bool developerMenuAsked(const input::InputState& input) {
  return input.wasPressed("dev_menu") && input.isDown("dev_menu_ctrl") &&
         input.isDown("dev_menu_shift");
}

bool DeveloperMenuChord::asked(const input::InputState& input, bool menuOpen) {
  const bool ctrl = input.isDown("dev_menu_ctrl");
  spent_ = ctrl && (spent_ || (wasOpen_ && !menuOpen));
  wasOpen_ = menuOpen;
  return !spent_ && developerMenuAsked(input);
}

bool devMenuLineAllowed(std::string_view line) {
  return plainCommandLine(line, MenuCommands);
}

bool plainCommandLine(std::string_view line, std::span<const std::string_view> commands) {
  const std::size_t open = line.find(ArgumentOpen);
  if (open == std::string_view::npos || !line.ends_with(ArgumentClose) ||
      std::ranges::find(commands, line.substr(0, open)) == commands.end()) {
    return false;
  }
  const std::string_view argument = line.substr(
      open + ArgumentOpen.size(), line.size() - open - ArgumentOpen.size() - ArgumentClose.size());
  return std::ranges::none_of(argument, [](char character) {
    return character == '"' || character == '\\' || character == '\n' || character == '\r' ||
           character == ']';
  });
}

} // namespace dwe::app
