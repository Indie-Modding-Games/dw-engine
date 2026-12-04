#pragma once

#include <dwe/ui/ui.hpp>

#include <string_view>

#include "core/settings/UserSettings.hpp"

namespace dwe::app {

struct PlayParts;

} // namespace dwe::app

namespace dwe::app::playing {

// The play options and the battle system of the game being played.

// The player's settings with the mode's fixed options over them.
[[nodiscard]] UserSettings playSettings(const PlayParts& parts);
// Whether the options may change the battle system: never for a co-op guest, and only between
// the mode's battle systems.
[[nodiscard]] bool battleSystemSwitchable(const PlayParts& parts);
// The battle system row of the options, and whether it is locked.
void publishBattleSystem(PlayParts& parts);
// Applies the play options of the user's settings (quick battle start, skip the evolution, a
// cancel closes a choice and the rules' options: rule_options.hpp) after one of them changed.
void applyPlayOptions(PlayParts& parts);
// A play option's command (applyPlayOptions): keeps the value in the settings, saves them and
// applies it.
void choosePlayOption(PlayParts& parts, std::string_view setting, const ui::UiValue& value);

} // namespace dwe::app::playing
