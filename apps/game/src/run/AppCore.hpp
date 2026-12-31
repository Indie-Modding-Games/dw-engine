#pragma once

#include <Audio.hpp>
#include <Platform.hpp>

#include <cstdlib>
#include <expected>
#include <memory>
#include <optional>

#include "core/audio/StuckAudioExit.hpp"
#include "core/settings/UserConfig.hpp"
#include "core/ui/UiShell.hpp"
#include "platform/GraphicsStart.hpp"
#include "platform/PlatformShell.hpp"
#include "present/MenuFigures.hpp"
#include "run/RunTools.hpp"

namespace dwe::assets {
class PakFileSystem;
}

namespace dwe::core {
class LogRing;
}

namespace dwe::app {

class MoviePlayer;
struct TouchControls;

// What a run opens before its game, in the order it opens them and closes them in reverse: the
// platform and the sound, the run's tools, the player's settings, the window and the GPU with the
// content, the menus' figures, the movies and the UI.
struct AppCore {
  explicit AppCore(const Options& requested);
  ~AppCore();

  // Opens it all; the process's exit code when something cannot be opened.
  [[nodiscard]] std::expected<void, int> open();

  // The log's last lines, for the bug reports.
  std::shared_ptr<core::LogRing> logTail;
  Options options;
  std::optional<platform::Platform> platform;
  // The process's exit code, for StuckAudioExit; the error returns leave it a failure.
  int exitCode = EXIT_FAILURE;
  // Before the platform shuts SDL down: a sound device open that never returned would make it wait
  // forever.
  std::optional<StuckAudioExit> stuckAudioExit;
  std::optional<audio::Audio> sound;
  RunTools tools;
  UserConfig config;
  // Whether a launcher started the run (it goes back to it on quit).
  bool launcherRun = false;
  // The clips smooth motion draws the base pack's species with, if it has them (drawn_clips/).
  std::shared_ptr<const assets::PakFileSystem> drawnClips;
  PlatformShell shell;
  std::optional<GraphicsStart> graphicsStart;
  MenuFigures figures;
  std::unique_ptr<TouchControls> touch;
  std::unique_ptr<MoviePlayer> movies;
  UiShell ui;

private:
  [[nodiscard]] std::expected<void, int> openScreens();
};

} // namespace dwe::app
