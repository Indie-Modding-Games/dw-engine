#pragma once

#include <filesystem>
#include <optional>

#include "core/settings/UserSettings.hpp"
#include "display_settings.hpp"
#include "options.hpp"

namespace dwe::app {

// The player's settings (settings.yaml) and the display they start with. An autotest neither reads
// nor writes them: its language is --lang or the system's. Nor does a game driven by the control
// channel, which a tool starts next to the player's own.
struct UserConfig {
  std::optional<std::filesystem::path> file;
  UserSettings settings;
  // Read before the window opens: its mode, vsync and the UI's scale are the player's from the
  // first frame (display_settings.hpp).
  DisplayStart display;

  [[nodiscard]] static UserConfig read(const Options& options, bool kept);
  // The settings of a given file, read only (an autotest's settings: route key): never saved.
  [[nodiscard]] static UserConfig readOnly(const Options& options,
                                           const std::filesystem::path& file);
  // Writes the settings to their file, when the run keeps one.
  void save() const;
};

} // namespace dwe::app
