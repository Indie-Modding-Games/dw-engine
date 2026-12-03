#pragma once

#include <dwe/core/log.hpp>
#include <dwe/platform/platform.hpp>

#include <memory>

#include "bug_reporter.hpp"
#include "flow/PlayFlow.hpp"
#include "loop/FrameState.hpp"
#include "minimap_setting.hpp"

namespace dwe::app {

class ConsoleCommands;
class GameStarts;
class MovieFlow;
class PlatformShell;
class SettingsApply;
class UiShell;
struct TouchControls;

// The frame's interface pass after the game's update: the console's changes, the movie's end,
// the bug report, the add-ons and the UI's own update.
class UiFrame {
public:
  struct Deps {
    platform::Platform& platform;
    PlatformShell& shell;
    const Options& options;
    UiShell& ui;
    PlayFlow& flow;
    ConsoleCommands& console;
    SettingsApply& settings;
    MovieFlow& movies;
    GameStarts& starts;
    TouchControls& touch;
    std::shared_ptr<core::LogRing> logTail;
  };

  UiFrame(const Deps& deps, FrameState& state);

  void update();

private:
  void report();

  Deps deps_;
  FrameState& state_;
  BugReporter bugReporter_;
  MinimapCover minimapCover_;
};

} // namespace dwe::app
