#pragma once

#include <optional>

#include "options.hpp"
#include "core/settings/UserSettings.hpp"

namespace dwe::app {

// The Android launcher's hand-off (apps/docs/architecture/android.md, «Hand-off to the game»): the
// exit code when the game goes back to the launcher instead of playing.
[[nodiscard]] std::optional<int> takeLauncherHandOff(Options& options,
                                                     const UserSettings& settings);

// After a save and quit: the app starts again at the launcher instead of closing.
void returnToLauncher();

} // namespace dwe::app
